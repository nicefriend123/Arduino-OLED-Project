#include "puppy.h"

#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#include "animation_frames.h"

namespace {
constexpr int DISPLAY_WIDTH = 128;
constexpr int DISPLAY_HEIGHT = 64;
constexpr uint8_t SNOWFLAKE_COUNT = 22;

// The bitmap is MSB-first, one byte for every eight horizontal pixels.
// ESP32 memory-maps PROGMEM, so direct reads are valid here.
bool isBichonPixel(const unsigned char* bitmap, int16_t x, int16_t y) {
    if (x < 0 || x >= DISPLAY_WIDTH || y < 0 || y >= DISPLAY_HEIGHT) {
        return false;
    }

    const uint16_t byteIndex = static_cast<uint16_t>(y) * 16U +
                               static_cast<uint16_t>(x / 8);
    const uint8_t mask = static_cast<uint8_t>(0x80U >> (x & 0x07));
    return (bitmap[byteIndex] & mask) != 0;
}

void drawSnowfall(Adafruit_SSD1306& display,
                  const unsigned char* bitmap,
                  uint32_t elapsedMs) {
    // Each flake has a different horizontal drift and vertical phase.
    // This keeps the snowfall moving without using random() or extra RAM.
    const uint32_t tick = elapsedMs / 75UL;

    for (uint8_t i = 0; i < SNOWFLAKE_COUNT; ++i) {
        const uint32_t speed = 1UL + (i % 3U);
        const int16_t x = static_cast<int16_t>(
            (static_cast<uint32_t>(i) * 29UL + tick * speed * 2UL) % DISPLAY_WIDTH);
        const int16_t y = static_cast<int16_t>(
            (static_cast<uint32_t>(i) * 17UL + tick * speed) % DISPLAY_HEIGHT);

        // Snow is drawn only on black background pixels, never on the white dog.
        if (!isBichonPixel(bitmap, x, y)) {
            display.drawPixel(x, y, SSD1306_WHITE);
        }

        // A few flakes are two pixels wide, giving a subtle snowflake sparkle.
        if ((i % 4U) == 0U) {
            const int16_t x2 = (x + 1) % DISPLAY_WIDTH;
            if (!isBichonPixel(bitmap, x2, y)) {
                display.drawPixel(x2, y, SSD1306_WHITE);
            }
        }
    }
}
} // namespace

void puppyDrawFrame(Adafruit_SSD1306& display, uint32_t elapsedMs) {
    const uint8_t frameIndex = static_cast<uint8_t>(
        (elapsedMs / PUPPY_FRAME_DELAY_MS) % PUPPY_FRAME_COUNT);
    const unsigned char* bitmap = epd_bitmap_allArray[frameIndex];

    // Do not clear the display here: letter.cpp clears it before drawing
    // the frame, so its progress bar can be drawn after this function.
    display.drawBitmap(0, 0, bitmap, DISPLAY_WIDTH, DISPLAY_HEIGHT, SSD1306_WHITE);
    drawSnowfall(display, bitmap, elapsedMs);
}
