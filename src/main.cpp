#include <Arduino.h>
#include "hardware/buttons.h"
#include "core/screen_manager.h"
#include "screens/home.h"
#include "screens/sleep_screen.h"
#include "screens/temp1.h"

constexpr uint8_t OLED_SDA = 21;
constexpr uint8_t OLED_SCL = 22;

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
  Serial.println("SW1 GPIO4 | SW2 GPIO5 | SW3 GPIO18 | SW4 GPIO19");
}

void loop() {
  const ScreenMode previousScreen = currentScreen();
  const ButtonEvents buttons = pollButtons();
  const bool screenChanged = updateScreenManager(buttons.any);
  const bool wokeFromSleep = screenChanged && previousScreen == ScreenMode::SLEEP && currentScreen() == ScreenMode::HOME;

  if (screenChanged && currentScreen() == ScreenMode::HOME) {
    resetHomeScreen();
    Serial.println("[SCREEN] SLEEP -> HOME (button wake)");
  } else if (screenChanged && currentScreen() == ScreenMode::SLEEP) {
    resetSleepAnimation();
    Serial.println("[SCREEN] HOME -> SLEEP (10-minute idle)");
  }

  if (currentScreen() == ScreenMode::SLEEP) {
    stepSleepAnimation();
    return;
  }

  if (currentScreen() == ScreenMode::HOME) {
    if (wokeFromSleep) { stepHomeScreen(); return; }

    if (buttons.sw1) {
      changeScreen(ScreenMode::TEMP1);
      initTemp1();
      Serial.println("[SCREEN] HOME -> POMODORO");
      stepTemp1();
      return;
    }
    if (buttons.sw2) Serial.println("[MENU] TEMP2 / CHEER placeholder");
    if (buttons.sw3) Serial.println("[MENU] TEMP3 / EXTRA placeholder");
    if (buttons.sw4) {
      toggleHomeAnimation();
      Serial.println(isHomeAnimationEnabled() ? "[HOME] Animation ON" : "[HOME] Animation OFF");
    }
    stepHomeScreen();
    return;
  }

  if (currentScreen() == ScreenMode::TEMP1) {
    // SW3 always exits Pomodoro and returns to HOME.
    if (buttons.sw3) {
      exitTemp1();
      changeScreen(ScreenMode::HOME);
      resetHomeScreen();
      Serial.println("[SCREEN] POMODORO -> HOME");
      stepHomeScreen();
      return;
    }

    handleTemp1Buttons(buttons.sw1, buttons.sw2, buttons.sw4);
    stepTemp1();
  }
}
