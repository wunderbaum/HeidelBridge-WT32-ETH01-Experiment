#include <Arduino.h>
#include <Preferences.h>
#include "../Components/Logger/Logger.h"
#include "Constants.h"
#include "Settings.h"

Preferences gPreferences;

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
    BoardType = gPreferences.getString("board_type", "generic");
    IsMdnsEnabled = gPreferences.getBool("mdns_enabled", true);
    MdnsHostname = gPreferences.getString("mdns_hostname", "heidelbridge");
#if defined(BOARD_ESP32C3)
    Rs485RxPin = gPreferences.getUChar("rs485_rx", 4);
    Rs485TxPin = gPreferences.getUChar("rs485_tx", 5);
    Rs485EnablePin = gPreferences.getUChar("rs485_de", 10);
#else
    Rs485RxPin = gPreferences.getUChar("rs485_rx", 18);
    Rs485TxPin = gPreferences.getUChar("rs485_tx", 19);
    Rs485EnablePin = gPreferences.getUChar("rs485_de", 21);
#endif
    LedDataPin = gPreferences.getUChar("led_pin", LedDataPin);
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
    Logger::Debug(" > WS2812: GPIO=%u LEDs=%u auto-brightness=%u%% Modbus-blink=%us",
                  LedDataPin, LedCount, LedAutoBrightnessPercent, LedFaultBlinkIntervalSeconds);
}