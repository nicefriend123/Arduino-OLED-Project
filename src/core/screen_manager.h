#pragma once
#include <Arduino.h>

enum class ScreenMode : uint8_t { HOME, SLEEP, TEMP1, TEMP2, TEMP3, TEMP4 };
void initScreenManager();
// Returns true when the active screen changes. Any button wakes SLEEP immediately.
bool updateScreenManager(bool anyButtonPressed);
ScreenMode currentScreen();
void changeScreen(ScreenMode next);
