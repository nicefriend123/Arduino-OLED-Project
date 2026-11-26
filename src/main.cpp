#include <Arduino.h>
#include "snot.h"

// 버튼 배치
// SW1(GPIO4)  : TIMER 메뉴
// SW2(GPIO5)  : CHEER 메뉴
// SW3(GPIO18) : EXTRA 메뉴
// SW4(GPIO19) : SNOT 애니메이션 재생/정지
#define BTN_TIMER_PIN 4
#define BTN_CHEER_PIN 5
#define BTN_EXTRA_PIN 18
#define BTN_ANIM_PIN 19

#define SDA_PIN 21
#define SCL_PIN 22

enum ScreenMode {
  MODE_HOME = 0,
  MODE_POMODORO,
  MODE_CHEER,
  MODE_EXTRA
};

static ScreenMode currentMode = MODE_HOME;

struct ButtonDebouncer {
  uint8_t pin;
  bool lastReading = HIGH;
  bool stableState = HIGH;
  unsigned long lastChangeMs = 0;
};

static ButtonDebouncer btnTimer = { BTN_TIMER_PIN };
static ButtonDebouncer btnCheer = { BTN_CHEER_PIN };
static ButtonDebouncer btnExtra = { BTN_EXTRA_PIN };
static ButtonDebouncer btnAnim = { BTN_ANIM_PIN };

static const unsigned long DEBOUNCE_MS = 45;

static bool wasPressed(ButtonDebouncer& button) {
  const bool reading = digitalRead(button.pin);
  const unsigned long now = millis();

  if (reading != button.lastReading) {
    button.lastChangeMs = now;
  }

  bool pressed = false;
  if (now - button.lastChangeMs >= DEBOUNCE_MS) {
    if (reading != button.stableState) {
      button.stableState = reading;
      pressed = (button.stableState == LOW);
    }
  }

  button.lastReading = reading;
  return pressed;
}

void setup() {
  Serial.begin(115200);
  delay(150);

  pinMode(BTN_TIMER_PIN, INPUT_PULLUP);
  pinMode(BTN_CHEER_PIN, INPUT_PULLUP);
  pinMode(BTN_EXTRA_PIN, INPUT_PULLUP);
  pinMode(BTN_ANIM_PIN, INPUT_PULLUP);

  initSnotAnimation(SDA_PIN, SCL_PIN);
  resetHomeScreen();

  Serial.println();
  Serial.println("[HOME] 초기 화면 준비 완료");
  Serial.println("SW1 GPIO4  = TIMER");
  Serial.println("SW2 GPIO5  = CHEER");
  Serial.println("SW3 GPIO18 = EXTRA");
  Serial.println("SW4 GPIO19 = SNOT 애니메이션 재생/정지");
}

void loop() {
  // 이번 단계에서는 HOME 화면과 버튼 입력 구조만 먼저 완성한다.
  if (currentMode != MODE_HOME) {
    currentMode = MODE_HOME;
  }

  if (wasPressed(btnTimer)) {
    Serial.println("[MENU] TIMER 선택 - 다음 단계에서 뽀모도로 화면 연결");
  }

  if (wasPressed(btnCheer)) {
    Serial.println("[MENU] CHEER 선택 - 다음 단계에서 응원 화면 연결");
  }

  if (wasPressed(btnExtra)) {
    Serial.println("[MENU] EXTRA 선택 - 추후 기능");
  }

  if (wasPressed(btnAnim)) {
    toggleHomeAnimation();
    Serial.println(isHomeAnimationEnabled() ? "[HOME] SNOT 애니메이션 재생" : "[HOME] SNOT 애니메이션 정지");
  }

  stepHomeScreen();
}
