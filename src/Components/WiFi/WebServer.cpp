#include <Arduino.h>
#include <cmath>
#include <WiFi.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <ArduinoJson.h>
#include <Update.h>
#include <atomic>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "../../Configuration/Constants.h"
#include "../../Configuration/Settings.h"
#include "../../Configuration/Version.h"
#include "NetworkScanner.h"
#include "../../Utils/StaticFile.h"
#include "../Logger/Logger.h"
#include "../LED/LEDCommandParser.h"
#include "../LED/LEDController.h"
#include "../Modbus/ModbusRTU.h"
#include "../Statistics/Statistics.h"
#include "../Wallbox/IWallbox.h"
#include "../../Utils/NetworkConnection.h"

extern IWallbox *gWallbox;
#include "WebServer.h"

// Static files
#include "../../../data/headers/blueberry.svg.h"
#include "../../../data/headers/favicon.svg.h"
#include "../../../data/headers/favicon-16x16.png.h"
#include "../../../data/headers/favicon-32x32.png.h"
#include "../../../data/headers/heidelbridge.css.h"
#include "../../../data/headers/index.html.h"
#include "../../../data/headers/index.js.h"
#include "../../../data/headers/modal.js.h"
#include "../../../data/headers/pico.violet.min.css.h"
#include "../../../data/headers/update.html.h"
#include "../../../data/headers/update.js.h"

StaticFile staticFiles[] = {
    {"/", "text/html", index_html, index_html_len},
    {"/index.js", "application/javascript", index_js, index_js_len},
    {"/update", "text/html", update_html, update_html_len},
    {"/update.js", "application/javascript", update_js, update_js_len},
    {"/modal.js", "application/javascript", modal_js, modal_js_len},
    {"/heidelbridge.css", "text/css", heidelbridge_css, heidelbridge_css_len},
    {"/pico.violet.min.css", "text/css", pico_violet_min_css, pico_violet_min_css_len},
    {"/blueberry.svg", "image/svg+xml", blueberry_svg, blueberry_svg_len},
    {"/favicon.svg", "image/svg+xml", favicon_svg, favicon_svg_len},
    {"/favicon-16x16.png", "image/png", favicon_16x16_png, favicon_16x16_png_len},
    {"/favicon-32x32.png", "image/png", favicon_32x32_png, favicon_32x32_png_len},
};

AsyncWebServer gWebServer(Constants::WebServer::Port);

namespace
{
    struct ChargingControlCommand
    {
        uint32_t requestId;
        bool hasCurrentLimit;
        float currentLimitA;
        bool hasStandbyEnabled;
        bool standbyEnabled;
    };

    QueueHandle_t gChargingControlQueue = nullptr;
    std::atomic<uint32_t> gNextChargingControlRequestId{0};
    std::atomic<uint32_t> gLastChargingControlRequestId{0};
    std::atomic<uint8_t> gLastChargingControlStatus{0}; // 0 none, 1 pending, 2 success, 3 current failed, 4 standby failed, 5 partial

    bool IsAllowedRs485Pin(uint8_t pin, bool output)
    {
#if defined(BOARD_ESP32C3)
        if (pin > 21)
        {
            return false;
        }
        constexpr uint8_t outputPins[] = {0, 1, 3, 4, 5, 6, 7, 10};
#elif defined(BOARD_WT32_ETH01)
        if (pin > 39)
        {
            return false;
        }
        constexpr uint8_t outputPins[] = {4, 14, 15, 33};
        constexpr uint8_t inputOnlyPins[] = {35, 36, 39};
#else
        if (pin > 39)
        {
            return false;
        }
        constexpr uint8_t outputPins[] = {4, 13, 14, 16, 17, 18, 19, 21, 22, 23, 25, 26, 27, 32, 33};
        constexpr uint8_t inputOnlyPins[] = {34, 35, 36, 39};
#endif

        for (uint8_t allowedPin : outputPins)
        {
            if (pin == allowedPin)
            {
                return true;
            }
        }
        if (!output)
        {
#if !defined(BOARD_ESP32C3)
            for (uint8_t allowedPin : inputOnlyPins)
            {
                if (pin == allowedPin)
                {
                    return true;
                }
            }
#endif
        }
        return false;
    }

    bool IsAllowedLedPin(uint8_t pin)
    {
#if defined(BOARD_WT32_ETH01)
        return pin == 17 || pin == 32 || IsAllowedRs485Pin(pin, true);
#else
        return IsAllowedRs485Pin(pin, true);
#endif
    }

    bool IsValidRs485PinSet(uint8_t rxPin, uint8_t txPin, uint8_t enablePin)
    {
        return rxPin != txPin && rxPin != enablePin && txPin != enablePin &&
               IsAllowedRs485Pin(rxPin, false) &&
               IsAllowedRs485Pin(txPin, true) &&
               IsAllowedRs485Pin(enablePin, true);
    }

    bool ParseRs485Pin(JsonVariantConst value, uint8_t &pin)
    {
        if (!value.is<float>())
        {
            return false;
        }
        const float numericPin = value.as<float>();
        if (!std::isfinite(numericPin) || numericPin < 0 || numericPin > 39 ||
            std::floor(numericPin) != numericPin)
        {
            return false;
        }
        pin = static_cast<uint8_t>(numericPin);
        return true;
    }

    bool ParseBoundedSetting(JsonVariantConst value, uint8_t minimum, uint8_t maximum, uint8_t &result)
    {
        if (!value.is<float>())
        {
            return false;
        }
        const float numericValue = value.as<float>();
        if (!std::isfinite(numericValue) || std::floor(numericValue) != numericValue ||
            numericValue < minimum || numericValue > maximum)
        {
            return false;
        }
        result = static_cast<uint8_t>(numericValue);
        return true;
    }

    bool IsValidMdnsHostname(const String &hostname)
    {
        const size_t length = hostname.length();
        if (length == 0 || length > 63 || hostname[0] == '-' || hostname[length - 1] == '-')
        {
            return false;
        }
        for (size_t index = 0; index < length; index++)
        {
            const char character = hostname[index];
            if (!((character >= 'a' && character <= 'z') ||
                  (character >= '0' && character <= '9') ||
                  character == '-'))
            {
                return false;
            }
        }
        return true;
    }

    void SetChargingControlStatus(uint32_t requestId, uint8_t status)
    {
        if (gLastChargingControlRequestId.load() == requestId)
        {
            gLastChargingControlStatus.store(status);
        }
    }
}

WebServer *WebServer::Instance()
{
    static WebServer instance;
    return &instance;
}

// Initializes the asynchronous web server
void WebServer::Init()
{
    if (!Constants::WebServer::Enabled)
    {
        Logger::Info("Web server is disabled");
        return;
    }

    Logger::Info("Initializing web server");
    gChargingControlQueue = xQueueCreate(4, sizeof(ChargingControlCommand));
    if (gChargingControlQueue == nullptr)
    {
        Logger::Error("Could not create web charging control queue");
    }

    // Required
    gWebServer.on("/connecttest.txt", [](AsyncWebServerRequest *request)
                  { request->redirect("http://logout.net"); }); // windows 11 captive portal workaround
    gWebServer.on("/wpad.dat", [](AsyncWebServerRequest *request)
                  { request->send(404); }); // Honestly don't understand what this is but a 404 stops win 10 keep calling this repeatedly and panicking the esp32 :)

    // Background responses: Probably not all are Required, but some are. Others might speed things up?
    // A Tier (commonly used by modern systems)
    gWebServer.on("/generate_204", [](AsyncWebServerRequest *request)
                  { request->redirect(Constants::WebServer::LocalIpUrl); }); // android captive portal redirect
    gWebServer.on("/redirect", [](AsyncWebServerRequest *request)
                  { request->redirect(Constants::WebServer::LocalIpUrl); }); // microsoft redirect
    gWebServer.on("/hotspot-detect.html", [](AsyncWebServerRequest *request)
                  { request->redirect(Constants::WebServer::LocalIpUrl); }); // apple call home
    gWebServer.on("/canonical.html", [](AsyncWebServerRequest *request)
                  { request->redirect(Constants::WebServer::LocalIpUrl); }); // firefox captive portal call home
    gWebServer.on("/success.txt", [](AsyncWebServerRequest *request)
                  { request->send(200); }); // firefox captive portal call home
    gWebServer.on("/ncsi.txt", [](AsyncWebServerRequest *request)
                  { request->redirect(Constants::WebServer::LocalIpUrl); }); // windows call home

    // Handle API requests
    gWebServer.on("/api/version", HTTP_GET, [this](AsyncWebServerRequest *request)
                  { request->send(200, "application/json", HandleApiRequestGetVersion()); });
    gWebServer.on("/api/wifi_scan_start", HTTP_POST, [this](AsyncWebServerRequest *request)
                  { request->send(200, "application/json", HandleApiRequestStartWifiScan()); });
    gWebServer.on("/api/wifi_scan_status", HTTP_GET, [this](AsyncWebServerRequest *request)
                  { request->send(200, "application/json", HandleApiRequestGetWifiScanStatus()); });
    gWebServer.on("/api/settings_read", HTTP_GET, [this](AsyncWebServerRequest *request)
                  { request->send(200, "application/json", HandleApiRequestSettingsRead(request)); });
    gWebServer.on("/api/system_status", HTTP_GET, [this](AsyncWebServerRequest *request)
                  { request->send(200, "application/json", HandleApiRequestSystemStatus()); });
    gWebServer.on("/api/charging_state", HTTP_GET, [this](AsyncWebServerRequest *request)
                  {
                    mLastWallboxDataRequestMs.store(millis());
                    if (!mHasChargingState.load())
                    {
                        request->send(503, "application/json", R"({"status":"error","message":"Der Wallbox-Status ist noch nicht verfügbar."})");
                        return;
                    }
                    request->send(200, "application/json", HandleApiRequestChargingState()); });
    gWebServer.on("/api/charging_control_status", HTTP_GET, [this](AsyncWebServerRequest *request)
                  { request->send(200, "application/json", HandleApiRequestChargingControlStatus()); });
    gWebServer.onRequestBody([this](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total)
                             {
                    if (request->url() == "/api/settings_write") {
                        request->send(200, "application/json", HandleApiRequestSettingsWrite(request, data));
                    } else if (request->url() == "/api/charging_control") {
                        if (index != 0 || len != total || total > 128) {
                            request->send(400, "application/json", R"({"status":"error","message":"Die Anfrage ist ungültig oder zu groß."})");
                            return;
                        }
                        int statusCode = 200;
                        String response = HandleApiRequestChargingControl(data, len, statusCode);
                        request->send(statusCode, "application/json", response);
                    } else if (request->url() == "/api/led_control") {
                        if (index != 0 || len != total || total > 128) {
                            request->send(400, "application/json", R"({"status":"error","message":"Der LED-Befehl ist ungültig oder zu groß."})");
                            return;
                        }
                        int statusCode = 200;
                        String response = HandleApiRequestLedControl(data, len, statusCode);
                        request->send(statusCode, "application/json", response);
                    } });

    gWebServer.on("/api/reboot", HTTP_POST, [this](AsyncWebServerRequest *request)
                  { request->send(200, "application/json", HandleApiRequestReboot()); });
    gWebServer.on(
        "/api/update", HTTP_POST,
        [this](AsyncWebServerRequest *request)
        {
            if (Update.hasError())
            {
                request->send(400, "application/json", R"({"status": "error", "message": "Firmware-Update fehlgeschlagen."})");
            }
            else
            {
                request->send(200, "application/json", R"({"status": "ok", "message": "Firmware erfolgreich aktualisiert. Das Gerät startet neu."})");
                delay(500); // Give the client time to receive the response
                ESP.restart();
            }
        },
        [this](AsyncWebServerRequest *request, String filename, size_t index, uint8_t *data, size_t len, bool final)
        {
            if (!HandleFirmwareUpload(request, filename, index, data, len, final))
            {
                request->send(500, "application/json", R"({"status": "error", "message": "Fehler beim Verarbeiten des Firmware-Uploads."})");
            }
        });

    // handle 404 errors
    gWebServer.onNotFound([&](AsyncWebServerRequest *request)
                          { 
                            // Print all important request information
                            Logger::Debug("404: %s", request->url().c_str());
                            Logger::Debug(" > Method: %s", request->methodToString());
                            Logger::Debug(" > Content type: %s", request->contentType().c_str());
                            Logger::Debug(" > Content length: %d", request->contentLength());
                            Logger::Debug(" > Query string: %s", request->url().c_str());
                            request->send(404, "text/plain", "This resource does not exist"); });

    // Serve static files
    for (StaticFile file : staticFiles)
    {
        gWebServer.on(file.path, HTTP_GET, [this, file](AsyncWebServerRequest *request)
                      { mHadActivity = true;
                        AsyncWebServerResponse *response = request->beginResponse_P(200, file.contentType, file.data, file.size);
                        response->addHeader("Cache-Control", "no-store");
                        request->send(response); });
    }

    gWebServer.begin();
}

// Handles the API request
String WebServer::HandleApiRequestGetVersion()
{
    Logger::Debug("Received REST API request: get version");

    JsonDocument doc;
    String version = String(Version::Major) + "." + String(Version::Minor) + "." + String(Version::Patch);
    if (Version::Prerelease[0] != '\0')
    {
        version += "-";
        version += Version::Prerelease;
    }
    doc["version"] = version;
    doc["build_date"] = __DATE__;

    String jsonResponse;
    serializeJson(doc, jsonResponse);
    return jsonResponse;
}

String WebServer::HandleApiRequestSystemStatus()
{
    Logger::Debug("Received REST API request: get system status");

    JsonDocument doc;
    const bool wifiConnected = NetworkConnection::IsWifiConnected();
    doc["network-connected"] = NetworkConnection::IsConnected();
    doc["network-interface"] = NetworkConnection::InterfaceName();
    doc["wifi-connected"] = wifiConnected;
    doc["wifi-ssid"] = wifiConnected ? WiFi.SSID() : "";
    doc["wifi-rssi-dbm"] = wifiConnected ? WiFi.RSSI() : 0;
    doc["ip-address"] = NetworkConnection::LocalIP().toString();
    doc["uptime-s"] = gStatistics.UptimeS;
    doc["wifi-disconnects"] = gStatistics.NumWifiDisconnects;
    doc["mqtt-disconnects"] = gStatistics.NumMqttDisconnects;
    doc["modbus-read-errors"] = gStatistics.NumModbusReadErrors;
    doc["modbus-write-errors"] = gStatistics.NumModbusWriteErrors;
    doc["free-heap-bytes"] = ESP.getFreeHeap();
    doc["minimum-free-heap-bytes"] = ESP.getMinFreeHeap();

    String jsonResponse;
    serializeJson(doc, jsonResponse);
    return jsonResponse;
}

// Handles the API request
String WebServer::HandleApiRequestStartWifiScan()
{
    Logger::Debug("Received REST API request: start WiFi scan");

    NetworkScanner::StartNetworkScan();

    JsonDocument doc;
    doc["status"] = "ok";

    String jsonResponse;
    serializeJson(doc, jsonResponse);
    return jsonResponse;
}

// Handles the API request
String WebServer::HandleApiRequestGetWifiScanStatus()
{
    Logger::Debug("Received REST API request: get WiFi scan status");

    JsonDocument doc;
    NetworkScanner::GetNetworkScanResults(doc);

    String jsonResponse;
    serializeJson(doc, jsonResponse);
    return jsonResponse;
}

// Handles the API request
String WebServer::HandleApiRequestSettingsRead(AsyncWebServerRequest *request)
{
    Logger::Debug("Received REST API request: read settings");

    // Return settings as JSON
    JsonDocument doc;

    doc["device-name"] = Settings::Instance()->DeviceName;
    doc["wifi-ssid"] = Settings::Instance()->WifiSsid;
    doc["wifi-password"] = Settings::Instance()->WifiPassword;
    doc["mqtt-enabled"] = Settings::Instance()->IsMqttEnabled;
    doc["mqtt-server"] = Settings::Instance()->MqttServer;
    doc["mqtt-port"] = Settings::Instance()->MqttPort;
    doc["mqtt-user"] = Settings::Instance()->MqttUser;
    doc["mqtt-password"] = Settings::Instance()->MqttPassword;
    doc["board-type"] = Settings::Instance()->BoardType;
    doc["mdns-enabled"] = Settings::Instance()->IsMdnsEnabled;
    doc["mdns-hostname"] = Settings::Instance()->MdnsHostname;
    doc["rs485-rx-pin"] = Settings::Instance()->Rs485RxPin;
    doc["rs485-tx-pin"] = Settings::Instance()->Rs485TxPin;
    doc["rs485-de-pin"] = Settings::Instance()->Rs485EnablePin;
    doc["led-data-pin"] = Settings::Instance()->LedDataPin;
    doc["led-count"] = Settings::Instance()->LedCount;
    doc["led-auto-brightness-percent"] = Settings::Instance()->LedAutoBrightnessPercent;
    doc["led-fault-interval-s"] = Settings::Instance()->LedFaultBlinkIntervalSeconds;
    doc["led-count-max"] = 8;
    doc["led-auto-brightness-max"] = 30;
    doc["led-fault-interval-max-s"] = 30;
#if defined(BOARD_ESP32C3)
    doc["gpio-max"] = 21;
    doc["is-esp32c3"] = true;
#else
    doc["gpio-max"] = 39;
    doc["is-esp32c3"] = false;
#endif
#if defined(BOARD_WT32_ETH01)
    doc["is-wt32-eth01"] = true;
#else
    doc["is-wt32-eth01"] = false;
#endif

    // Energy counter and the correction behind it
    if (gWallbox != nullptr && gWallbox->HasEnergyMeterValue())
    {
        doc["energy-counter-kwh"] = static_cast<double>(gWallbox->GetEnergyMeterValue()) / 1000.0;
        int64_t offsetWh = 0;
        uint32_t rawWh = 0;
        if (gWallbox->GetEnergyMeterDiagnostics(offsetWh, rawWh))
        {
            doc["energy-offset-kwh"] = static_cast<double>(offsetWh) / 1000.0;
            doc["energy-raw-kwh"] = static_cast<double>(rawWh) / 1000.0;
        }
    }

    String jsonResponse;
    serializeJson(doc, jsonResponse);
    return jsonResponse;
}

// Handles the API request
String WebServer::HandleApiRequestSettingsWrite(AsyncWebServerRequest *request, uint8_t *data)
{
    Logger::Debug("Received REST API request: write settings");

    JsonDocument jsonBuffer;
    DeserializationError error = deserializeJson(jsonBuffer, (const char *)data);
    if (error)
    {
        Logger::Error("Failed to parse JSON");
        return R"({"status": "error", "message": "Die Anfrage enthält kein gültiges JSON."})";
    }
    JsonObject doc = jsonBuffer.as<JsonObject>();

    bool mdnsEnabled = Settings::Instance()->IsMdnsEnabled;
    String mdnsHostname = Settings::Instance()->MdnsHostname;
    if (!doc["mdns-enabled"].isNull())
    {
        if (!doc["mdns-enabled"].is<bool>())
        {
            return R"({"status":"error","message":"Die mDNS-Aktivierung muss ein Wahrheitswert sein."})";
        }
        mdnsEnabled = doc["mdns-enabled"].as<bool>();
    }
    if (!doc["mdns-hostname"].isNull())
    {
        if (!doc["mdns-hostname"].is<String>())
        {
            return R"({"status":"error","message":"Der mDNS-Hostname muss Text sein."})";
        }
        mdnsHostname = doc["mdns-hostname"].as<String>();
    }
    if (!IsValidMdnsHostname(mdnsHostname))
    {
        return R"({"status":"error","message":"Der mDNS-Hostname muss 1 bis 63 Kleinbuchstaben, Ziffern oder Bindestriche enthalten und mit Buchstabe oder Ziffer beginnen und enden."})";
    }

    const bool hasAnyRs485Pin = !doc["rs485-rx-pin"].isNull() ||
                                !doc["rs485-tx-pin"].isNull() ||
                                !doc["rs485-de-pin"].isNull();
    if (hasAnyRs485Pin)
    {
        uint8_t rxPin = 0;
        uint8_t txPin = 0;
        uint8_t enablePin = 0;
        if (!ParseRs485Pin(doc["rs485-rx-pin"], rxPin) ||
            !ParseRs485Pin(doc["rs485-tx-pin"], txPin) ||
            !ParseRs485Pin(doc["rs485-de-pin"], enablePin))
        {
            return R"({"status":"error","message":"RX, TX und DE/RE müssen ganze GPIO-Nummern sein."})";
        }
        if (!IsValidRs485PinSet(rxPin, txPin, enablePin))
        {
            return R"({"status":"error","message":"Die GPIOs sind ungültig, reserviert, nicht als Ausgang geeignet oder mehrfach vergeben."})";
        }
    }
    const uint8_t rs485RxPin = hasAnyRs485Pin ? static_cast<uint8_t>(doc["rs485-rx-pin"].as<float>()) : Settings::Instance()->Rs485RxPin;
    const uint8_t rs485TxPin = hasAnyRs485Pin ? static_cast<uint8_t>(doc["rs485-tx-pin"].as<float>()) : Settings::Instance()->Rs485TxPin;
    const uint8_t rs485EnablePin = hasAnyRs485Pin ? static_cast<uint8_t>(doc["rs485-de-pin"].as<float>()) : Settings::Instance()->Rs485EnablePin;

    uint8_t ledDataPin = Settings::Instance()->LedDataPin;
    uint8_t ledCount = Settings::Instance()->LedCount;
    uint8_t ledAutoBrightnessPercent = Settings::Instance()->LedAutoBrightnessPercent;
    uint8_t ledFaultBlinkIntervalSeconds = Settings::Instance()->LedFaultBlinkIntervalSeconds;
    if ((!doc["led-data-pin"].isNull() &&
         !ParseBoundedSetting(doc["led-data-pin"], 0, 39, ledDataPin)) ||
        (!doc["led-count"].isNull() &&
         !ParseBoundedSetting(doc["led-count"], 1, 8, ledCount)) ||
        (!doc["led-auto-brightness-percent"].isNull() &&
         !ParseBoundedSetting(doc["led-auto-brightness-percent"], 1, 30, ledAutoBrightnessPercent)) ||
        (!doc["led-fault-interval-s"].isNull() &&
         !ParseBoundedSetting(doc["led-fault-interval-s"], 1, 30, ledFaultBlinkIntervalSeconds)))
    {
        return R"({"status":"error","message":"LED-Anzahl, GPIO, Helligkeit oder Blinkintervall liegen außerhalb des gültigen Bereichs."})";
    }
    if (!IsAllowedLedPin(ledDataPin) ||
        ledDataPin == rs485RxPin || ledDataPin == rs485TxPin || ledDataPin == rs485EnablePin)
    {
        return R"({"status":"error","message":"Der LED-GPIO ist ungültig oder wird bereits für RS-485 verwendet."})";
    }

    if (doc["device-name"].is<String>())
    {
        Settings::Instance()->DeviceName = doc["device-name"].as<String>();
    }
    if (doc["wifi-ssid"].is<String>())
    {
        Settings::Instance()->WifiSsid = doc["wifi-ssid"].as<String>();
    }
    if (doc["wifi-password"].is<String>())
    {
        Settings::Instance()->WifiPassword = doc["wifi-password"].as<String>();
    }
    if (doc["mqtt-enabled"].is<bool>())
    {
        Settings::Instance()->IsMqttEnabled = doc["mqtt-enabled"].as<bool>();
    }
    if (doc["mqtt-server"].is<String>())
    {
        Settings::Instance()->MqttServer = doc["mqtt-server"].as<String>();
    }
    if (doc["mqtt-port"].is<uint16_t>())
    {
        Settings::Instance()->MqttPort = doc["mqtt-port"].as<uint16_t>();
    }
    if (doc["mqtt-user"].is<String>())
    {
        Settings::Instance()->MqttUser = doc["mqtt-user"].as<String>();
    }
    if (doc["mqtt-password"].is<String>())
    {
        Settings::Instance()->MqttPassword = doc["mqtt-password"].as<String>();
    }
    if (doc["board-type"].is<String>())
    {
#if defined(BOARD_WT32_ETH01)
        Settings::Instance()->BoardType = "generic";
#else
        Settings::Instance()->BoardType = doc["board-type"].as<String>();
#endif
    }
    Settings::Instance()->IsMdnsEnabled = mdnsEnabled;
    Settings::Instance()->MdnsHostname = mdnsHostname;

    // Only sent when the user changed it; persisted before the reply so the reboot that follows cannot lose it
    if (doc["energy-counter-kwh"].is<double>())
    {
        const double kwh = doc["energy-counter-kwh"].as<double>();
        if (kwh < 0.0 || kwh > 4000000.0 || gWallbox == nullptr ||
            !gWallbox->SetEnergyMeterValue(static_cast<uint32_t>(kwh * 1000.0 + 0.5)))
        {
            Logger::Error("Rejected energy counter value %f kWh", kwh);
            return R"({"status": "error", "message": "Der Zählerstand kann noch nicht gesetzt werden, da noch kein Wallbox-Zählerstand vorliegt."})";
        }
    }

    Settings::Instance()->Rs485RxPin = rs485RxPin;
    Settings::Instance()->Rs485TxPin = rs485TxPin;
    Settings::Instance()->Rs485EnablePin = rs485EnablePin;
    Settings::Instance()->LedDataPin = ledDataPin;
    Settings::Instance()->LedCount = ledCount;
    Settings::Instance()->LedAutoBrightnessPercent = ledAutoBrightnessPercent;
    Settings::Instance()->LedFaultBlinkIntervalSeconds = ledFaultBlinkIntervalSeconds;
    Settings::Instance()->WriteToPersistentMemory();
    Settings::Instance()->Print();

    return R"({"status": "ok"})";
}

String WebServer::HandleApiRequestChargingState()
{
    JsonDocument doc;
    const ModbusRTU::ConnectionState modbusState = ModbusRTU::Instance()->GetConnectionState();
    doc["current-limit"] = mCurrentLimitA.load();
    doc["standby-enabled"] = mStandbyEnabled.load();
    doc["modbus-state"] = modbusState == ModbusRTU::ConnectionState::Connected
                              ? "connected"
                              : modbusState == ModbusRTU::ConnectionState::Disconnected
                                    ? "disconnected"
                                    : "unknown";
    doc["vehicle-state"] = mVehicleState.load();
    doc["has-vehicle-state"] = mHasVehicleState.load();
    doc["charging-power-w"] = mChargingPowerW.load();
    doc["has-charging-power"] = mHasChargingPower.load();
    doc["failsafe-current-a"] = mFailsafeCurrentA.load();
    doc["has-failsafe-current"] = mHasFailsafeCurrent.load();
    doc["energy-meter-kwh"] = mEnergyMeterKWh.load();
    doc["has-energy-meter"] = mHasEnergyMeterValue.load();
    doc["energy-raw-wh"] = mEnergyRawWh.load();
    doc["energy-offset-wh"] = mEnergyOffsetWh.load();
    doc["has-energy-diagnostics"] = mHasEnergyDiagnostics.load();
    doc["charging-current-phase1-a"] = mChargingCurrentPhase1A.load();
    doc["charging-current-phase2-a"] = mChargingCurrentPhase2A.load();
    doc["charging-current-phase3-a"] = mChargingCurrentPhase3A.load();
    doc["has-charging-currents"] = mHasChargingCurrents.load();
    doc["charging-voltage-phase1-v"] = mChargingVoltagePhase1V.load();
    doc["charging-voltage-phase2-v"] = mChargingVoltagePhase2V.load();
    doc["charging-voltage-phase3-v"] = mChargingVoltagePhase3V.load();
    doc["has-charging-voltages"] = mHasChargingVoltages.load();
    doc["temperature-c"] = mTemperatureC.load();
    doc["has-temperature"] = mHasTemperature.load();
    const LEDController::State ledState = LEDController::GetState();
    doc["led-ready"] = ledState.ready;
    doc["led-mode"] = ledState.mode == LEDController::Mode::Automatic ? "auto" : "manual";
    doc["led-on"] = ledState.on;
    doc["led-brightness"] = ledState.brightness;
    doc["led-color-r"] = ledState.red;
    doc["led-color-g"] = ledState.green;
    doc["led-color-b"] = ledState.blue;

    String jsonResponse;
    serializeJson(doc, jsonResponse);
    return jsonResponse;
}

String WebServer::HandleApiRequestChargingControl(uint8_t *data, size_t len, int &statusCode)
{
    JsonDocument jsonBuffer;
    DeserializationError error = deserializeJson(jsonBuffer, data, len);
    if (error)
    {
        statusCode = 400;
        return R"({"status":"error","message":"Die Anfrage enthält kein gültiges JSON."})";
    }

    JsonObjectConst doc = jsonBuffer.as<JsonObjectConst>();
    const bool hasCurrentLimit = !doc["current-limit"].isNull();
    const bool hasStandbyEnabled = !doc["standby-enabled"].isNull();
    if (!hasCurrentLimit && !hasStandbyEnabled)
    {
        statusCode = 400;
        return R"({"status":"error","message":"Gib mindestens einen Wert für Ladestrom oder Standby an."})";
    }
    if ((hasCurrentLimit && !doc["current-limit"].is<float>()) ||
        (hasStandbyEnabled && !doc["standby-enabled"].is<bool>()))
    {
        statusCode = 400;
        return R"({"status":"error","message":"Der Ladestrom oder Standby-Wert ist ungültig."})";
    }

    float currentLimitA = 0.0f;
    if (hasCurrentLimit)
    {
        currentLimitA = doc["current-limit"].as<float>();
        if (!std::isfinite(currentLimitA) ||
            (currentLimitA != 0.0f &&
             (currentLimitA < Constants::HeidelbergWallbox::MinChargingCurrentA ||
              currentLimitA > Constants::HeidelbergWallbox::MaxChargingCurrentA)))
        {
            statusCode = 400;
            return R"({"status":"error","message":"Der Ladestrom muss 0 A oder zwischen 6 und 16 A liegen."})";
        }
    }

    if (gChargingControlQueue == nullptr)
    {
        statusCode = 503;
        return R"({"status":"error","message":"Die Ladesteuerung ist derzeit nicht verfügbar."})";
    }

    const uint32_t requestId = gNextChargingControlRequestId.fetch_add(1) + 1;
    ChargingControlCommand command{
        requestId,
        hasCurrentLimit,
        currentLimitA,
        hasStandbyEnabled,
        hasStandbyEnabled && doc["standby-enabled"].as<bool>()};
    gLastChargingControlRequestId.store(requestId);
    gLastChargingControlStatus.store(1);
    if (xQueueSend(gChargingControlQueue, &command, 0) != pdTRUE)
    {
        gLastChargingControlStatus.store(3);
        statusCode = 503;
        return R"({"status":"error","message":"Die Warteschlange für die Ladesteuerung ist voll. Bitte versuche es erneut."})";
    }

    statusCode = 202;
    JsonDocument response;
    response["status"] = "accepted";
    response["request-id"] = requestId;
    String jsonResponse;
    serializeJson(response, jsonResponse);
    return jsonResponse;
}

String WebServer::HandleApiRequestLedControl(uint8_t *data, size_t len, int &statusCode)
{
    LEDController::Command command{};
    if (!LEDCommandParser::Parse(data, len, command))
    {
        statusCode = 400;
        return R"({"status":"error","message":"Ungültiger LED-Befehl. Prüfe Modus, Farbe, Helligkeit und Zustand."})";
    }

    if (!LEDController::QueueCommand(command))
    {
        statusCode = 503;
        return R"({"status":"error","message":"LED-Ausgabe ist nicht verfügbar oder die Befehlswarteschlange ist voll."})";
    }

    statusCode = 202;
    return R"({"status":"accepted"})";
}

String WebServer::HandleApiRequestChargingControlStatus()
{
    JsonDocument doc;
    const uint32_t requestId = gLastChargingControlRequestId.load();
    const uint8_t status = gLastChargingControlStatus.load();
    doc["request-id"] = requestId;
    switch (status)
    {
    case 1:
        doc["status"] = "pending";
        break;
    case 2:
        doc["status"] = "ok";
        break;
    case 3:
        doc["status"] = "error";
        doc["message"] = "Der Ladestrom konnte nicht eingestellt werden.";
        break;
    case 4:
        doc["status"] = "error";
        doc["message"] = "Der Standby-Modus konnte nicht geändert werden.";
        break;
    case 5:
        doc["status"] = "error";
        doc["message"] = "Der Ladestrom wurde gesetzt, aber der Standby-Modus konnte nicht geändert werden.";
        break;
    default:
        doc["status"] = "idle";
        break;
    }

    String jsonResponse;
    serializeJson(doc, jsonResponse);
    return jsonResponse;
}

// Handles the API request
String WebServer::HandleApiRequestReboot()
{
    Logger::Info("Received REST API request: restarting ESP32");

    Settings::Instance()->DeInit();
    ESP.restart();

    return R"({"status": "ok"})";
}

// Handles firmware upload for OTA flashing
bool WebServer::HandleFirmwareUpload(AsyncWebServerRequest *request, String filename, size_t index, uint8_t *data, size_t len, bool final)
{
    if (index == 0)
    {
        // First packet
        Logger::Info("Updating firmware: %s", filename.c_str());
        if (!Update.begin(UPDATE_SIZE_UNKNOWN))
        {
            Logger::Error("Starting firmware update failed: %s", Update.errorString());
            return false;
        }
    }

    if (Update.write(data, len) != len)
    {
        Logger::Error("Processing firmware update failed: %s", Update.errorString());
        return false;
    }

    if (final)
    {
        // Last packet
        if (Update.end(true))
        {
            Logger::Info("Firmware update complete");
        }
        else
        {
            Logger::Error("Finishing firmware update failed: %s", Update.errorString());
            return false;
        }
    }

    return true;
}

// Checks if any REST API calls have been made
bool WebServer::HadActivity()
{
    return mHadActivity;
}

void WebServer::ProcessEvents()
{
    if (gChargingControlQueue == nullptr)
    {
        return;
    }

    ChargingControlCommand command{};
    if (xQueueReceive(gChargingControlQueue, &command, 0) != pdTRUE)
    {
        return;
    }

    if (gWallbox == nullptr)
    {
        Logger::Error("Web charging control: wallbox is not initialized");
        SetChargingControlStatus(command.requestId, command.hasCurrentLimit ? 3 : 4);
        return;
    }

    bool currentApplied = false;
    if (command.hasCurrentLimit)
    {
        currentApplied = gWallbox->SetChargingCurrentLimit(command.currentLimitA);
        if (!currentApplied)
        {
            Logger::Error("Web charging control: could not set current limit to %f A", command.currentLimitA);
            SetChargingControlStatus(command.requestId, 3);
            return;
        }
        mCurrentLimitA.store(command.currentLimitA);
    }

    if (command.hasStandbyEnabled)
    {
        if (!gWallbox->SetStandbyEnabled(command.standbyEnabled))
        {
            Logger::Error("Web charging control: could not set standby to %d", command.standbyEnabled);
            SetChargingControlStatus(command.requestId, currentApplied ? 5 : 4);
            return;
        }
        mStandbyEnabled.store(command.standbyEnabled);
    }

    SetChargingControlStatus(command.requestId, 2);
}

void WebServer::RefreshChargingState()
{
    const uint32_t now = millis();
    const uint32_t lastRequestMs = mLastWallboxDataRequestMs.load();
    if (!Constants::WebServer::Enabled || gWallbox == nullptr || lastRequestMs == 0 ||
        now - lastRequestMs > Constants::WebServer::WallboxDataRequestTimeoutMs ||
        now - mLastWallboxDataUpdateMs < Constants::WebServer::WallboxDataPollIntervalMs)
    {
        return;
    }

    mLastWallboxDataUpdateMs = now;

    switch (mWallboxDataPollIndex)
    {
    case 0:
    {
        const VehicleState vehicleState = gWallbox->GetState();
        LEDController::UpdateVehicleState(vehicleState);
        mVehicleState.store(static_cast<uint8_t>(vehicleState));
        mHasVehicleState.store(true);
        break;
    }
    case 1:
        mCurrentLimitA.store(gWallbox->GetChargingCurrentLimit());
        mHasCurrentLimit.store(true);
        if (mHasStandby.load())
        {
            mHasChargingState.store(true);
        }
        break;
    case 2:
        mStandbyEnabled.store(gWallbox->GetStandbyEnabled());
        mHasStandby.store(true);
        if (mHasCurrentLimit.load())
        {
            mHasChargingState.store(true);
        }
        break;
    case 3:
        mChargingPowerW.store(gWallbox->GetChargingPower());
        mHasChargingPower.store(true);
        break;
    case 4:
        mFailsafeCurrentA.store(gWallbox->GetFailsafeCurrent());
        mHasFailsafeCurrent.store(true);
        break;
    case 5:
    {
        if (gWallbox->HasEnergyMeterValue())
        {
            mEnergyMeterKWh.store(gWallbox->GetEnergyMeterValue() * Constants::General::FactorWhToKWh);
            mHasEnergyMeterValue.store(true);
        }
        else
        {
            mHasEnergyMeterValue.store(false);
        }

        int64_t offsetWh = 0;
        uint32_t rawWh = 0;
        const bool hasDiagnostics = gWallbox->GetEnergyMeterDiagnostics(offsetWh, rawWh);
        mHasEnergyDiagnostics.store(hasDiagnostics);
        if (hasDiagnostics)
        {
            mEnergyRawWh.store(rawWh);
            mEnergyOffsetWh.store(static_cast<float>(offsetWh));
        }
        break;
    }
    case 6:
    {
        float c1A = 0.0f;
        float c2A = 0.0f;
        float c3A = 0.0f;
        const bool hasCurrents = gWallbox->GetChargingCurrents(c1A, c2A, c3A);
        mHasChargingCurrents.store(hasCurrents);
        if (hasCurrents)
        {
            mChargingCurrentPhase1A.store(c1A);
            mChargingCurrentPhase2A.store(c2A);
            mChargingCurrentPhase3A.store(c3A);
        }
        break;
    }
    case 7:
    {
        float v1V = 0.0f;
        float v2V = 0.0f;
        float v3V = 0.0f;
        const bool hasVoltages = gWallbox->GetChargingVoltages(v1V, v2V, v3V);
        mHasChargingVoltages.store(hasVoltages);
        if (hasVoltages)
        {
            mChargingVoltagePhase1V.store(v1V);
            mChargingVoltagePhase2V.store(v2V);
            mChargingVoltagePhase3V.store(v3V);
        }
        break;
    }
    case 8:
        mTemperatureC.store(gWallbox->GetTemperature());
        mHasTemperature.store(true);
        break;
    }

    mWallboxDataPollIndex = (mWallboxDataPollIndex + 1) % 9;
}