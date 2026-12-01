#include <Arduino.h>
#include <atomic>
#include <driver/rmt.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include "../../Configuration/Settings.h"
#include "../Logger/Logger.h"
#include "LEDController.h"

namespace
{
    constexpr uint8_t MaxLedCount = 8;
    constexpr uint8_t RmtClockDivider = 2;
    constexpr uint16_t ZeroHighTicks = 16;
    constexpr uint16_t ZeroLowTicks = 32;
    constexpr uint16_t OneHighTicks = 32;
    constexpr uint16_t OneLowTicks = 16;
    constexpr uint16_t ResetLowTicks = 3000;
    constexpr uint32_t ModbusFaultBlinkDurationMs = 150;

    constexpr rmt_channel_t LedRmtChannel = RMT_CHANNEL_0;
    constexpr size_t BitsPerLed = 24;
    constexpr size_t RmtItemCount = MaxLedCount * BitsPerLed + 1;
    rmt_item32_t gRmtItems[RmtItemCount]{};
    QueueHandle_t gCommandQueue{};
    LEDController::State gState{};
    std::atomic<bool> gReady{false};
    bool gHasModbusStatus{};
    bool gModbusConnected{};
    uint32_t gModbusFaultSinceMs{};
    bool gLastRenderedModbusFault{};
    bool gLastRenderedFaultPulseOn{};
    VehicleState gVehicleState{VehicleState::Disconnected};
    bool gHasVehicleState{};
    portMUX_TYPE gStateMux = portMUX_INITIALIZER_UNLOCKED;

    bool IsPinConflict()
    {
        const Settings *settings = Settings::Instance();
        return settings->LedDataPin == settings->Rs485RxPin ||
               settings->LedDataPin == settings->Rs485TxPin ||
               settings->LedDataPin == settings->Rs485EnablePin;
    }

    bool IsValidLedPin(uint8_t pin)
    {
#if defined(BOARD_ESP32C3)
        constexpr uint8_t outputPins[] = {0, 1, 3, 4, 5, 6, 7, 10};
#else
        constexpr uint8_t outputPins[] = {4, 13, 14, 16, 17, 18, 19, 21, 22, 23, 25, 26, 27, 32, 33};
#endif
        for (const uint8_t outputPin : outputPins)
        {
            if (pin == outputPin)
            {
                return true;
            }
        }
        return false;
    }

    void ApplyAutomaticColor()
    {
        gState.brightness = static_cast<uint8_t>(
            (Settings::Instance()->LedAutoBrightnessPercent * 255 + 50) / 100);
        if (!gHasModbusStatus)
        {
            gState.on = true;
            gState.red = 255;
            gState.green = 96;
            gState.blue = 0;
        }
        else if (!gModbusConnected)
        {
            gState.on = true;
            gState.red = 255;
            gState.green = 0;
            gState.blue = 0;
        }
        else if (!gHasVehicleState || gVehicleState == VehicleState::Connected)
        {
            gState.on = true;
            gState.red = 255;
            gState.green = 96;
            gState.blue = 0;
        }
        else if (gVehicleState == VehicleState::Charging)
        {
            gState.on = true;
            gState.red = 0;
            gState.green = 255;
            gState.blue = 0;
        }
        else if (gVehicleState == VehicleState::Disconnected)
        {
            gState.on = false;
            gState.red = 0;
            gState.green = 0;
            gState.blue = 0;
        }
        else
        {
            gState.on = true;
            gState.red = 255;
            gState.green = 96;
            gState.blue = 0;
        }
    }

    void EncodeByte(uint8_t value, size_t &itemIndex)
    {
        for (int bit = 7; bit >= 0; --bit)
        {
            const bool set = (value & (1U << bit)) != 0;
            rmt_item32_t &item = gRmtItems[itemIndex++];
            item.level0 = 1;
            item.duration0 = set ? OneHighTicks : ZeroHighTicks;
            item.level1 = 0;
            item.duration1 = set ? OneLowTicks : ZeroLowTicks;
        }
    }

    esp_err_t SendState(const LEDController::State &state, bool automaticPixelEnabled)
    {
        size_t itemIndex = 0;
        const uint8_t configuredLedCount = Settings::Instance()->LedCount;
        for (uint8_t pixel = 0; pixel < MaxLedCount; ++pixel)
        {
            const bool pixelConfigured = pixel < configuredLedCount;
            const bool pixelEnabled = pixelConfigured &&
                                      (state.mode == LEDController::Mode::Manual ||
                                       (pixel == 0 && automaticPixelEnabled));
            const bool pixelOn = state.on && pixelEnabled;
            const uint8_t red = pixelOn
                ? static_cast<uint8_t>((static_cast<uint16_t>(state.red) * state.brightness + 127) / 255)
                : 0;
            const uint8_t green = pixelOn
                ? static_cast<uint8_t>((static_cast<uint16_t>(state.green) * state.brightness + 127) / 255)
                : 0;
            const uint8_t blue = pixelOn
                ? static_cast<uint8_t>((static_cast<uint16_t>(state.blue) * state.brightness + 127) / 255)
                : 0;

            EncodeByte(green, itemIndex);
            EncodeByte(red, itemIndex);
            EncodeByte(blue, itemIndex);
        }

        rmt_item32_t &reset = gRmtItems[itemIndex];
        reset.level0 = 0;
        reset.duration0 = ResetLowTicks;
        reset.level1 = 0;
        reset.duration1 = 1;
        return rmt_write_items(LedRmtChannel, gRmtItems, static_cast<int>(RmtItemCount), true);
    }

    void ReportTransmissionResult(esp_err_t result)
    {
        if (result == ESP_OK)
        {
            return;
        }

        Logger::Error("WS2812: RMT transmission failed: %s", esp_err_to_name(result));
        gReady.store(false);
        portENTER_CRITICAL(&gStateMux);
        gState.ready = false;
        portEXIT_CRITICAL(&gStateMux);
    }

    void RenderState(const LEDController::State &state)
    {
        if (!gReady.load())
        {
            return;
        }

        const bool modbusFault = state.mode == LEDController::Mode::Automatic &&
                                 gHasModbusStatus && !gModbusConnected;
        const uint32_t blinkPeriodMs =
            static_cast<uint32_t>(Settings::Instance()->LedFaultBlinkIntervalSeconds) * 1000;
        const bool faultPulseOn = modbusFault &&
                                  (millis() - gModbusFaultSinceMs) % blinkPeriodMs <
                                      ModbusFaultBlinkDurationMs;
        gLastRenderedModbusFault = modbusFault;
        gLastRenderedFaultPulseOn = faultPulseOn;
        ReportTransmissionResult(SendState(state, !modbusFault || faultPulseOn));
    }

    void ApplyCommand(const LEDController::Command &command)
    {
        LEDController::State nextState;
        bool changed = false;
        portENTER_CRITICAL(&gStateMux);
        if (command.setMode && gState.mode != command.mode)
        {
            gState.mode = command.mode;
            changed = true;
        }
        if (command.setBrightness && gState.brightness != command.brightness)
        {
            gState.brightness = command.brightness;
            changed = true;
        }
        if (command.setColor &&
            (gState.red != command.red || gState.green != command.green || gState.blue != command.blue))
        {
            gState.red = command.red;
            gState.green = command.green;
            gState.blue = command.blue;
            changed = true;
        }
        if (command.setOn && gState.on != command.on)
        {
            gState.on = command.on;
            changed = true;
        }
        if (gState.mode == LEDController::Mode::Automatic)
        {
            const bool wasOn = gState.on;
            const uint8_t wasRed = gState.red;
            const uint8_t wasGreen = gState.green;
            const uint8_t wasBlue = gState.blue;
            ApplyAutomaticColor();
            changed = changed || wasOn != gState.on || wasRed != gState.red ||
                      wasGreen != gState.green || wasBlue != gState.blue;
        }
        nextState = gState;
        portEXIT_CRITICAL(&gStateMux);

        if (changed)
        {
            RenderState(nextState);
        }
    }
}

bool LEDController::Init()
{
    const Settings *settings = Settings::Instance();
#if !defined(BOARD_ESP32C3)
    if (settings->BoardType == "lilygo")
    {
        Logger::Warning("WS2812 disabled: LED output pin is not assigned for the LilyGo board");
        return false;
    }
#endif
    if (!IsValidLedPin(settings->LedDataPin))
    {
        Logger::Error("WS2812 disabled: GPIO %u is not a supported output pin", settings->LedDataPin);
        return false;
    }
    if (settings->LedCount == 0 || settings->LedCount > MaxLedCount ||
        settings->LedAutoBrightnessPercent == 0 || settings->LedAutoBrightnessPercent > 30 ||
        settings->LedFaultBlinkIntervalSeconds == 0 || settings->LedFaultBlinkIntervalSeconds > 30)
    {
        Logger::Error("WS2812 disabled: LED settings are outside supported limits");
        return false;
    }
    if (IsPinConflict())
    {
        Logger::Error("WS2812 disabled: GPIO %u conflicts with an RS-485 pin", settings->LedDataPin);
        return false;
    }

    gCommandQueue = xQueueCreate(4, sizeof(Command));
    if (gCommandQueue == nullptr)
    {
        Logger::Error("WS2812 disabled: could not create LED command queue");
        return false;
    }

    rmt_config_t config = RMT_DEFAULT_CONFIG_TX(
        static_cast<gpio_num_t>(settings->LedDataPin), LedRmtChannel);
    config.clk_div = RmtClockDivider;
    config.tx_config.carrier_en = false;
    config.tx_config.idle_output_en = true;
    config.tx_config.idle_level = RMT_IDLE_LEVEL_LOW;
    esp_err_t result = rmt_config(&config);
    if (result != ESP_OK)
    {
        Logger::Error("WS2812 disabled: RMT configuration failed: %s", esp_err_to_name(result));
        vQueueDelete(gCommandQueue);
        gCommandQueue = nullptr;
        return false;
    }

    result = rmt_driver_install(LedRmtChannel, 0, 0);
    if (result != ESP_OK)
    {
        Logger::Error("WS2812 disabled: RMT driver installation failed: %s", esp_err_to_name(result));
        vQueueDelete(gCommandQueue);
        gCommandQueue = nullptr;
        return false;
    }

    portENTER_CRITICAL(&gStateMux);
    gState.ready = true;
    gState.mode = Mode::Automatic;
    gState.on = false;
    gState.brightness = static_cast<uint8_t>(
        (settings->LedAutoBrightnessPercent * 255 + 50) / 100);
    gHasModbusStatus = false;
    gModbusConnected = false;
    gModbusFaultSinceMs = 0;
    gLastRenderedModbusFault = false;
    gLastRenderedFaultPulseOn = false;
    gHasVehicleState = false;
    portEXIT_CRITICAL(&gStateMux);
    gReady.store(true);

    Logger::Info("WS2812 initialized: %u LEDs on GPIO %u using RMT",
                 settings->LedCount, settings->LedDataPin);
    return true;
}

bool LEDController::QueueCommand(const Command &command)
{
    return gCommandQueue != nullptr && gReady.load() &&
           xQueueSend(gCommandQueue, &command, 0) == pdTRUE;
}

void LEDController::ProcessEvents()
{
    if (gCommandQueue == nullptr)
    {
        return;
    }

    if (!gReady.load())
    {
        return;
    }

    Command command{};
    if (xQueueReceive(gCommandQueue, &command, 0) == pdTRUE)
    {
        ApplyCommand(command);
    }

    const State state = GetState();
    const bool modbusFault = state.mode == Mode::Automatic &&
                             gHasModbusStatus && !gModbusConnected;
    const uint32_t blinkPeriodMs =
        static_cast<uint32_t>(Settings::Instance()->LedFaultBlinkIntervalSeconds) * 1000;
    const bool faultPulseOn = modbusFault &&
                              (millis() - gModbusFaultSinceMs) % blinkPeriodMs <
                                  ModbusFaultBlinkDurationMs;
    if (modbusFault != gLastRenderedModbusFault ||
        faultPulseOn != gLastRenderedFaultPulseOn)
    {
        RenderState(state);
    }
}

void LEDController::UpdateVehicleState(VehicleState state)
{
    State nextState;
    bool changed = false;
    portENTER_CRITICAL(&gStateMux);
    gHasVehicleState = true;
    gVehicleState = state;
    if (gState.mode == Mode::Automatic)
    {
        const bool wasOn = gState.on;
        const uint8_t wasRed = gState.red;
        const uint8_t wasGreen = gState.green;
        const uint8_t wasBlue = gState.blue;
        ApplyAutomaticColor();
        changed = wasOn != gState.on || wasRed != gState.red ||
                  wasGreen != gState.green || wasBlue != gState.blue;
    }
    nextState = gState;
    portEXIT_CRITICAL(&gStateMux);

    if (changed)
    {
        RenderState(nextState);
    }
}

void LEDController::UpdateModbusStatus(bool statusKnown, bool connected)
{
    State nextState;
    bool changed = false;
    portENTER_CRITICAL(&gStateMux);
    const bool wasModbusFault = gHasModbusStatus && !gModbusConnected;
    gHasModbusStatus = statusKnown;
    gModbusConnected = connected;
    const bool isModbusFault = statusKnown && !connected;
    if (isModbusFault && !wasModbusFault)
    {
        gModbusFaultSinceMs = millis();
    }
    if (gState.mode == Mode::Automatic)
    {
        const bool wasOn = gState.on;
        const uint8_t wasRed = gState.red;
        const uint8_t wasGreen = gState.green;
        const uint8_t wasBlue = gState.blue;
        ApplyAutomaticColor();
        changed = wasOn != gState.on || wasRed != gState.red ||
                  wasGreen != gState.green || wasBlue != gState.blue;
    }
    nextState = gState;
    portEXIT_CRITICAL(&gStateMux);

    if (changed)
    {
        RenderState(nextState);
    }
}

LEDController::State LEDController::GetState()
{
    State state;
    portENTER_CRITICAL(&gStateMux);
    state = gState;
    portEXIT_CRITICAL(&gStateMux);
    return state;
}
