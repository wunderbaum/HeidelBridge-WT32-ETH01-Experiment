#include <Arduino.h>
#include <Preferences.h>
#include "../Components/Logger/Logger.h"
#include "Constants.h"
#include "Settings.h"

Preferences gPreferences;

#if defined(BOARD_WT32_ETH01)
namespace
{
    bool IsWt32Eth01OutputPin(uint8_t pin)
    {
        constexpr uint8_t outputPins[] = {4, 14, 15, 33};
        for (const uint8_t outputPin : outputPins)
        {
            if (pin == outputPin)
            {
                return true;
            }
        }
        return false;
    }

    bool IsWt32Eth01LedPin(uint8_t pin)
    {
        return IsWt32Eth01OutputPin(pin) || pin == 17 || pin == 32;
    }

    bool IsWt32Eth01RxPin(uint8_t pin)
    {
        return pin == 35 || pin == 36 || pin == 39;
    }
}
#endif

Settings *Settings::Instance()
{
    static Settings instance;
    return &instance;
}

void Settings::Init()
{
    Logger::Debug("Initializing persistent settings");
    gPreferences.begin("heidelbridge", false);
}

// Deinitializes the settings
void Settings::DeInit()
{
    Logger::Debug("Deinitializing persistent settings");
    gPreferences.end();
}

// Read all settings from SPIFstorageFS
void Settings::ReadFromPersistentMemory()
{
    Logger::Trace("Reading settings from persistent memory");

    DeviceName = gPreferences.getString("device_name", "HeidelBridge");
    WifiSsid = gPreferences.getString("wifi_ssid");
    WifiPassword = gPreferences.getString("wifi_password");
    IsMqttEnabled = gPreferences.getBool("mqtt_enabled");
    MqttPort = gPreferences.getUShort("mqtt_port", 1883);
    MqttServer = gPreferences.getString("mqtt_server");
    MqttUser = gPreferences.getString("mqtt_user");
    MqttPassword = gPreferences.getString("mqtt_password");
#if defined(BOARD_WT32_ETH01)
    BoardType = "generic";
#else
    BoardType = gPreferences.getString("board_type", "generic");
#endif
    IsMdnsEnabled = gPreferences.getBool("mdns_enabled", true);
    MdnsHostname = gPreferences.getString("mdns_hostname", "heidelbridge");
#if defined(BOARD_ESP32C3)
    Rs485RxPin = gPreferences.getUChar("rs485_rx", 4);
    Rs485TxPin = gPreferences.getUChar("rs485_tx", 5);
    Rs485EnablePin = gPreferences.getUChar("rs485_de", 10);
#elif defined(BOARD_WT32_ETH01)
    Rs485RxPin = gPreferences.getUChar("rs485_rx", 35);
    Rs485TxPin = gPreferences.getUChar("rs485_tx", 14);
    Rs485EnablePin = gPreferences.getUChar("rs485_de", 33);
#else
    Rs485RxPin = gPreferences.getUChar("rs485_rx", 18);
    Rs485TxPin = gPreferences.getUChar("rs485_tx", 19);
    Rs485EnablePin = gPreferences.getUChar("rs485_de", 21);
#endif
    LedDataPin = gPreferences.getUChar("led_pin", LedDataPin);
#if defined(BOARD_WT32_ETH01)
    if (!IsWt32Eth01RxPin(Rs485RxPin) ||
        !IsWt32Eth01OutputPin(Rs485TxPin) ||
        !IsWt32Eth01OutputPin(Rs485EnablePin) ||
        Rs485RxPin == Rs485TxPin ||
        Rs485RxPin == Rs485EnablePin ||
        Rs485TxPin == Rs485EnablePin)
    {
        Logger::Warning("Invalid WT32-ETH01 RS-485 pin settings; restoring safe defaults");
        Rs485RxPin = 35;
        Rs485TxPin = 14;
        Rs485EnablePin = 33;
    }

    const uint8_t ledOutputPins[] = {4, 14, 15, 17, 32, 33};
    if (!IsWt32Eth01LedPin(LedDataPin) ||
        LedDataPin == Rs485RxPin ||
        LedDataPin == Rs485TxPin ||
        LedDataPin == Rs485EnablePin)
    {
        LedDataPin = 0;
        for (const uint8_t ledOutputPin : ledOutputPins)
        {
            if (ledOutputPin != Rs485RxPin &&
                ledOutputPin != Rs485TxPin &&
                ledOutputPin != Rs485EnablePin)
            {
                LedDataPin = ledOutputPin;
                break;
            }
        }
        Logger::Warning("Invalid WT32-ETH01 LED pin setting; selected GPIO %u", LedDataPin);
    }
#endif
    LedCount = gPreferences.getUChar("led_count", 8);
    LedAutoBrightnessPercent = gPreferences.getUChar("led_auto_pct", 8);
    LedFaultBlinkIntervalSeconds = gPreferences.getUChar("led_fault_s", 3);
}

// Write all settings to storage
void Settings::WriteToPersistentMemory()
{
    Logger::Trace("Writing settings to persistent memory");

    gPreferences.putString("device_name", DeviceName);
    gPreferences.putString("wifi_ssid", WifiSsid);
    gPreferences.putString("wifi_password", WifiPassword);
    gPreferences.putBool("mqtt_enabled", IsMqttEnabled);
    gPreferences.putUShort("mqtt_port", MqttPort);
    gPreferences.putString("mqtt_server", MqttServer);
    gPreferences.putString("mqtt_user", MqttUser);
    gPreferences.putString("mqtt_password", MqttPassword);
    gPreferences.putString("board_type", BoardType);
    gPreferences.putBool("mdns_enabled", IsMdnsEnabled);
    gPreferences.putString("mdns_hostname", MdnsHostname);
    gPreferences.putUChar("rs485_rx", Rs485RxPin);
    gPreferences.putUChar("rs485_tx", Rs485TxPin);
    gPreferences.putUChar("rs485_de", Rs485EnablePin);
    gPreferences.putUChar("led_pin", LedDataPin);
    gPreferences.putUChar("led_count", LedCount);
    gPreferences.putUChar("led_auto_pct", LedAutoBrightnessPercent);
    gPreferences.putUChar("led_fault_s", LedFaultBlinkIntervalSeconds);
}

bool Settings::ReadEnergyCounter(int64_t &offsetWh, uint32_t &publishedWh)
{
    if (!gPreferences.isKey("energy_hwm"))
    {
        return false;
    }
    offsetWh = gPreferences.getLong64("energy_offset", 0);
    publishedWh = gPreferences.getUInt("energy_hwm", 0);
    return true;
}

bool Settings::WriteEnergyOffset(int64_t offsetWh)
{
    return gPreferences.putLong64("energy_offset", offsetWh) == sizeof(offsetWh);
}

bool Settings::WriteEnergyPublished(uint32_t publishedWh)
{
    return gPreferences.putUInt("energy_hwm", publishedWh) == sizeof(publishedWh);
}

// Prints all settings to the logger
void Settings::Print()
{
    Logger::Debug("Using the following device settings:");

    Logger::Debug(" > Device name: %s", DeviceName.c_str());
    Logger::Debug(" > WiFi SSID: %s", WifiSsid.c_str());
    Logger::Debug(" > MQTT enabled: %s", IsMqttEnabled ? "yes" : "no");
    Logger::Debug(" > MQTT server: %s", MqttServer.c_str());
    Logger::Debug(" > MQTT port: %d", MqttPort);
    Logger::Debug(" > MQTT user: %s", MqttUser.c_str());
    Logger::Debug(" > mDNS: %s (%s.local)", IsMdnsEnabled ? "enabled" : "disabled", MdnsHostname.c_str());
    Logger::Debug(" > RS485 GPIOs: RX=%u TX=%u DE/RE=%u", Rs485RxPin, Rs485TxPin, Rs485EnablePin);
#if defined(BOARD_WT32_ETH01)
    Logger::Debug(" > Onboard LEDs: GPIO 5 and 17 (active-low), Modbus blink=%us",
                  LedFaultBlinkIntervalSeconds);
#else
    Logger::Debug(" > WS2812: GPIO=%u LEDs=%u auto-brightness=%u%% Modbus-blink=%us",
                  LedDataPin, LedCount, LedAutoBrightnessPercent, LedFaultBlinkIntervalSeconds);
#endif
}