#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>

class AsyncWebServerRequest;

class WebServer
{
public:
    // Gets the singleton instance
    static WebServer *Instance();

    // Initializes the asynchronous web server
    void Init();

    // Checks if any REST API calls have been made
    bool HadActivity();

    // Processes queued charging commands and refreshes the cached wallbox state
    void ProcessEvents();
    void RefreshChargingState();

private:
    // Handles the API request
    String HandleApiRequestGetVersion();

    // Handles the API request
    String HandleApiRequestGetWifiScanStatus();

    // Handles the API request
    String HandleApiRequestStartWifiScan();

    String HandleApiRequestSystemStatus();

    // Handles the API request
    String HandleApiRequestSettingsRead(AsyncWebServerRequest *request);

    // Handles the API request
    String HandleApiRequestSettingsWrite(AsyncWebServerRequest *request, uint8_t *data);

    String HandleApiRequestChargingState();

    String HandleApiRequestChargingControl(uint8_t *data, size_t len, int &statusCode);
    String HandleApiRequestLedControl(uint8_t *data, size_t len, int &statusCode);
    String HandleApiRequestChargingControlStatus();

    // Handles the API request
    String HandleApiRequestReboot();

    // Handles firmware upload for OTA flashing
    bool HandleFirmwareUpload(AsyncWebServerRequest *request, String filename, size_t index, uint8_t *data, size_t len, bool final);

private:
    bool mHadActivity{};
    std::atomic<float> mCurrentLimitA{0.0f};
    std::atomic<bool> mStandbyEnabled{false};
    std::atomic<bool> mHasChargingState{false};
    std::atomic<bool> mHasCurrentLimit{false};
    std::atomic<bool> mHasStandby{false};
    std::atomic<uint32_t> mLastWallboxDataRequestMs{0};
    std::atomic<uint8_t> mVehicleState{0};
    std::atomic<bool> mHasVehicleState{false};
    std::atomic<float> mChargingPowerW{0.0f};
    std::atomic<bool> mHasChargingPower{false};
    std::atomic<float> mFailsafeCurrentA{0.0f};
    std::atomic<bool> mHasFailsafeCurrent{false};
    std::atomic<float> mEnergyMeterKWh{0.0f};
    std::atomic<bool> mHasEnergyMeterValue{false};
    std::atomic<uint32_t> mEnergyRawWh{0};
    std::atomic<float> mEnergyOffsetWh{0.0f};
    std::atomic<bool> mHasEnergyDiagnostics{false};
    std::atomic<float> mChargingCurrentPhase1A{0.0f};
    std::atomic<float> mChargingCurrentPhase2A{0.0f};
    std::atomic<float> mChargingCurrentPhase3A{0.0f};
    std::atomic<bool> mHasChargingCurrents{false};
    std::atomic<float> mChargingVoltagePhase1V{0.0f};
    std::atomic<float> mChargingVoltagePhase2V{0.0f};
    std::atomic<float> mChargingVoltagePhase3V{0.0f};
    std::atomic<bool> mHasChargingVoltages{false};
    std::atomic<float> mTemperatureC{0.0f};
    std::atomic<bool> mHasTemperature{false};
    uint32_t mLastWallboxDataUpdateMs{};
    uint8_t mWallboxDataPollIndex{};
};