
#include <Arduino.h>

#include "hardware/buttons.h"
#include "core/screen_manager.h"

#include "screens/home.h"
#include "screens/sleep_screen.h"
#include "screens/timer.h"
#include "screens/music.h"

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
    Serial.println("[MENU] HOME: TIMER / CHEER / MUSIC");
}

void loop() {

    const ScreenMode previousScreen = currentScreen();

    const ButtonEvents buttons = pollButtons();

    const bool screenChanged = updateScreenManager(buttons.any);

    const bool wokeFromSleep =
        screenChanged &&
        previousScreen == ScreenMode::SLEEP &&
        currentScreen() == ScreenMode::HOME;

    // =================================================
    // SCREEN CHANGE
    // =================================================

    if (screenChanged && currentScreen() == ScreenMode::HOME) {
        resetHomeScreen();
        Serial.println("[SCREEN] -> HOME");
    }
    else if (screenChanged && currentScreen() == ScreenMode::SLEEP) {
        resetSleepAnimation();
        Serial.println("[SCREEN] HOME -> SLEEP");
    }

    // =================================================
    // SLEEP
    // =================================================

    if (currentScreen() == ScreenMode::SLEEP) {
        stepSleepAnimation();
        return;
    }

    // =================================================
    // HOME
    // =================================================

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

        // SW3: MUSIC
        if (buttons.sw2) {
            changeScreen(ScreenMode::MUSIC);

            initMusicScreen(OLED_SDA, OLED_SCL, BUZZER_PIN);

            Serial.println("[SCREEN] HOME -> MUSIC");
            return;
        }
        
        // SW2: CHEER
        if (buttons.sw3) {
            Serial.println("[MENU] CHEER placeholder");
        }



        stepHomeScreen();
        return;
    }

    // =================================================
    // TIMER
    // =================================================

    if (currentScreen() == ScreenMode::TIMER) {

        // SW2: EXIT
        if (buttons.sw2 && !isTimerSettingsMode()) {
            exitTimer();

            changeScreen(ScreenMode::HOME);
            resetHomeScreen();

            Serial.println("[SCREEN] TIMER -> HOME");

            stepHomeScreen();
            return;
        }

        // SW1: SET
        // SW2: 설정 중 -5분
        // SW3: 설정 중 +5분 / 메인에서 START-STOP
        handleTimerButtons(
            buttons.sw1,
            buttons.sw2,
            buttons.sw3
        );

        stepTimer();
        return;
    }

    // =================================================
    // MUSIC
    // =================================================

    if (currentScreen() == ScreenMode::MUSIC) {

        // SW3: HOME
        if (buttons.sw3) {
            exitMusicScreen();

            changeScreen(ScreenMode::HOME);
            resetHomeScreen();

            Serial.println("[SCREEN] MUSIC -> HOME");

            stepHomeScreen();
            return;
        }

        handleMusicButtons(buttons.sw1, buttons.sw2);
        stepMusicScreen();
        return;
    }
}
