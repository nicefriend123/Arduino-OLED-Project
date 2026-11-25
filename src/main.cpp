#include <Arduino.h>
#include "snot.h"
#include "sleep.h"
#include "info.h"

#define BTN_ANIM_PIN 4   // 기존 버튼: SNOT <-> SLEEP 전환
#define BTN_INFO_PIN 5   // 추가 버튼(D5): 정보 화면(날씨/시간/배터리) 토글
#define SDA_PIN 21
#define SCL_PIN 22
#define BAT_ADC_PIN 34

enum ScreenMode {
  MODE_SNOT = 0,
  MODE_SLEEP = 1,
  MODE_INFO = 2
};

ScreenMode currentMode = MODE_SNOT;
ScreenMode lastAnimMode = MODE_SNOT;

struct ButtonDebouncer {
  uint8_t pin;
  bool lastReading = HIGH;
  bool stableState = HIGH;
  unsigned long lastChangeMs = 0;
};

ButtonDebouncer btnAnim = { BTN_ANIM_PIN };
ButtonDebouncer btnInfo = { BTN_INFO_PIN };
const unsigned long debounceDelay = 50;

static bool wasPressed(ButtonDebouncer& b) {
  bool reading = digitalRead(b.pin);
  unsigned long now = millis();

  if (reading != b.lastReading) {
    b.lastChangeMs = now;
  }

  bool pressedEvent = false;
  if ((now - b.lastChangeMs) > debounceDelay) {
    if (reading != b.stableState) {
      b.stableState = reading;
      if (b.stableState == LOW) {
        pressedEvent = true;
      }
    }
  }

  b.lastReading = reading;
  return pressedEvent;
}

void setup() {
  Serial.begin(115200);
  delay(300);

  pinMode(BTN_ANIM_PIN, INPUT_PULLUP);
  pinMode(BTN_INFO_PIN, INPUT_PULLUP);

  initSnotAnimation(SDA_PIN, SCL_PIN);
  initSleepAnimation(SDA_PIN, SCL_PIN);
  initInfoScreen(SDA_PIN, SCL_PIN, BAT_ADC_PIN);

  Serial.println("준비 완료: GPIO4=애니메이션 전환, D5(GPIO5)=정보화면 토글");
}

void loop() {
  // 1. 애니메이션 전환 버튼 (SNOT <-> SLEEP)
  if (wasPressed(btnAnim)) {
    if (currentMode == MODE_INFO) {
      currentMode = lastAnimMode;
    } else {
      currentMode = (currentMode == MODE_SNOT) ? MODE_SLEEP : MODE_SNOT;
      lastAnimMode = currentMode;
    }

    if (currentMode == MODE_SLEEP) {
      resetSleepAnimation();
    }
    Serial.println(currentMode == MODE_SLEEP ? "모드 -> SLEEP" : "모드 -> SNOT");
  }

  // 2. 정보 화면 토글 버튼 (D5 / GPIO 5)
  if (wasPressed(btnInfo)) {
    if (currentMode != MODE_INFO) {
      if (currentMode == MODE_SNOT || currentMode == MODE_SLEEP) {
        lastAnimMode = currentMode;
      }
      currentMode = MODE_INFO;
      resetInfoScreen();
      Serial.println("모드 -> INFO (날씨/시간/배터리)");
    } else {
      currentMode = lastAnimMode;
      if (currentMode == MODE_SLEEP) {
        resetSleepAnimation();
      }
      Serial.println(currentMode == MODE_SLEEP ? "복귀 -> SLEEP" : "복귀 -> SNOT");
    }
  }

  // 3. 현재 모드 실행
  if (currentMode == MODE_SNOT) {
    stepSnotAnimation();
  } else if (currentMode == MODE_SLEEP) {
    stepSleepAnimation();
  } else {
    stepInfoScreen();
  }
}