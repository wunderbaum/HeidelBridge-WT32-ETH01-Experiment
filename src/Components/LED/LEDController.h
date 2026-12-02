#pragma once

#include <cstdint>
#include "../Wallbox/IWallbox.h"

namespace LEDController
{
    enum class Mode : uint8_t
    {
        Automatic,
        Manual
    };

    struct Command
    {
        bool setMode{};
        Mode mode{Mode::Automatic};
        bool setOn{};
        bool on{};
        bool setBrightness{};
        uint8_t brightness{};
        bool setColor{};
        uint8_t red{};
        uint8_t green{};
        uint8_t blue{};
    };

    struct State
    {
        Mode mode{Mode::Automatic};
        bool on{};
        uint8_t brightness{64};
        uint8_t red{};
        uint8_t green{};
        uint8_t blue{};
        bool ready{};
    };

    bool Init();
    bool QueueCommand(const Command &command);
    // Called by the low-priority LED task.
    void ProcessEvents();
    void UpdateModbusStatus(bool statusKnown, bool connected);
    void UpdateVehicleState(VehicleState state);
    State GetState();
}
