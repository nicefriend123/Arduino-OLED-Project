#include "timer.h"

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <stdio.h>
#include <string.h>

#include "../core/screen_manager.h"
#include "home.h"

namespace {

constexpr uint8_t OLED_SDA = 21;
constexpr uint8_t OLED_SCL = 22;
constexpr uint8_t SCREEN_WIDTH = 128;
constexpr uint8_t SCREEN_HEIGHT = 64;
constexpr uint8_t OLED_RESET = -1;
constexpr uint8_t SCREEN_ADDRESS = 0x3C;

constexpr uint8_t GREEN_LED_PIN = 2;
constexpr uint8_t YELLOW_LED_PIN = 19;

constexpr unsigned long DRAW_INTERVAL_MS = 150;
constexpr unsigned long MINUTE_MS = 60000UL;
constexpr unsigned long BLINK_INTERVAL_MS = 500UL;
constexpr unsigned long WARNING_TIME_MS = 10000UL;

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);
bool oledReady = false;

uint16_t focusMinutes = 25;
uint16_t breakMinutes = 5;
uint16_t completedSessions = 0;

bool settingsMode = false;
bool editingFocus = true;

enum class Phase : uint8_t { FOCUS, BREAK };
enum class RunState : uint8_t { IDLE, RUNNING, PAUSED };

Phase phase = Phase::FOCUS;
RunState runState = RunState::IDLE;

unsigned long remainingMs = 25UL * MINUTE_MS;
unsigned long endAtMs = 0;
unsigned long lastDrawMs = 0;

// -------------------------------------------------
// 10x12 Korean pixel font for the timer UI.
// Hand-tuned bitmaps: corrected ㅏ stem in 반, cleaned 복, and refined 집 받침 ㅂ.
// Most glyphs use a 10x12 cell; the difficult syllable 집 uses a dedicated 11x12 cell.
// -------------------------------------------------
static const uint16_t timerGlyphCodes[] = {
    0xAC00, 0xAE30, 0xB098, 0xBC18, 0xBCF5, 0xBD84, 0xC124, 0xC2DC, 0xC2DD, 0xC77C, 0xC791, 0xC815, 0xC911, 0xC9C0, 0xC9D1, 0xD558, 0xD68C, 0xD734
};

static const uint16_t timerGlyphBitmaps[][12] = {
    {0x000, 0x008, 0x3C8, 0x048, 0x048, 0x04C, 0x0C8, 0x308, 0x208, 0x008, 0x008, 0x000},
    {0x002, 0x3E2, 0x022, 0x022, 0x022, 0x062, 0x0C2, 0x182, 0x302, 0x002, 0x002, 0x002},
    {0x008, 0x208, 0x208, 0x20C, 0x20E, 0x20C, 0x228, 0x3E8, 0x008, 0x008, 0x008, 0x000},
    {0x000, 0x1E0, 0x124, 0x124, 0x1E7, 0x124, 0x124, 0x1E4, 0x000, 0x080, 0x0FC, 0x000},
    {0x000, 0x1F0, 0x117, 0x112, 0x1F2, 0x112, 0x112, 0x1F0, 0x000, 0x0FE, 0x002, 0x002},
    {0x000, 0x104, 0x1FC, 0x1FC, 0x1FC, 0x000, 0x3FE, 0x030, 0x120, 0x180, 0x1FC, 0x000},
    {0x004, 0x084, 0x0C4, 0x0DC, 0x3E4, 0x224, 0x0FC, 0x0FC, 0x004, 0x0FC, 0x080, 0x0FE},
    {0x002, 0x042, 0x042, 0x042, 0x042, 0x0E2, 0x1A2, 0x332, 0x21A, 0x002, 0x002, 0x002},
    {0x004, 0x0C4, 0x0C4, 0x0C4, 0x1E4, 0x334, 0x204, 0x1FC, 0x0FC, 0x004, 0x004, 0x004},
    {0x1E4, 0x324, 0x234, 0x3E4, 0x1C4, 0x0FC, 0x0FC, 0x004, 0x0FC, 0x080, 0x0FE, 0x000},
    {0x000, 0x008, 0x3EC, 0x08E, 0x1CC, 0x328, 0x008, 0x0F8, 0x008, 0x008, 0x008, 0x000},
    {0x002, 0x3F2, 0x0C2, 0x0CE, 0x1E2, 0x332, 0x202, 0x07C, 0x0C6, 0x082, 0x0C6, 0x07C},
    {0x0FC, 0x030, 0x048, 0x084, 0x000, 0x0FC, 0x020, 0x020, 0x078, 0x084, 0x084, 0x078},
    {0x002, 0x3F2, 0x0C2, 0x0C2, 0x0C2, 0x0C2, 0x1E2, 0x332, 0x21A, 0x002, 0x002, 0x002},
    {0x1FA, 0x092, 0x062, 0x022, 0x002, 0x002, 0x000, 0x0FC, 0x084, 0x0FC, 0x084, 0x0FC},
    {0x000, 0x0C8, 0x3E8, 0x1E8, 0x1E8, 0x328, 0x32F, 0x168, 0x0C8, 0x008, 0x008, 0x000},
    {0x002, 0x102, 0x1E2, 0x112, 0x112, 0x112, 0x0E2, 0x042, 0x3FA, 0x002, 0x002, 0x002},
    {0x020, 0x070, 0x1FC, 0x070, 0x088, 0x18C, 0x070, 0x3FE, 0x088, 0x088, 0x088, 0x000}
};

// '집'과 '중'은 모두 10x12 픽셀, 동일한 10픽셀 글자 폭을 사용합니다.
// 따라서 '집중' 두 글자의 전체 폭이 정확히 20픽셀로 통일됩니다.
static const uint16_t timerJipBitmap[12] = {
    0x000,
    0x1FA,
    0x062,
    0x092,
    0x10A,
    0x206,
    0x002,
    0x0FC,
    0x084,
    0x0FC,
    0x084,
    0x0FC
};

static const uint16_t timerJungBitmap[12] = {
    0x0FC,
    0x030,
    0x048,
    0x084,
    0x102,
    0x000,
    0x0FC,
    0x030,
    0x030,
    0x078,
    0x084,
    0x078
};

int timerGlyphWidth(uint16_t) {
    return 10;
}

void drawTimerBitmap10(const uint16_t bitmap[12], int x, int y, uint16_t color) {
    for (int rowIndex = 0; rowIndex < 12; ++rowIndex) {
        const uint16_t row = bitmap[rowIndex];
        for (int column = 0; column < 10; ++column) {
            if (row & (static_cast<uint16_t>(1U) << (9 - column))) {
                display.drawPixel(x + column, y + rowIndex, color);
            }
        }
    }
}

void drawTimerGlyph(uint16_t code, int x, int y, uint16_t color) {
    if (code == 0xC9D1) { // 집
        drawTimerBitmap10(timerJipBitmap, x, y, color);
        return;
    }
    if (code == 0xC911) { // 중
        drawTimerBitmap10(timerJungBitmap, x, y, color);
        return;
    }

    for (size_t i = 0; i < sizeof(timerGlyphCodes) / sizeof(timerGlyphCodes[0]); ++i) {
        if (timerGlyphCodes[i] != code) continue;

        for (int rowIndex = 0; rowIndex < 12; ++rowIndex) {
            const uint16_t row = timerGlyphBitmaps[i][rowIndex];
            for (int column = 0; column < 10; ++column) {
                if (row & (static_cast<uint16_t>(1U) << (9 - column))) {
                    display.drawPixel(x + column, y + rowIndex, color);
                }
            }
        }
        return;
    }
}

int timerTextWidth(const char* text) {
    int width = 0;
    const unsigned char* p = reinterpret_cast<const unsigned char*>(text);
    while (*p) {
        if ((p[0] & 0xF0) == 0xE0 && p[1] && p[2]) {
            const uint16_t code = static_cast<uint16_t>(
                ((p[0] & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F));
            width += timerGlyphWidth(code);
            p += 3;
        } else {
            width += (*p == ' ') ? 3 : 6;
            ++p;
        }
    }
    return width;
}

void drawTimerText(const char* text, int x, int y, uint16_t color) {
    const unsigned char* p = reinterpret_cast<const unsigned char*>(text);
    display.setTextSize(1);
    display.setTextColor(color);

    while (*p) {
        if ((p[0] & 0xF0) == 0xE0 && p[1] && p[2]) {
            const uint16_t code = static_cast<uint16_t>(
                ((p[0] & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F));
            drawTimerGlyph(code, x, y, color);
            x += timerGlyphWidth(code);
            p += 3;
        } else {
            if (*p == ' ') {
                x += 3;
            } else {
                display.setCursor(x, y + 2);
                display.write(*p);
                x += 6;
            }
            ++p;
        }
    }
}

// -------------------------------------------------
// LED CONTROL
// -------------------------------------------------

void allLedsOff() {
    digitalWrite(GREEN_LED_PIN, LOW);
    digitalWrite(YELLOW_LED_PIN, LOW);
}

void initTimerLeds() {
    pinMode(GREEN_LED_PIN, OUTPUT);
    pinMode(YELLOW_LED_PIN, OUTPUT);
    allLedsOff();
    Serial.println("[LED] GREEN=GPIO2 | YELLOW=GPIO19");
}

void updateTimerLeds() {
    if (runState != RunState::RUNNING || settingsMode) {
        allLedsOff();
        return;
    }

    const unsigned long now = millis();
    unsigned long currentRemaining = remainingMs;

    if (static_cast<long>(now - endAtMs) < 0) {
        currentRemaining = endAtMs - now;
    } else {
        currentRemaining = 0;
    }

    if (currentRemaining <= WARNING_TIME_MS) {
        const bool blinkOn = ((now / BLINK_INTERVAL_MS) % 2) == 0;

        if (phase == Phase::FOCUS) {
            digitalWrite(GREEN_LED_PIN, blinkOn ? HIGH : LOW);
            digitalWrite(YELLOW_LED_PIN, LOW);
        } else {
            digitalWrite(GREEN_LED_PIN, LOW);
            digitalWrite(YELLOW_LED_PIN, blinkOn ? HIGH : LOW);
        }
        return;
    }

    if (phase == Phase::FOCUS) {
        digitalWrite(GREEN_LED_PIN, HIGH);
        digitalWrite(YELLOW_LED_PIN, LOW);
    } else {
        digitalWrite(GREEN_LED_PIN, LOW);
        digitalWrite(YELLOW_LED_PIN, HIGH);
    }
}

// -------------------------------------------------
// TIMER STATE
// -------------------------------------------------

uint16_t& selectedDuration() {
    return editingFocus ? focusMinutes : breakMinutes;
}

void startCurrentPhase() {
    const uint16_t minutes = (phase == Phase::FOCUS) ? focusMinutes : breakMinutes;
    remainingMs = static_cast<unsigned long>(minutes) * MINUTE_MS;
    endAtMs = millis() + remainingMs;
    runState = RunState::RUNNING;

    Serial.println(phase == Phase::FOCUS ? "[TIMER] FOCUS START" : "[TIMER] BREAK START");
}

void stopTimer() {
    runState = RunState::IDLE;
    phase = Phase::FOCUS;
    remainingMs = static_cast<unsigned long>(focusMinutes) * MINUTE_MS;
    endAtMs = 0;
    allLedsOff();
}

// -------------------------------------------------
// TIMER UPDATE
// -------------------------------------------------

void updateTimer() {
    if (runState != RunState::RUNNING) return;

    const unsigned long now = millis();
    if (static_cast<long>(now - endAtMs) < 0) {
        remainingMs = endAtMs - now;
        return;
    }

    if (phase == Phase::FOCUS) {
        ++completedSessions;
        Serial.println("[TIMER] FOCUS COMPLETE");
        phase = Phase::BREAK;
        startCurrentPhase();
        return;
    }

    Serial.println("[TIMER] BREAK COMPLETE");
    Serial.println("[TIMER] WAITING FOR START");

    phase = Phase::FOCUS;
    runState = RunState::IDLE;
    remainingMs = static_cast<unsigned long>(focusMinutes) * MINUTE_MS;
    endAtMs = 0;
    allLedsOff();
}

// -------------------------------------------------
// OLED DRAWING
// -------------------------------------------------

void drawButton(uint8_t x, uint8_t width, const char* label) {
    constexpr uint8_t BUTTON_Y = 45;
    constexpr uint8_t BUTTON_H = 19;

    display.drawRect(x, BUTTON_Y, width, BUTTON_H, SSD1306_WHITE);

    const int textWidth = timerTextWidth(label);
    int textX = x + ((width - textWidth) / 2);
    if (textX < x + 1) textX = x + 1;

    drawTimerText(label, textX, BUTTON_Y + 4, SSD1306_WHITE);
}

void drawDurationCard(uint8_t x, const char* title, uint16_t minutes, bool selected) {
    constexpr uint8_t CARD_Y = 14;
    constexpr uint8_t CARD_WIDTH = 62;
    constexpr uint8_t CARD_HEIGHT = 33;

    display.drawRect(x, CARD_Y, CARD_WIDTH, CARD_HEIGHT, SSD1306_WHITE);
    if (selected) {
        display.drawRect(x + 1, CARD_Y + 1, CARD_WIDTH - 2, CARD_HEIGHT - 2, SSD1306_WHITE);
    }

    const int titleWidth = timerTextWidth(title);
    const int titleX = x + (CARD_WIDTH - titleWidth) / 2;
    drawTimerText(title, titleX, CARD_Y + 3, SSD1306_WHITE);

    char valueText[5];
    snprintf(valueText, sizeof(valueText), "%u", minutes);
    // 숫자는 기본 크기(1배)로 표시해 설정 카드 안에서 한글 제목과
    // '분' 글자가 답답하게 붙지 않도록 여유를 둡니다.
    const int digitWidth = static_cast<int>(strlen(valueText)) * 6;
    const int totalWidth = digitWidth + 10; // 기본 크기 숫자 + 10픽셀 한글 '분'
    const int valueX = x + (CARD_WIDTH - totalWidth) / 2;

    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(valueX, CARD_Y + 18);
    display.print(valueText);
    drawTimerText("분", valueX + digitWidth, CARD_Y + 17, SSD1306_WHITE);
    display.setTextSize(1);
}

void drawSettingsScreen() {
    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);

    drawTimerText("설정", 2, 1, SSD1306_WHITE);

    // 집중과 휴식 설정을 한 줄에 좌우로 배치합니다.
    drawDurationCard(1, "집중", focusMinutes, editingFocus);
    drawDurationCard(65, "휴식", breakMinutes, !editingFocus);

    display.setTextSize(1);
    display.setCursor(0, 49);
    display.print(F("SW2:-5m  SW3:+5m"));
    display.setCursor(0, 57);
    display.print(F("SW1:NEXT/DONE"));

    display.display();
}

void drawTimerScreen() {
    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);

    unsigned long shownMs = remainingMs;
    if (runState == RunState::RUNNING) {
        const unsigned long now = millis();
        shownMs = (static_cast<long>(now - endAtMs) >= 0) ? 0 : endAtMs - now;
    }

    const unsigned long totalSeconds = (shownMs + 999UL) / 1000UL;
    const unsigned int minutes = static_cast<unsigned int>(totalSeconds / 60UL);
    const unsigned int seconds = static_cast<unsigned int>(totalSeconds % 60UL);

    char timeText[12];
    snprintf(timeText, sizeof(timeText), "%02u:%02u", minutes, seconds);

    // 시간 표시를 상단으로 올리고, 제목 및 READY/RUN/PAUSE 표시는 제거.
    display.setTextSize(3);
    display.setCursor(17, 1);
    display.print(timeText);

    // 반복 / 집중 / 휴식 정보를 R / F / B로 한 줄에 표시.
    char repeatText[20];
    char focusText[20];
    char breakText[20];

    // 각 칸에 R(반복), F(집중), B(휴식)와 값을 한 줄로 표시합니다.
    // 숫자가 세 자리 이상일 때는 단위를 생략해 옆 칸과 겹치지 않게 합니다.
    if (completedSessions > 99) {
        snprintf(repeatText, sizeof(repeatText), "R99+");
    } else {
        snprintf(repeatText, sizeof(repeatText), "R%u회", completedSessions);
    }

    if (focusMinutes > 99) {
        snprintf(focusText, sizeof(focusText), "F%u", focusMinutes);
    } else {
        snprintf(focusText, sizeof(focusText), "F%u분", focusMinutes);
    }

    if (breakMinutes > 99) {
        snprintf(breakText, sizeof(breakText), "B%u", breakMinutes);
    } else {
        snprintf(breakText, sizeof(breakText), "B%u분", breakMinutes);
    }

    // 세 영역의 중앙에 배치합니다.
    const int repeatX = (42 - timerTextWidth(repeatText)) / 2;
    const int focusX = 43 + (42 - timerTextWidth(focusText)) / 2;
    const int breakX = 86 + (42 - timerTextWidth(breakText)) / 2;
    drawTimerText(repeatText, repeatX < 0 ? 0 : repeatX, 29, SSD1306_WHITE);
    drawTimerText(focusText, focusX < 43 ? 43 : focusX, 29, SSD1306_WHITE);
    drawTimerText(breakText, breakX < 86 ? 86 : breakX, 29, SSD1306_WHITE);

    // 하단 메뉴 글자는 기존 픽셀 글꼴과 동일한 크기로 표시합니다.
    drawButton(0, 42, "설정");
    drawButton(43, 42, "나가기");
    drawButton(86, 42, runState == RunState::RUNNING ? "일시정지" : "시작하기");

    display.display();
}

} // namespace

// =================================================
// INITIALIZE
// =================================================

void initTimer() {
    initTimerLeds();

    Wire.begin(OLED_SDA, OLED_SCL);
    oledReady = display.begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDRESS);

    if (!oledReady) {
        Serial.println("[TIMER] OLED initialization failed");
        return;
    }

    settingsMode = false;
    editingFocus = true;
    phase = Phase::FOCUS;
    runState = RunState::IDLE;
    remainingMs = static_cast<unsigned long>(focusMinutes) * MINUTE_MS;
    endAtMs = 0;
    lastDrawMs = 0;

    allLedsOff();
    display.clearDisplay();
    display.display();

    Serial.println("[TIMER] Ready");
}

// =================================================
// BUTTON HANDLING
// =================================================

void handleTimerButtons(bool sw1, bool sw2, bool sw3) {
    if (settingsMode) {
        if (sw1) {
            if (editingFocus) {
                editingFocus = false;
            } else {
                settingsMode = false;
                phase = Phase::FOCUS;
                remainingMs = static_cast<unsigned long>(focusMinutes) * MINUTE_MS;
                allLedsOff();
                Serial.println("[TIMER] SETTINGS COMPLETE");
            }
        }

        if (sw2) {
            uint16_t& value = selectedDuration();
            const uint16_t minimum = editingFocus ? 5 : 1;
            if (value >= minimum + 5) value -= 5;
            else value = minimum;
        }

        if (sw3) {
            uint16_t& value = selectedDuration();
            const uint16_t maximum = editingFocus ? 180 : 60;
            if (value + 5 <= maximum) value += 5;
        }
        return;
    }

    if (sw2) {
        exitTimer();
        changeScreen(ScreenMode::HOME);
        resetHomeScreen();
        Serial.println("[SCREEN] TIMER -> HOME");
        return;
    }

    if (sw1 && runState == RunState::IDLE) {
        settingsMode = true;
        editingFocus = true;
        allLedsOff();
        Serial.println("[TIMER] SETTINGS");
        return;
    }

    if (sw3) {
        if (runState == RunState::IDLE) {
            startCurrentPhase();
            Serial.println("[TIMER] START");
        } else if (runState == RunState::RUNNING) {
            const unsigned long now = millis();
            remainingMs = (static_cast<long>(now - endAtMs) >= 0) ? 0 : endAtMs - now;
            runState = RunState::PAUSED;
            allLedsOff();
            Serial.println("[TIMER] STOP");
        } else if (runState == RunState::PAUSED) {
            endAtMs = millis() + remainingMs;
            runState = RunState::RUNNING;
            Serial.println("[TIMER] RESUME");
        }
    }
}

// =================================================
// TIMER LOOP
// =================================================

void stepTimer() {
    updateTimer();
    updateTimerLeds();

    if (!oledReady) return;

    const unsigned long now = millis();
    if (now - lastDrawMs < DRAW_INTERVAL_MS) return;
    lastDrawMs = now;

    if (settingsMode) drawSettingsScreen();
    else drawTimerScreen();
}

// =================================================
// EXIT TIMER
// =================================================

void exitTimer() {
    runState = RunState::IDLE;
    settingsMode = false;
    phase = Phase::FOCUS;
    remainingMs = static_cast<unsigned long>(focusMinutes) * MINUTE_MS;
    endAtMs = 0;
    allLedsOff();

    if (oledReady) {
        display.clearDisplay();
        display.display();
    }

    Serial.println("[TIMER] EXIT");
}

// =================================================
// SETTINGS STATUS
// =================================================

bool isTimerSettingsMode() {
    return settingsMode;
}
