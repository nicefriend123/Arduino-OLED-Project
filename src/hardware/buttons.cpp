#include "buttons.h"

namespace {
constexpr uint8_t PINS[4] = {4, 5, 18, 19};
constexpr unsigned long DEBOUNCE_MS = 45;
struct Debouncer { bool lastReading = HIGH; bool stableState = HIGH; unsigned long changedAt = 0; };
Debouncer states[4];
}

void initButtons() {
  for (uint8_t i = 0; i < 4; ++i) { pinMode(PINS[i], INPUT_PULLUP); states[i] = Debouncer{}; }
}

ButtonEvents pollButtons() {
  bool pressed[4] = {false, false, false, false};
  const unsigned long now = millis();
  for (uint8_t i = 0; i < 4; ++i) {
    const bool reading = digitalRead(PINS[i]);
    if (reading != states[i].lastReading) states[i].changedAt = now;
    if (now - states[i].changedAt >= DEBOUNCE_MS && reading != states[i].stableState) {
      states[i].stableState = reading;
      pressed[i] = (reading == LOW);
    }
    states[i].lastReading = reading;
  }
  return {pressed[0], pressed[1], pressed[2], pressed[3], pressed[0] || pressed[1] || pressed[2] || pressed[3]};
}
