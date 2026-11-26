#pragma once
#include <Arduino.h>

void initSnotAnimation(uint8_t sdaPin = 21, uint8_t sclPin = 22);
void stepSnotAnimation();

// HOME 화면
void resetHomeScreen();
void stepHomeScreen();
void toggleHomeAnimation();
bool isHomeAnimationEnabled();
