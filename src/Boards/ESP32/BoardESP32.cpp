#include <Arduino.h>
#include "Components/Logger/Logger.h"
#include "../../Configuration/Settings.h"
#include "../Board.h"
#include "BoardESP32.h"

// Constructor
BoardESP32::BoardESP32()
    : Board(Settings::Instance()->Rs485RxPin,
            Settings::Instance()->Rs485TxPin,
            Settings::Instance()->Rs485EnablePin)
{
  // Nothing to do
}

// Initializes the board
void BoardESP32::Init()
{
  // Nothing to do
}

// Logs board name/information
void BoardESP32::Print()
{
  Logger::Print("ESP32");
}