#pragma once

#include <Arduino.h>
#include <Adafruit_SSD1306.h>

// SNOT 애니메이션 프레임 데이터와 출력 기능
namespace SnotAnimation {

int frameCount();
uint16_t frameDelay(int frameIndex);
void drawFrame(Adafruit_SSD1306 &display, int frameIndex, int x, int y, int targetW, int targetH);

} // namespace SnotAnimation
