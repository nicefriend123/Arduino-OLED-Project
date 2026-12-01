#pragma once

#include <Arduino.h>

class Adafruit_SSD1306;

// Draw the original 8-frame, 128x64 bichon animation and surrounding snowfall.
// elapsedMs must be the elapsed time since the LETTER playback animation started.
void puppyDrawFrame(Adafruit_SSD1306& display, uint32_t elapsedMs);
