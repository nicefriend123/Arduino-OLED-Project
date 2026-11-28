#pragma once
#include <Arduino.h>

// MUSIC: non-blocking piezo melody player screen.
void initMusicScreen(uint8_t sdaPin = 21, uint8_t sclPin = 22, uint8_t buzzerPin = 23);
void stepMusicScreen();
void handleMusicButtons(bool sw1, bool sw2);
void exitMusicScreen();
