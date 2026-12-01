#pragma once

#include <cstddef>
#include <cstdint>
#include "LEDController.h"

namespace LEDCommandParser
{
    bool Parse(const uint8_t *payload, size_t length, LEDController::Command &command);
}
