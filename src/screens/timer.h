#pragma once
#include <Arduino.h>

// Pomodoro Timer Screen
void initTimer();
void stepTimer();
void exitTimer();
void handleTimerButtons(bool sw1, bool sw2, bool sw3);
bool isTimerSettingsMode();