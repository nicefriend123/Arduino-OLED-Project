#pragma once
#include <Arduino.h>

enum WeatherType {
  WX_SUN = 0,
  WX_CLOUD = 1,
  WX_RAIN = 2
};

void initInfoScreen(uint8_t sdaPin = 21, uint8_t sclPin = 22, uint8_t batPin = 34);
void resetInfoScreen();
void stepInfoScreen();