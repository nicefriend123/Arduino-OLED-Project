#include "screen_manager.h"

namespace {
constexpr unsigned long IDLE_TO_SLEEP_MS = 10UL * 60UL * 1000UL;
ScreenMode mode = ScreenMode::HOME;
unsigned long lastActivityMs = 0;
}

void initScreenManager() {
    mode = ScreenMode::HOME;
    lastActivityMs = millis();
}

ScreenMode currentScreen() {
    return mode;
}

void changeScreen(ScreenMode next) {
    mode = next;
    lastActivityMs = millis();
}

bool updateScreenManager(bool anyButtonPressed) {
    const unsigned long now = millis();

    if (mode == ScreenMode::SLEEP) {
        if (anyButtonPressed) {
            mode = ScreenMode::HOME;
            lastActivityMs = now;
            return true;
        }
        return false;
    }

    if (anyButtonPressed) {
        lastActivityMs = now;
    }

    if (mode == ScreenMode::HOME &&
        now - lastActivityMs >= IDLE_TO_SLEEP_MS) {
        mode = ScreenMode::SLEEP;
        return true;
    }

    return false;
}
