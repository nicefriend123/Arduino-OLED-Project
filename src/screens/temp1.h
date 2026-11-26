#pragma once
#include <Arduino.h>

// TEMP1: Pomodoro timer screen.
void initTemp1();
void stepTemp1();
void exitTemp1();
void handleTemp1Buttons(bool sw1, bool sw2, bool sw4);
