#include <Arduino.h>
#include "Board.h"
#include "BoardFactory.h"
#include "../Configuration/Settings.h"

// All supported boards
#include "ESP32/BoardESP32.h"
#ifndef BOARD_ESP32C3
#include "Lilygo/BoardLilygo.h"
#endif

// Factory instance
BoardFactory *BoardFactory::Instance()
{
  static BoardFactory factoryInstance;
  return &factoryInstance;
}

// Gets the currently used board
Board *BoardFactory::GetBoard()
{
  static BoardESP32 genericBoard;
#ifndef BOARD_ESP32C3
  static BoardLilygo lilygoBoard;

  if (Settings::Instance()->BoardType == "lilygo")
  {
    return &lilygoBoard;
  }
#endif
  return &genericBoard;
}