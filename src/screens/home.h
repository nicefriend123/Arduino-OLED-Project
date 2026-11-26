#pragma once
#include <Arduino.h>

void initHomeScreen(uint8_t sdaPin = 21, uint8_t sclPin = 22);
void resetHomeScreen();
void stepHomeScreen();
void toggleHomeAnimation();
bool isHomeAnimationEnabled();
