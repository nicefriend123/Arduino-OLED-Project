#include "temp1.h"
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <stdio.h>

namespace {
constexpr uint8_t OLED_SDA = 21;
constexpr uint8_t OLED_SCL = 22;
constexpr uint8_t SCREEN_WIDTH = 128;
constexpr uint8_t SCREEN_HEIGHT = 64;
constexpr uint8_t OLED_RESET = -1;
constexpr uint8_t SCREEN_ADDRESS = 0x3C;
constexpr unsigned long DRAW_INTERVAL_MS = 150;
constexpr unsigned long MINUTE_MS = 60000UL;

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);
bool oledReady = false;

uint16_t focusMinutes = 25;
uint16_t breakMinutes = 5;
uint16_t completedSessions = 0;

// Settings: SW1 enters settings, selects FOCUS/BREAK, then exits settings.
bool settingsMode = false;
bool editingFocus = true;

enum class Phase : uint8_t { FOCUS, BREAK };
enum class RunState : uint8_t { IDLE, RUNNING, PAUSED };
Phase phase = Phase::FOCUS;
RunState runState = RunState::IDLE;

unsigned long remainingMs = 25UL * MINUTE_MS;
unsigned long endAtMs = 0;
unsigned long lastDrawMs = 0;

uint16_t& selectedDuration() {
  return editingFocus ? focusMinutes : breakMinutes;
}

void startCurrentPhase() {
  const uint16_t minutes = (phase == Phase::FOCUS) ? focusMinutes : breakMinutes;
  remainingMs = static_cast<unsigned long>(minutes) * MINUTE_MS;
  endAtMs = millis() + remainingMs;
  runState = RunState::RUNNING;
}

void updateTimer() {
  if (runState != RunState::RUNNING) return;

  const unsigned long now = millis();
  if (static_cast<long>(now - endAtMs) < 0) {
    remainingMs = endAtMs - now;
    return;
  }

  // Move automatically between focus and break phases.
  if (phase == Phase::FOCUS) {
    ++completedSessions;
    phase = Phase::BREAK;
  } else {
    phase = Phase::FOCUS;
  }
  startCurrentPhase();
}

void drawButton(uint8_t x, const char* label) {
  display.drawRect(x, 51, 30, 12, SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(x + 2, 53);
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
  display.print(F("SW4:+5m  SW2:-5m"));
  display.setCursor(0, 55);
  display.print(F("SW1:NEXT/DONE  SW3:EXIT"));
  display.display();
}

void drawTimerScreen() {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.print(phase == Phase::FOCUS ? F("POMODORO FOCUS") : F("POMODORO BREAK"));

  unsigned long shownMs = remainingMs;
  if (runState == RunState::RUNNING) {
    const unsigned long now = millis();
    shownMs = (static_cast<long>(now - endAtMs) >= 0) ? 0 : endAtMs - now;
  }
  const unsigned long totalSeconds = (shownMs + 999UL) / 1000UL;
  const unsigned int minutes = static_cast<unsigned int>(totalSeconds / 60UL);
  const unsigned int seconds = static_cast<unsigned int>(totalSeconds % 60UL);

  char timeText[8];
  snprintf(timeText, sizeof(timeText), "%02u:%02u", minutes, seconds);
  display.setTextSize(3);
  display.setCursor(17, 15);
  display.print(timeText);

  display.setTextSize(1);
  display.setCursor(0, 43);
  display.print(F("DONE: "));
  display.print(completedSessions);
  display.print(F("   F:"));
  display.print(focusMinutes);
  display.print(F(" B:"));
  display.print(breakMinutes);

  const char* stateLabel = "READY";
  if (runState == RunState::RUNNING) stateLabel = "RUN";
  else if (runState == RunState::PAUSED) stateLabel = "PAUSE";
  display.fillRect(91, 0, 37, 9, SSD1306_BLACK);
  display.setCursor(94, 0);
  display.print(stateLabel);

  drawButton(0, "SET");
  drawButton(32, "PAUSE");
  drawButton(64, "EXIT");
  drawButton(96, "START");
  display.display();
}
} // namespace

void initTemp1() {
  Wire.begin(OLED_SDA, OLED_SCL);
  oledReady = display.begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDRESS);
  if (!oledReady) {
    Serial.println("[POMODORO] OLED initialization failed");
    return;
  }

  settingsMode = false;
  editingFocus = true;
  phase = Phase::FOCUS;
  runState = RunState::IDLE;
  remainingMs = static_cast<unsigned long>(focusMinutes) * MINUTE_MS;
  lastDrawMs = 0;
  display.clearDisplay();
  display.display();
  Serial.println("[POMODORO] Ready: focus 25m / break 5m");
}

void handleTemp1Buttons(bool sw1, bool sw2, bool sw4) {
  if (settingsMode) {
    if (sw1) {
      if (editingFocus) {
        editingFocus = false;
      } else {
        settingsMode = false;
        phase = Phase::FOCUS;
        remainingMs = static_cast<unsigned long>(focusMinutes) * MINUTE_MS;
      }
    }

    if (sw4) {
      uint16_t& value = selectedDuration();
      const uint16_t maximum = editingFocus ? 180 : 60;
      if (value + 5 <= maximum) value += 5;
    }

    if (sw2) {
      uint16_t& value = selectedDuration();
      const uint16_t minimum = editingFocus ? 5 : 1;
      if (value >= minimum + 5) value -= 5;
      else value = minimum;
    }
    return;
  }

  if (sw1 && runState != RunState::RUNNING && runState != RunState::PAUSED) {
    settingsMode = true;
    editingFocus = true;
  }

  if (sw2 && runState == RunState::RUNNING) {
    const unsigned long now = millis();
    remainingMs = (static_cast<long>(now - endAtMs) >= 0) ? 0 : endAtMs - now;
    runState = RunState::PAUSED;
  }

  if (sw4) {
    if (runState == RunState::IDLE) {
      startCurrentPhase();
    } else if (runState == RunState::PAUSED) {
      endAtMs = millis() + remainingMs;
      runState = RunState::RUNNING;
    }
  }
}

void stepTemp1() {
  if (!oledReady) return;
  updateTimer();

  const unsigned long now = millis();
  if (now - lastDrawMs < DRAW_INTERVAL_MS) return;
  lastDrawMs = now;

  if (settingsMode) drawSettingsScreen();
  else drawTimerScreen();
}

void exitTemp1() {
  if (!oledReady) return;
  runState = RunState::IDLE;
  settingsMode = false;
  display.clearDisplay();
  display.display();
}
