#include <Arduino.h>
#include "Board.h"
#include "BoardFactory.h"
#include "../Configuration/Settings.h"

// All supported boards
#include "ESP32/BoardESP32.h"
#if !defined(BOARD_ESP32C3) && !defined(BOARD_WT32_ETH01)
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
#if !defined(BOARD_ESP32C3) && !defined(BOARD_WT32_ETH01)
  static BoardLilygo lilygoBoard;

  if (Settings::Instance()->BoardType == "lilygo")
  {
    return &lilygoBoard;
  }
#endif
  return &genericBoard;
}