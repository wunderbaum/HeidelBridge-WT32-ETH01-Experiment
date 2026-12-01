#include <Arduino.h>
#include <ArduinoJson.h>
#include <cstring>
#include "LEDCommandParser.h"

namespace
{
    bool ParseColorChannel(JsonVariantConst value, uint8_t &channel)
    {
        if (!value.is<int>())
        {
            return false;
        }

        const int numericValue = value.as<int>();
        if (numericValue < 0 || numericValue > 255)
        {
            return false;
        }

        channel = static_cast<uint8_t>(numericValue);
        return true;
    }

    bool ParseOnState(JsonVariantConst value, bool &on)
    {
        if (value.is<bool>())
        {
            on = value.as<bool>();
            return true;
        }
        if (!value.is<const char *>())
        {
            return false;
        }

        const char *state = value.as<const char *>();
        if (strcmp(state, "ON") == 0)
        {
            on = true;
            return true;
        }
        if (strcmp(state, "OFF") == 0)
        {
            on = false;
            return true;
        }
        return false;
    }
}

bool LEDCommandParser::Parse(const uint8_t *payload, size_t length, LEDController::Command &command)
{
    if (payload == nullptr || length == 0 || length > 128)
    {
        return false;
    }

    JsonDocument document;
    if (deserializeJson(document, payload, length) || !document.is<JsonObjectConst>())
    {
        return false;
    }

    const JsonObjectConst object = document.as<JsonObjectConst>();
    for (JsonPairConst property : object)
    {
        const char *key = property.key().c_str();
        if (strcmp(key, "mode") != 0 && strcmp(key, "state") != 0 &&
            strcmp(key, "brightness") != 0 && strcmp(key, "color") != 0)
        {
            return false;
        }
    }

    LEDController::Command parsed{};
    const JsonVariantConst mode = object["mode"];
    if (!mode.isNull())
    {
        if (!mode.is<const char *>())
        {
            return false;
        }
        const char *modeValue = mode.as<const char *>();
        if (strcmp(modeValue, "auto") == 0)
        {
            parsed.setMode = true;
            parsed.mode = LEDController::Mode::Automatic;
        }
        else if (strcmp(modeValue, "manual") == 0)
        {
            parsed.setMode = true;
            parsed.mode = LEDController::Mode::Manual;
        }
        else
        {
            return false;
        }
    }

    if (!object["state"].isNull())
    {
        if (!ParseOnState(object["state"], parsed.on))
        {
            return false;
        }
        parsed.setOn = true;
    }

    if (!object["brightness"].isNull())
    {
        if (!object["brightness"].is<int>())
        {
            return false;
        }
        const int brightness = object["brightness"].as<int>();
        if (brightness < 0 || brightness > 255)
        {
            return false;
        }
        parsed.brightness = static_cast<uint8_t>(brightness);
        parsed.setBrightness = true;
    }

    if (!object["color"].isNull())
    {
        const JsonVariantConst color = object["color"];
        if (!color.is<JsonObjectConst>() ||
            !ParseColorChannel(color["r"], parsed.red) ||
            !ParseColorChannel(color["g"], parsed.green) ||
            !ParseColorChannel(color["b"], parsed.blue))
        {
            return false;
        }
        parsed.setColor = true;
    }

    const bool hasManualFields = parsed.setOn || parsed.setBrightness || parsed.setColor;
    if (parsed.setMode && parsed.mode == LEDController::Mode::Automatic && hasManualFields)
    {
        return false;
    }
    if (!parsed.setMode && !hasManualFields)
    {
        return false;
    }
    if (hasManualFields && !parsed.setMode)
    {
        parsed.setMode = true;
        parsed.mode = LEDController::Mode::Manual;
    }

    command = parsed;
    return true;
}
