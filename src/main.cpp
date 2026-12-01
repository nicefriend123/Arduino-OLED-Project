#include <Arduino.h>

#include "hardware/buttons.h"
#include "core/screen_manager.h"

#include "screens/home.h"
#include "screens/sleep_screen.h"
#include "screens/timer.h"
#include "screens/letter.h"
#include "screens/game.h"

constexpr uint8_t OLED_SDA = 21;
constexpr uint8_t OLED_SCL = 22;
constexpr uint8_t BUZZER_PIN = 23;

void setup() {
    Serial.begin(115200);
    delay(150);

    initButtons();

    initHomeScreen(OLED_SDA, OLED_SCL);
    initSleepAnimation(OLED_SDA, OLED_SCL);

    resetHomeScreen();
    resetSleepAnimation();

    initScreenManager();

    Serial.println("[KEYCHAIN] HOME ready | 10-minute idle SLEEP enabled");
    Serial.println("[BUTTON] SW1=GPIO4 | SW2=GPIO5 | SW3=GPIO18");
    Serial.println("[BUZZER] GPIO23");
    Serial.println("[MENU] HOME: TIMER / LETTER / GAME");
}

void loop() {
    const ScreenMode previousScreen = currentScreen();
    const ButtonEvents buttons = pollButtons();
    const bool screenChanged = updateScreenManager(buttons.any);

    const bool wokeFromSleep =
        screenChanged &&
        previousScreen == ScreenMode::SLEEP &&
        currentScreen() == ScreenMode::HOME;

    // SCREEN CHANGE
    if (screenChanged && currentScreen() == ScreenMode::HOME) {
        resetHomeScreen();
        Serial.println("[SCREEN] -> HOME");
    }
    else if (screenChanged && currentScreen() == ScreenMode::SLEEP) {
        resetSleepAnimation();
        Serial.println("[SCREEN] HOME -> SLEEP");
    }

    // SLEEP
    if (currentScreen() == ScreenMode::SLEEP) {
        stepSleepAnimation();
        return;
    }

    // HOME
    if (currentScreen() == ScreenMode::HOME) {
        if (wokeFromSleep) {
            stepHomeScreen();
            return;
        }

        // SW1: TIMER
        if (buttons.sw1) {
            changeScreen(ScreenMode::TIMER);
            initTimer();
            Serial.println("[SCREEN] HOME -> TIMER");
            stepTimer();
            return;
        }

        // SW2: LETTER
        if (buttons.sw2) {
            changeScreen(ScreenMode::LETTER);
            initLetterScreen(OLED_SDA, OLED_SCL, BUZZER_PIN);
            Serial.println("[SCREEN] HOME -> LETTER");
            return;
        }

        // SW3: GAME
        if (buttons.sw3) {
            changeScreen(ScreenMode::GAME);
            initGameScreen(OLED_SDA, OLED_SCL);
            Serial.println("[SCREEN] HOME -> GAME");
            stepGameScreen();
            return;
        }

        stepHomeScreen();
        return;
    }

    // TIMER
    if (currentScreen() == ScreenMode::TIMER) {
        // SW2: EXIT when the timer is not in settings mode.
        if (buttons.sw2 && !isTimerSettingsMode()) {
            exitTimer();
            changeScreen(ScreenMode::HOME);
            resetHomeScreen();
            Serial.println("[SCREEN] TIMER -> HOME");
            stepHomeScreen();
            return;
        }

        // SW1: SET; SW2/SW3: adjust settings or operate the timer.
        handleTimerButtons(buttons.sw1, buttons.sw2, buttons.sw3);
        stepTimer();
        return;
    }

    // LETTER
    if (currentScreen() == ScreenMode::LETTER) {
        // SW1: BACK TO HOME
        if (buttons.sw1) {
            exitLetterScreen();
            changeScreen(ScreenMode::HOME);
            resetHomeScreen();
            Serial.println("[SCREEN] LETTER -> HOME");
            stepHomeScreen();
            return;
        }

        // SW2: confirm "없어요" and start the melody.
        handleLetterButtons(false, buttons.sw2);
        stepLetterScreen();
        return;
    }

    // GAME
    if (currentScreen() == ScreenMode::GAME) {
        // The GAME menu's BACK item returns true when selected with SW2.
        const bool requestExit = handleGameButtons(
            buttons.sw1,
            buttons.sw2,
            buttons.sw3
        );

        if (requestExit) {
            exitGameScreen();
            changeScreen(ScreenMode::HOME);
            resetHomeScreen();
            Serial.println("[SCREEN] GAME -> HOME");
            stepHomeScreen();
            return;
        }

        stepGameScreen();
        return;
    }
}
