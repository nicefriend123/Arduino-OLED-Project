#pragma once
#include <Arduino.h>

// LETTER screen: retains the existing non-blocking melody player.
void initLetterScreen(uint8_t sdaPin = 21, uint8_t sclPin = 22, uint8_t buzzerPin = 23);
void stepLetterScreen();
void handleLetterButtons(bool sw1, bool sw2);
void exitLetterScreen();
