#pragma once
#include <Arduino.h>

void initGameScreen(uint8_t sdaPin = 21, uint8_t sclPin = 22);
void exitGameScreen();
bool handleGameButtons(bool sw1, bool sw2, bool sw3);
void stepGameScreen();
