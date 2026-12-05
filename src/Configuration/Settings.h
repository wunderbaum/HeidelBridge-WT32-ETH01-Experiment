#pragma once

#include <cstdint>

class Settings
{
private:
    Settings() {};

public:
    // Gets the singleton instance of the settings
    static Settings *Instance();

    // Initializes the settings
    void Init();

    // Deinitializes the settings
    void DeInit();

    // Read all settings from storage
    void ReadFromPersistentMemory();

    // Write all settings to storage
    void WriteToPersistentMemory();

    // Prints all settings to the logger
    void Print();

    // Energy counter state, kept out of WriteToPersistentMemory() so a settings save cannot overwrite it with a stale snapshot
    bool ReadEnergyCounter(int64_t &offsetWh, uint32_t &publishedWh);
    bool WriteEnergyOffset(int64_t offsetWh);
    bool WriteEnergyPublished(uint32_t publishedWh);

public:
    String DeviceName{};
    String WifiSsid{};
    String WifiPassword{};
    bool IsMqttEnabled{false};
    String MqttServer{};
    uint16_t MqttPort{1883};
    String MqttUser{};
    String MqttPassword{};
    String BoardType{"generic"};
    bool IsMdnsEnabled{true};
    String MdnsHostname{"heidelbridge"};
#if defined(BOARD_ESP32C3)
    uint8_t Rs485RxPin{4};
    uint8_t Rs485TxPin{5};
    uint8_t Rs485EnablePin{10};
    uint8_t LedDataPin{6};
#elif defined(BOARD_WT32_ETH01)
    uint8_t Rs485RxPin{35};
    uint8_t Rs485TxPin{14};
    uint8_t Rs485EnablePin{33};
    uint8_t LedDataPin{4};
#else
    uint8_t Rs485RxPin{18};
    uint8_t Rs485TxPin{19};
    uint8_t Rs485EnablePin{21};
    uint8_t LedDataPin{23};
#endif
    uint8_t LedCount{8};
    uint8_t LedAutoBrightnessPercent{8};
    uint8_t LedFaultBlinkIntervalSeconds{3};
};