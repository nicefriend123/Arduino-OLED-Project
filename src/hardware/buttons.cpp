
#include "buttons.h"

namespace {

constexpr uint8_t BUTTON_COUNT = 3;
constexpr uint8_t PINS[BUTTON_COUNT] = {4, 5, 18};
constexpr unsigned long DEBOUNCE_MS = 45;

struct Debouncer {
    bool lastReading = HIGH;
    bool stableState = HIGH;
    unsigned long changedAt = 0;
};

Debouncer states[BUTTON_COUNT];

}

void initButtons() {

    for (uint8_t i = 0; i < BUTTON_COUNT; ++i) {
        pinMode(PINS[i], INPUT_PULLUP);
        states[i] = Debouncer{};
    }

    Serial.println("[BUTTON] 3-button system initialized");
    Serial.println("[BUTTON] SW1=GPIO4, SW2=GPIO5, SW3=GPIO18");
}

ButtonEvents pollButtons() {

    bool pressed[BUTTON_COUNT] = {false, false, false};

    const unsigned long now = millis();

    for (uint8_t i = 0; i < BUTTON_COUNT; ++i) {

        const bool reading = digitalRead(PINS[i]);

        if (reading != states[i].lastReading) {
            states[i].changedAt = now;
        }

        if (
            now - states[i].changedAt >= DEBOUNCE_MS &&
            reading != states[i].stableState
        ) {
            states[i].stableState = reading;
            pressed[i] = (reading == LOW);
        }

        states[i].lastReading = reading;
    }

const bool anyPressed =
    pressed[0] || pressed[1] || pressed[2];

return {
    pressed[0],
    pressed[1],
    pressed[2],
    anyPressed
};
}
