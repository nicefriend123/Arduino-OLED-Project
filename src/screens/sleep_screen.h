#pragma once
#include <Arduino.h>

void initSleepAnimation(uint8_t sdaPin = 21, uint8_t sclPin = 22);
void stepSleepAnimation();
void resetSleepAnimation();
