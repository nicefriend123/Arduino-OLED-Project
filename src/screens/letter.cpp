#include "letter.h"
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

namespace {
constexpr uint8_t SCREEN_WIDTH = 128;
constexpr uint8_t SCREEN_HEIGHT = 64;
constexpr int8_t OLED_RESET = -1;
constexpr uint8_t SCREEN_ADDRESS = 0x3C;
constexpr unsigned long DRAW_INTERVAL_MS = 120;
constexpr uint16_t NOTE_GAP_MS = 45;

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

struct LetterNote {
  uint16_t frequency;
  uint16_t durationMs;
};

// "Airplane" (Mary Had a Little Lamb) melody, using E4, D4 and C4.
// Each entry is one note; the short gap keeps repeated notes distinct.
constexpr LetterNote melody[] = {
  {330, 260}, {294, 260}, {262, 260}, {294, 260},
  {330, 260}, {330, 260}, {330, 500},
  {294, 260}, {294, 260}, {294, 500},
  {330, 260}, {330, 260}, {330, 500},
  {330, 260}, {294, 260}, {262, 260}, {294, 260},
  {330, 260}, {330, 260}, {330, 500},
  {294, 260}, {294, 260}, {330, 260}, {294, 260}, {262, 600}
};
constexpr size_t MELODY_COUNT = sizeof(melody) / sizeof(melody[0]);

uint8_t buzzerPin = 23;
bool oledReady = false;
bool playing = false;
bool paused = false;
bool inNoteGap = false;
size_t noteIndex = 0;
unsigned long phaseStartedAt = 0;
unsigned long elapsedBeforePause = 0;
unsigned long phaseDurationMs = 0;
unsigned long lastDrawMs = 0;

void silenceBuzzer() {
  noTone(buzzerPin);
}

void startNote() {
  inNoteGap = false;
  elapsedBeforePause = 0;
  phaseDurationMs = melody[noteIndex].durationMs;
  phaseStartedAt = millis();
  tone(buzzerPin, melody[noteIndex].frequency);
}

void startSong() {
  silenceBuzzer();
  noteIndex = 0;
  playing = true;
  paused = false;
  startNote();
}

void pauseSong() {
  if (!playing || paused) return;

  elapsedBeforePause += millis() - phaseStartedAt;
  if (elapsedBeforePause > phaseDurationMs) elapsedBeforePause = phaseDurationMs;
  paused = true;
  silenceBuzzer();
}

void resumeSong() {
  if (!playing || !paused) return;

  phaseStartedAt = millis();
  paused = false;
  if (!inNoteGap) tone(buzzerPin, melody[noteIndex].frequency);
}

void updateSong() {
  if (!playing || paused) return;

  const unsigned long elapsed = elapsedBeforePause + (millis() - phaseStartedAt);
  if (elapsed < phaseDurationMs) return;

  if (!inNoteGap) {
    silenceBuzzer();
    inNoteGap = true;
    elapsedBeforePause = 0;
    phaseDurationMs = NOTE_GAP_MS;
    phaseStartedAt = millis();
    return;
  }

  ++noteIndex;
  if (noteIndex >= MELODY_COUNT) {
    playing = false;
    paused = false;
    noteIndex = MELODY_COUNT;
    silenceBuzzer();
    return;
  }

  startNote();
}

void drawLetterScreen() {
  if (!oledReady) return;

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.print(F("LETTER PLAYER"));
  display.drawLine(0, 10, 127, 10, SSD1306_WHITE);

  display.setTextSize(2);
  display.setCursor(15, 16);
  display.print(F("AIRPLANE"));

  display.setTextSize(1);
  display.setCursor(0, 34);
  if (paused) {
    display.print(F("PAUSED"));
  } else if (playing) {
    display.print(F("PLAYING"));
  } else if (noteIndex >= MELODY_COUNT) {
    display.print(F("FINISHED"));
  } else {
    display.print(F("READY"));
  }

  const uint8_t progressWidth = (noteIndex >= MELODY_COUNT)
      ? 118
      : static_cast<uint8_t>((noteIndex * 118U) / MELODY_COUNT);
  display.drawRect(5, 42, 118, 7, SSD1306_WHITE);
  if (progressWidth > 0) display.fillRect(6, 43, progressWidth, 5, SSD1306_WHITE);

  display.setCursor(0, 50);
  display.print(F("SW1 REPLAY"));
  display.setCursor(72, 50);
  display.print(F("SW2 PAUSE"));
  display.setCursor(0, 56);
  display.print(F("SW3 EXIT"));
  display.display();
}
} // namespace

void initLetterScreen(uint8_t sdaPin, uint8_t sclPin, uint8_t selectedBuzzerPin) {
  buzzerPin = selectedBuzzerPin;
  pinMode(buzzerPin, OUTPUT);
  silenceBuzzer();

  Wire.begin(sdaPin, sclPin);
  oledReady = display.begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDRESS);
  if (!oledReady) {
    Serial.println(F("[LETTER] OLED initialization failed"));
  }

  noteIndex = 0;
  playing = false;
  paused = false;
  inNoteGap = false;
  elapsedBeforePause = 0;
  phaseDurationMs = 0;
  lastDrawMs = 0;

  startSong();
  drawLetterScreen();
  Serial.println(F("[LETTER] Airplane melody started"));
}

void handleLetterButtons(bool sw1, bool sw2) {
  if (sw1) {
    startSong();
    Serial.println(F("[LETTER] Replay"));
    return;
  }

  if (sw2) {
    if (!playing) return;
    if (paused) {
      resumeSong();
      Serial.println(F("[LETTER] Resume"));
    } else {
      pauseSong();
      Serial.println(F("[LETTER] Pause"));
    }
  }
}

void stepLetterScreen() {
  updateSong();

  const unsigned long now = millis();
  if (now - lastDrawMs < DRAW_INTERVAL_MS) return;
  lastDrawMs = now;
  drawLetterScreen();
}

void exitLetterScreen() {
  silenceBuzzer();
  playing = false;
  paused = false;
  inNoteGap = false;

  if (oledReady) {
    display.clearDisplay();
    display.display();
  }
  Serial.println(F("[LETTER] Stopped"));
}
