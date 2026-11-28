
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

// LED GPIO
constexpr uint8_t GREEN_LED_PIN = 2;
constexpr uint8_t YELLOW_LED_PIN = 19;

// Timing
constexpr unsigned long DRAW_INTERVAL_MS = 150;
constexpr unsigned long MINUTE_MS = 60000UL;
constexpr unsigned long BLINK_INTERVAL_MS = 500UL;
constexpr unsigned long WARNING_TIME_MS = 10000UL;

Adafruit_SSD1306 display(
    SCREEN_WIDTH,
    SCREEN_HEIGHT,
    &Wire,
    OLED_RESET
);

bool oledReady = false;

uint16_t focusMinutes = 25;
uint16_t breakMinutes = 5;
uint16_t completedSessions = 0;

bool settingsMode = false;
bool editingFocus = true;

enum class Phase : uint8_t {
    FOCUS,
    BREAK
};

enum class RunState : uint8_t {
    IDLE,
    RUNNING,
    PAUSED
};

Phase phase = Phase::FOCUS;
RunState runState = RunState::IDLE;

unsigned long remainingMs = 25UL * MINUTE_MS;
unsigned long endAtMs = 0;
unsigned long lastDrawMs = 0;

// =================================================
// LED CONTROL
// =================================================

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

    // 대기, 정지, 설정 중에는 LED 모두 OFF
    if (runState != RunState::RUNNING || settingsMode) {
        allLedsOff();
        return;
    }

    const unsigned long now = millis();

    unsigned long currentRemaining = remainingMs;

    // 실제 남은 시간 계산
    if (static_cast<long>(now - endAtMs) < 0) {
        currentRemaining = endAtMs - now;
    } else {
        currentRemaining = 0;
    }

    // 마지막 10초 점멸
    if (currentRemaining <= WARNING_TIME_MS) {

        const bool blinkOn =
            ((now / BLINK_INTERVAL_MS) % 2) == 0;

        if (phase == Phase::FOCUS) {
            digitalWrite(GREEN_LED_PIN, blinkOn ? HIGH : LOW);
            digitalWrite(YELLOW_LED_PIN, LOW);
        }
        else {
            digitalWrite(GREEN_LED_PIN, LOW);
            digitalWrite(YELLOW_LED_PIN, blinkOn ? HIGH : LOW);
        }

        return;
    }

    // 일반 타이머 실행 중 LED 계속 점등
    if (phase == Phase::FOCUS) {
        digitalWrite(GREEN_LED_PIN, HIGH);
        digitalWrite(YELLOW_LED_PIN, LOW);
    }
    else {
        digitalWrite(GREEN_LED_PIN, LOW);
        digitalWrite(YELLOW_LED_PIN, HIGH);
    }
}

// =================================================
// TIMER STATE
// =================================================

uint16_t& selectedDuration() {
    return editingFocus ? focusMinutes : breakMinutes;
}

void startCurrentPhase() {

    const uint16_t minutes =
        (phase == Phase::FOCUS)
            ? focusMinutes
            : breakMinutes;

    remainingMs =
        static_cast<unsigned long>(minutes) * MINUTE_MS;

    endAtMs = millis() + remainingMs;

    runState = RunState::RUNNING;

    Serial.println(
        phase == Phase::FOCUS
            ? "[TIMER] FOCUS START"
            : "[TIMER] BREAK START"
    );
}

void stopTimer() {

    runState = RunState::IDLE;
    phase = Phase::FOCUS;

    remainingMs =
        static_cast<unsigned long>(focusMinutes) * MINUTE_MS;

    endAtMs = 0;

    allLedsOff();
}

// =================================================
// TIMER UPDATE
// =================================================

void updateTimer() {

    if (runState != RunState::RUNNING) {
        return;
    }

    const unsigned long now = millis();

    // 아직 시간이 남아 있는 경우
    if (static_cast<long>(now - endAtMs) < 0) {

        remainingMs = endAtMs - now;

        return;
    }

    // =================================================
    // FOCUS 종료 -> BREAK 자동 시작
    // =================================================

    if (phase == Phase::FOCUS) {

        ++completedSessions;

        Serial.println("[TIMER] FOCUS COMPLETE");

        phase = Phase::BREAK;

        startCurrentPhase();

        return;
    }

    // =================================================
    // BREAK 종료 -> FOCUS 대기 상태
    // =================================================

    Serial.println("[TIMER] BREAK COMPLETE");
    Serial.println("[TIMER] WAITING FOR START");

    phase = Phase::FOCUS;

    runState = RunState::IDLE;

    remainingMs =
        static_cast<unsigned long>(focusMinutes) * MINUTE_MS;

    endAtMs = 0;

    allLedsOff();
}

// =================================================
// OLED DRAWING
// =================================================

void drawButton(uint8_t x, uint8_t width, const char* label) {

    display.drawRect(x, 51, width, 12, SSD1306_WHITE);

    display.setTextSize(1);

    const int textWidth = strlen(label) * 6;
    const int textX = x + (width - textWidth) / 2;

    display.setCursor(textX, 53);
    display.print(label);
}

void drawSettingsScreen() {

    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);

    display.setTextSize(1);
    display.setCursor(0, 0);
    display.print(F("POMODORO SETTINGS"));

    display.setCursor(0, 15);
    display.print(editingFocus ? F("> FOCUS") : F("  FOCUS"));

    display.setCursor(83, 15);
    display.print(focusMinutes);
    display.print(F("m"));

    display.setCursor(0, 27);
    display.print(!editingFocus ? F("> BREAK") : F("  BREAK"));

    display.setCursor(83, 27);
    display.print(breakMinutes);
    display.print(F("m"));

    display.setCursor(0, 40);
    display.print(F("SW2:-5m  SW3:+5m"));

    display.setCursor(0, 55);
    display.print(F("SW1:NEXT/DONE"));

    display.display();
}

void drawTimerScreen() {

    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);

    display.setTextSize(1);
    display.setCursor(0, 0);

    display.print(
        phase == Phase::FOCUS
            ? F("POMODORO FOCUS")
            : F("POMODORO BREAK")
    );

    unsigned long shownMs = remainingMs;

    if (runState == RunState::RUNNING) {

        const unsigned long now = millis();

        shownMs =
            (static_cast<long>(now - endAtMs) >= 0)
                ? 0
                : endAtMs - now;
    }

    const unsigned long totalSeconds =
        (shownMs + 999UL) / 1000UL;

    const unsigned int minutes =
        static_cast<unsigned int>(totalSeconds / 60UL);

    const unsigned int seconds =
        static_cast<unsigned int>(totalSeconds % 60UL);

    char timeText[12];

    snprintf(
        timeText,
        sizeof(timeText),
        "%02u:%02u",
        minutes,
        seconds
    );

    display.setTextSize(3);
    display.setCursor(17, 15);
    display.print(timeText);

    display.setTextSize(1);
    display.setCursor(0, 43);

    display.print(F("DONE: "));
    display.print(completedSessions);

    display.print(F(" F:"));
    display.print(focusMinutes);

    display.print(F(" B:"));
    display.print(breakMinutes);

    const char* stateLabel = "READY";

    if (runState == RunState::RUNNING) {
        stateLabel = "RUN";
    }
    else if (runState == RunState::PAUSED) {
        stateLabel = "PAUSE";
    }

    display.fillRect(91, 0, 37, 9, SSD1306_BLACK);
    display.setCursor(94, 0);
    display.print(stateLabel);

    // 하단 버튼 메뉴
    drawButton(0, 42, "SET");
    drawButton(43, 42, "EXIT");

    if (runState == RunState::RUNNING) {
        drawButton(86, 42, "STOP");
    }
    else {
        drawButton(86, 42, "START");
    }

    display.display();
}

} // namespace

// =================================================
// INITIALIZE
// =================================================

void initTimer() {

    // LED 초기화
    initTimerLeds();

    Wire.begin(OLED_SDA, OLED_SCL);

    oledReady = display.begin(
        SSD1306_SWITCHCAPVCC,
        SCREEN_ADDRESS
    );

    if (!oledReady) {
        Serial.println("[TIMER] OLED initialization failed");
        return;
    }

    settingsMode = false;
    editingFocus = true;

    phase = Phase::FOCUS;
    runState = RunState::IDLE;

    remainingMs =
        static_cast<unsigned long>(focusMinutes) * MINUTE_MS;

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

    // =================================================
    // SETTINGS SCREEN
    // =================================================

    if (settingsMode) {

        // SW1: FOCUS / BREAK 선택 및 설정 완료
        if (sw1) {

            if (editingFocus) {
                editingFocus = false;
            }
            else {
                settingsMode = false;
                phase = Phase::FOCUS;

                remainingMs =
                    static_cast<unsigned long>(focusMinutes) * MINUTE_MS;

                allLedsOff();

                Serial.println("[TIMER] SETTINGS COMPLETE");
            }
        }

        // SW2: 5분 감소
        if (sw2) {

            uint16_t& value = selectedDuration();

            const uint16_t minimum =
                editingFocus ? 5 : 1;

            if (value >= minimum + 5) {
                value -= 5;
            }
            else {
                value = minimum;
            }
        }

        // SW3: 5분 증가
        if (sw3) {

            uint16_t& value = selectedDuration();

            const uint16_t maximum =
                editingFocus ? 180 : 60;

            if (value + 5 <= maximum) {
                value += 5;
            }
        }

        return;
    }

    // =================================================
    // MAIN SCREEN
    // =================================================

    // SW2: EXIT
    if (sw2) {

        exitTimer();

        changeScreen(ScreenMode::HOME);
        resetHomeScreen();

        Serial.println("[SCREEN] TIMER -> HOME");

        return;
    }

    // SW1: SET
    if (sw1 && runState == RunState::IDLE) {

        settingsMode = true;
        editingFocus = true;

        allLedsOff();

        Serial.println("[TIMER] SETTINGS");

        return;
    }

    // =================================================
    // SW3: START / STOP
    // =================================================

    if (sw3) {

        // START: 새로운 집중 또는 대기 중인 집중 시작
        if (runState == RunState::IDLE) {

            // 휴식 종료 후에는 phase가 FOCUS로 설정되어 있음
            startCurrentPhase();

            Serial.println("[TIMER] START");
        }

        // STOP: 남은 시간 보존
        else if (runState == RunState::RUNNING) {

            const unsigned long now = millis();

            remainingMs =
                (static_cast<long>(now - endAtMs) >= 0)
                    ? 0
                    : endAtMs - now;

            runState = RunState::PAUSED;

            allLedsOff();

            Serial.println("[TIMER] STOP");
        }

        // START: 정지했던 시간부터 재개
        else if (runState == RunState::PAUSED) {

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

    // OLED와 LED 상태 갱신
    updateTimer();

    updateTimerLeds();

    if (!oledReady) {
        return;
    }

    const unsigned long now = millis();

    if (now - lastDrawMs < DRAW_INTERVAL_MS) {
        return;
    }

    lastDrawMs = now;

    if (settingsMode) {
        drawSettingsScreen();
    }
    else {
        drawTimerScreen();
    }
}

// =================================================
// EXIT TIMER
// =================================================

void exitTimer() {

    runState = RunState::IDLE;

    settingsMode = false;

    phase = Phase::FOCUS;

    remainingMs =
        static_cast<unsigned long>(focusMinutes) * MINUTE_MS;

    endAtMs = 0;

    // 어떤 상태에서 나가더라도 LED 소등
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
