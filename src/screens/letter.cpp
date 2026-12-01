#include "letter.h"
#include "puppy.h"

#include <Arduino.h>
#include <stdio.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

namespace {

constexpr uint8_t SCREEN_WIDTH = 128;
constexpr uint8_t SCREEN_HEIGHT = 64;
constexpr int8_t OLED_RESET = -1;
constexpr uint8_t SCREEN_ADDRESS = 0x3C;

// 원곡 18.10초부터 145.15초까지 재생한다.
// 상대 재생 시간은 약 127.05초(127050ms)이다.
constexpr uint32_t SONG_DURATION_MS = 127050UL;

// 8프레임 애니메이션의 프레임 간격(140ms)에 맞춰 OLED를 갱신한다.
constexpr uint32_t PLAYER_SCREEN_REFRESH_MS = 140UL;

// 음표 사이의 짧은 검출 공백을 부드럽게 연결하는 기준
constexpr uint32_t SAME_NOTE_BRIDGE_MS = 150;
constexpr uint32_t OTHER_NOTE_BRIDGE_MS = 120;

// 원곡 약 79~84초(플레이어 경과 약 60.9~65.9초)는
// 검출된 짧은 공백이 연속적으로 나타나므로 조금 더 부드럽게 연결한다.
constexpr uint32_t MID_SECTION_START_MS = 60900;
constexpr uint32_t MID_SECTION_END_MS = 65900;
constexpr uint32_t MID_SECTION_BRIDGE_MS = 150;

// 플레이어 경과 약 24.6초 구간(원곡 약 42.7초)
// 짧게 검출된 G3와 다음 A3 사이의 약 232ms 공백만 연결한다.
// 이 구간의 다른 공백에는 영향을 주지 않는다.
constexpr uint32_t PLAYER_24_G3_A3_GAP_START_MS = 24637;
constexpr uint32_t PLAYER_24_G3_A3_GAP_END_MS = 24869;
constexpr uint32_t PLAYER_24_G3_A3_BRIDGE_MS = 240;

// 플레이어 경과 16~17초 구간(원곡 약 34.1~35.1초)
// 앞 음표와 A#3 사이의 약 128ms 공백을 조금 더 자연스럽게 연결한다.
constexpr uint32_t EARLY_REVIEW_START_MS = 15750;
constexpr uint32_t EARLY_REVIEW_END_MS = 17000;
constexpr uint32_t EARLY_REVIEW_BRIDGE_MS = 150;

// 플레이어 경과 41~43초 구간(원곡 약 59.1~61.1초)
// 128ms와 185ms의 짧은 공백만 연결한다.
// 417ms 공백은 실제 쉼표인지 미검출인지 확인 전까지 보존한다.
constexpr uint32_t LATER_REVIEW_START_MS = 41000;
constexpr uint32_t LATER_REVIEW_END_MS = 43000;
constexpr uint32_t LATER_REVIEW_BRIDGE_MS = 190;

// 플레이어 경과 28~29초 구간(원곡 약 46.1~47.1초)
// G3 조각 사이의 짧은 공백만 연결한다. G3를 A3 직전까지 길게 늘이지 않는다.
constexpr uint32_t PLAYER_28_SECTION_START_MS = 28000;
constexpr uint32_t PLAYER_28_SECTION_END_MS = 29400;
constexpr uint32_t PLAYER_28_SECTION_BRIDGE_MS = 200;

// 플레이어 경과 48~49초 구간(원곡 약 66.1~67.1초)
// F3 다음 G#3까지 약 940ms 공백은 너무 길게 한 음을 끌지 않도록 연결하지 않는다.
// 이 구간에서는 짧은 공백만 최대 150ms까지 허용한다.
constexpr uint32_t PLAYER_48_SECTION_START_MS = 48000;
constexpr uint32_t PLAYER_48_SECTION_END_MS = 49100;
constexpr uint32_t PLAYER_48_SECTION_BRIDGE_MS = 150;

// 플레이어 경과 17~18초 구간(원곡 약 35.1~36.1초)
// G3→F3, F3→E3 사이에 남은 약 244ms / 290ms 공백을
// 해당 구간에서만 연결해 음이 툭 끊기는 현상을 줄인다.
constexpr uint32_t PLAYER_17_SECTION_START_MS = 16600;
constexpr uint32_t PLAYER_17_SECTION_END_MS = 18250;
constexpr uint32_t PLAYER_17_SECTION_BRIDGE_MS = 300;

// 플레이어 경과 40~41초 구간(원곡 약 58.1~59.4초).
// 앞선 후보 타임라인에 남아 있던 A3→G3→F3 하행 흐름을 보충한다.
// C4→A3(174ms)와 A3→G3(100ms)의 짧은 경계만 연결한다.
constexpr uint32_t PLAYER_40_SECTION_START_MS = 40000;
constexpr uint32_t PLAYER_40_SECTION_END_MS = 41320;
constexpr uint32_t PLAYER_40_SECTION_BRIDGE_MS = 180;

// 플레이어 경과 46.95~48.15초 구간(원곡 약 65.05~66.25초).
// F3 사이의 짧은 243ms 공백만 연결하고, 615ms 공백은 남겨
// 한 음이 약 2.5초 연속되는 현상을 줄인다.
constexpr uint32_t PLAYER_47_SECTION_START_MS = 46950;
constexpr uint32_t PLAYER_47_SECTION_END_MS = 48150;
constexpr uint32_t PLAYER_47_SAME_NOTE_BRIDGE_MS = 250;
// 47~48초 구간의 F3 사이 615ms 공백은 전부 메우면 한 음이 너무 길어진다.
// 앞부분 350ms만 연장하고 나머지는 짧은 쉼으로 남긴다.
constexpr uint32_t PLAYER_47_PARTIAL_EXTENSION_MS = 350;

// 플레이어 경과 1:05 부근(원곡 약 83.4~84.3초).
// 원래 추출된 저음 E3/F3 음형을 복원하고 짧은 전환 공백만 연결한다.
constexpr uint32_t PLAYER_65_SECTION_START_MS = 65341;
constexpr uint32_t PLAYER_65_SECTION_END_MS = 66154;
constexpr uint32_t PLAYER_65_SECTION_BRIDGE_MS = 140;

// 플레이어 경과 1:09~1:10: A#3 -> A3 -> A#3 -> C4 흐름의 짧은 공백을 연결한다.
constexpr uint32_t PLAYER_69_SECTION_START_MS = 68800;
constexpr uint32_t PLAYER_69_SECTION_END_MS = 70200;
constexpr uint32_t PLAYER_69_SECTION_BRIDGE_MS = 380;

// 플레이어 경과 1:45 부근: C4/C#4 전환과 반복 C#4 사이의 툭 끊김을 줄인다.
constexpr uint32_t PLAYER_105_SECTION_START_MS = 104500;
constexpr uint32_t PLAYER_105_SECTION_END_MS = 105800;
constexpr uint32_t PLAYER_105_SECTION_BRIDGE_MS = 220;

Adafruit_SSD1306 display(
    SCREEN_WIDTH,
    SCREEN_HEIGHT,
    &Wire,
    OLED_RESET
);

bool oledReady = false;
bool playing = false;
bool paused = false;


// 12x12 Hangul glyphs used by the one-page safety confirmation screen.
// Each row occupies two bytes (MSB first), compatible with Adafruit_GFX drawBitmap().
struct HangulGlyph {
    uint16_t code;
    uint8_t bitmap[24];
};

const HangulGlyph HANGUL_GLYPHS[] = {
    {0xAC00, {0x00, 0x00, 0x00, 0x80, 0x3C, 0x80, 0x04, 0x80, 0x04, 0x80, 0x0C, 0xC0, 0x08, 0x80, 0x30, 0x80, 0x20, 0x80, 0x00, 0x80, 0x00, 0x80, 0x00, 0x00}}, // 가
    {0xAE30, {0x00, 0x00, 0x00, 0x00, 0x3E, 0x80, 0x06, 0x80, 0x06, 0x80, 0x04, 0x80, 0x08, 0x80, 0x18, 0x80, 0x20, 0x80, 0x00, 0x80, 0x00, 0x00, 0x00, 0x00}}, // 기
    {0xB098, {0x00, 0x00, 0x00, 0x80, 0x20, 0x80, 0x20, 0x80, 0x20, 0x80, 0x20, 0xC0, 0x20, 0x80, 0x3E, 0x80, 0x00, 0x80, 0x00, 0x80, 0x00, 0x80, 0x00, 0x00}}, // 나
    {0xB3C4, {0x00, 0x00, 0x00, 0x00, 0x1F, 0x80, 0x10, 0x00, 0x10, 0x00, 0x10, 0x00, 0x1F, 0x80, 0x04, 0x00, 0x06, 0x00, 0x3F, 0xC0, 0x00, 0x00, 0x00, 0x00}}, // 도
    {0xB4A4, {0x00, 0x00, 0x00, 0x00, 0x3E, 0x80, 0x20, 0x80, 0x30, 0x80, 0x1E, 0x80, 0x03, 0x80, 0x3E, 0x80, 0x08, 0x80, 0x08, 0x80, 0x00, 0x00, 0x00, 0x00}}, // 뒤
    {0xB78C, {0x00, 0x00, 0x00, 0x80, 0x1E, 0x80, 0x06, 0x80, 0x38, 0xC0, 0x37, 0x80, 0x18, 0x80, 0x0F, 0x80, 0x10, 0x80, 0x10, 0x80, 0x1F, 0x80, 0x00, 0x00}}, // 람
    {0xB85C, {0x00, 0x00, 0x00, 0x00, 0x1F, 0x80, 0x00, 0x80, 0x1F, 0x80, 0x10, 0x00, 0x10, 0x00, 0x0F, 0x80, 0x06, 0x00, 0x3F, 0xC0, 0x00, 0x00, 0x00, 0x00}}, // 로
    {0xB9AC, {0x00, 0x00, 0x00, 0x00, 0x3E, 0x80, 0x02, 0x80, 0x06, 0x80, 0x3C, 0x80, 0x20, 0x80, 0x3F, 0x80, 0x18, 0x80, 0x00, 0x80, 0x00, 0x00, 0x00, 0x00}}, // 리
    {0xBB34, {0x00, 0x00, 0x1F, 0x80, 0x10, 0x80, 0x10, 0x80, 0x1F, 0x80, 0x00, 0x00, 0x3F, 0xC0, 0x06, 0x00, 0x04, 0x00, 0x06, 0x00, 0x00, 0x00, 0x00, 0x00}}, // 무
    {0xC0AC, {0x00, 0x00, 0x00, 0x80, 0x08, 0x80, 0x08, 0x80, 0x08, 0x80, 0x18, 0xC0, 0x1C, 0x80, 0x36, 0x80, 0x20, 0x80, 0x00, 0x80, 0x00, 0x80, 0x00, 0x00}}, // 사
    {0xC18C, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x06, 0x00, 0x0E, 0x00, 0x19, 0x80, 0x30, 0x80, 0x04, 0x00, 0x06, 0x00, 0x3F, 0xC0, 0x00, 0x00, 0x00, 0x00}}, // 소
    {0xC218, {0x00, 0x00, 0x00, 0x00, 0x06, 0x00, 0x0F, 0x00, 0x19, 0x80, 0x00, 0x00, 0x3F, 0xC0, 0x06, 0x00, 0x04, 0x00, 0x06, 0x00, 0x00, 0x00, 0x00, 0x00}}, // 수
    {0xC544, {0x00, 0x00, 0x00, 0x80, 0x1C, 0x80, 0x26, 0x80, 0x22, 0x80, 0x22, 0xC0, 0x22, 0x80, 0x34, 0x80, 0x08, 0x80, 0x00, 0x80, 0x00, 0x80, 0x00, 0x00}}, // 아
    {0xC5B4, {0x00, 0x00, 0x00, 0x00, 0x1C, 0x80, 0x36, 0x80, 0x22, 0x80, 0x23, 0x80, 0x22, 0x80, 0x34, 0x80, 0x08, 0x80, 0x00, 0x80, 0x00, 0x00, 0x00, 0x00}}, // 어
    {0xC5C6, {0x00, 0x00, 0x18, 0x80, 0x36, 0x80, 0x23, 0x80, 0x22, 0x80, 0x1C, 0x80, 0x00, 0x80, 0x14, 0x80, 0x1D, 0x80, 0x17, 0xC0, 0x08, 0x00, 0x00, 0x00}}, // 없
    {0xC5D0, {0x00, 0x00, 0x00, 0x00, 0x39, 0x40, 0x25, 0x40, 0x27, 0x40, 0x27, 0x40, 0x25, 0x40, 0x39, 0x40, 0x01, 0x40, 0x01, 0x40, 0x00, 0x00, 0x00, 0x00}}, // 에
    {0xC62C, {0x00, 0x00, 0x0F, 0x00, 0x19, 0x80, 0x10, 0x80, 0x0F, 0x00, 0x3E, 0xC0, 0x1F, 0x80, 0x1F, 0x80, 0x1F, 0x80, 0x10, 0x00, 0x1F, 0x80, 0x00, 0x00}}, // 올
    {0xC694, {0x00, 0x00, 0x00, 0x00, 0x0F, 0x00, 0x19, 0x80, 0x30, 0x80, 0x11, 0x80, 0x0F, 0x00, 0x09, 0x00, 0x19, 0x00, 0x3F, 0xC0, 0x00, 0x00, 0x00, 0x00}}, // 요
    {0xC704, {0x00, 0x00, 0x00, 0x00, 0x1E, 0x80, 0x22, 0x80, 0x36, 0x80, 0x1C, 0x80, 0x23, 0x80, 0x3C, 0x80, 0x08, 0x80, 0x08, 0x80, 0x00, 0x00, 0x00, 0x00}}, // 위
    {0xC774, {0x00, 0x00, 0x00, 0x00, 0x1C, 0x80, 0x36, 0x80, 0x22, 0x80, 0x22, 0x80, 0x22, 0x80, 0x16, 0x80, 0x08, 0x80, 0x00, 0x80, 0x00, 0x00, 0x00, 0x00}}, // 이
    {0xC788, {0x00, 0x00, 0x08, 0x80, 0x3E, 0x80, 0x22, 0x80, 0x22, 0x80, 0x1C, 0x80, 0x08, 0x80, 0x09, 0x80, 0x0D, 0x80, 0x1F, 0xC0, 0x00, 0x00, 0x00, 0x00}}, // 있
    {0xC8FC, {0x00, 0x00, 0x1F, 0x00, 0x03, 0x00, 0x07, 0x00, 0x1D, 0x80, 0x00, 0x00, 0x3F, 0xC0, 0x06, 0x00, 0x04, 0x00, 0x06, 0x00, 0x00, 0x00, 0x00, 0x00}}, // 주
};

const uint8_t HANGUL_GLYPH_COUNT =
    sizeof(HANGUL_GLYPHS) / sizeof(HANGUL_GLYPHS[0]);

const uint8_t* findHangulGlyph(uint16_t code) {
    for (uint8_t i = 0; i < HANGUL_GLYPH_COUNT; ++i) {
        if (HANGUL_GLYPHS[i].code == code) {
            return HANGUL_GLYPHS[i].bitmap;
        }
    }
    return nullptr;
}

int utf8TextWidth12(const char* text) {
    int width = 0;
    const uint8_t* p = reinterpret_cast<const uint8_t*>(text);

    while (*p) {
        if ((p[0] & 0xF0) == 0xE0 && p[1] && p[2]) {
            width += 12;
            p += 3;
        } else if (*p == ' ') {
            width += 4;
            ++p;
        } else {
            width += 6;
            ++p;
        }
    }
    return width;
}

void drawKoreanTextAt12(const char* text, int x, int y) {
    const uint8_t* p = reinterpret_cast<const uint8_t*>(text);

    while (*p) {
        if ((p[0] & 0xF0) == 0xE0 && p[1] && p[2]) {
            const uint16_t code = static_cast<uint16_t>(
                ((p[0] & 0x0F) << 12) |
                ((p[1] & 0x3F) << 6) |
                (p[2] & 0x3F)
            );

            const uint8_t* bitmap = findHangulGlyph(code);
            if (bitmap) {
                display.drawBitmap(x, y, bitmap, 12, 12, SSD1306_WHITE);
            }
            x += 12;
            p += 3;
        } else if (*p == ' ') {
            x += 4;
            ++p;
        } else {
            display.setTextSize(1);
            display.setTextColor(SSD1306_WHITE);
            display.setCursor(x, y + 2);
            display.write(*p);
            x += 6;
            ++p;
        }
    }
}

void drawKoreanTextCentered12(const char* text, int y) {
    const int x = (128 - utf8TextWidth12(text)) / 2;
    drawKoreanTextAt12(text, x, y);
}

void drawLetterWarningScreen() {
    if (!oledReady) return;

    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);

    // 안내문은 기존 12x12 한글 글리프로 중앙 정렬한다.
    drawKoreanTextCentered12("주위에 사람이", 1);
    drawKoreanTextCentered12("아무도 없나요?", 15);
    drawKoreanTextCentered12("소리가 나올 수 있어요", 28);

    // SW1 / SW2를 각각 독립된 네모 상자 안에 표시한다.
    // 각 상자: 윗줄은 버튼 번호, 아랫줄은 한글 기능 안내.
    constexpr int BOX_Y = 41;
    constexpr int BOX_H = 22;
    constexpr int BOX_W = 62;
    constexpr int LEFT_BOX_X = 1;
    constexpr int RIGHT_BOX_X = 65;

    display.drawRect(LEFT_BOX_X, BOX_Y, BOX_W, BOX_H, SSD1306_WHITE);
    display.drawRect(RIGHT_BOX_X, BOX_Y, BOX_W, BOX_H, SSD1306_WHITE);

    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    display.drawLine(LEFT_BOX_X + 1, 50, LEFT_BOX_X + BOX_W - 2, 50, SSD1306_WHITE);
    display.drawLine(RIGHT_BOX_X + 1, 50, RIGHT_BOX_X + BOX_W - 2, 50, SSD1306_WHITE);

    display.setCursor(23, 42);
    display.print(F("SW1"));
    drawKoreanTextAt12("뒤로가기", 8, 51);

    display.setCursor(87, 42);
    display.print(F("SW2"));
    drawKoreanTextAt12("없어요", 78, 51);

    display.display();
}

// 화면 함수보다 아래에서 정의되므로 먼저 선언한다.
uint32_t getPlaybackElapsed();

void drawLetterPlaybackScreen() {
    if (!oledReady) return;

    uint32_t elapsed = getPlaybackElapsed();
    if (elapsed > SONG_DURATION_MS) elapsed = SONG_DURATION_MS;

    display.clearDisplay();

    // SW2로 재생이 시작되면 강아지 애니메이션과 눈 내리는 배경을 표시한다.
    // 상단 PLAYING/PAUSED/FINISHED 문구, 경과 시간, 구분선은 표시하지 않는다.
    puppyDrawFrame(display, elapsed);

    // 재생 위치만 화면 맨 아래의 얇은 막대로 유지한다.
    display.drawRect(2, 56, 124, 6, SSD1306_WHITE);
    const uint32_t progressWidth =
        (elapsed * 120UL) / SONG_DURATION_MS;
    if (progressWidth > 0) {
        display.fillRect(4, 58, static_cast<int16_t>(progressWidth), 2,
                         SSD1306_WHITE);
    }

    display.display();
}

struct LetterNote {
    uint32_t startMs;
    uint32_t endMs;
    uint16_t frequency;
};

// 시간은 원곡 18.10초를 기준으로 한 상대 시간(ms)이다.
// 첫 구간은 사용자가 직접 확인하고 확정한 음표를 사용한다.
// 나머지 구간은 vocal_melody_clean.csv에서 변환한 데이터다.
// 2ms짜리 중복 경계 음표 {10320, 10322, 131}은 제외했다.
constexpr LetterNote melody[] = {

    // ======================================
    // 수동 확정 도입부: 원곡 18.10초 ~ 28.42초
    // ======================================
    {0, 190, 175},       // F3
    {190, 550, 196},     // G3
    {550, 1390, 220},   // A3
    {1560, 1720, 233},  // A#3
    {1720, 2590, 220},  // A3

    // 21초 구간
    {3050, 3240, 196},  // G3
    {3240, 3440, 175},  // F3
    {3440, 3550, 185},  // F#3
    {3550, 4570, 196},  // G3
    {4570, 4760, 233},  // A#3
    {4760, 5650, 220},  // A3

    // 24초 구간
    {6190, 6370, 196},  // G3
    {6370, 6810, 175},  // F3
    {6810, 7100, 165},  // E3
    {7100, 7550, 175},  // F3

    // 마지막 하행 멜로디
    {7810, 8160, 165},  // E3
    {8160, 8350, 175},  // F3
    {8350, 8610, 165},  // E3
    {8780, 9090, 147},  // D3
    {9090, 10320, 131}, // C3

    // ======================================
    // 자동 변환된 나머지 멜로디
    // ======================================
    {11981, 12121, 175},   // MIDI 53, 원곡 30.08s
    {12167, 12307, 196},   // MIDI 55, 원곡 30.27s
    {12399, 12551, 220},   // MIDI 57, 원곡 30.50s
    {12620, 13189, 233},   // MIDI 58, 원곡 30.72s
    {13305, 13421, 139},   // MIDI 49, 원곡 31.41s
    {13421, 13596, 147},   // MIDI 50, 원곡 31.52s
    {13700, 13886, 175},   // MIDI 53, 원곡 31.80s
    {14094, 14861, 165},   // MIDI 52, 원곡 32.19s
    {15755, 15871, 220},   // MIDI 57, 원곡 33.85s
    {15999, 16301, 233},   // MIDI 58, 원곡 34.10s
    {16301, 16614, 220},   // MIDI 57, 원곡 34.40s
    {16625, 16916, 196},   // MIDI 55, 원곡 34.73s
    {17160, 17241, 175},   // MIDI 53, 원곡 35.26s
    {17531, 17636, 165},   // MIDI 52, 원곡 35.63s
    {17636, 17822, 175},   // MIDI 53, 원곡 35.74s
    {17903, 18240, 165},   // MIDI 52, 원곡 36.00s
    {18240, 18495, 175},   // MIDI 53, 원곡 36.34s
    {18634, 18739, 220},   // MIDI 57, 원곡 36.73s
    {18739, 18948, 233},   // MIDI 58, 원곡 36.84s
    {18948, 19250, 220},   // MIDI 57, 원곡 37.05s
    {19400, 19633, 196},   // MIDI 55, 원곡 37.50s
    {19656, 19865, 175},   // MIDI 53, 원곡 37.76s
    {20027, 20144, 220},   // MIDI 57, 원곡 38.13s
    {20144, 20364, 233},   // MIDI 58, 원곡 38.24s
    {20503, 20747, 220},   // MIDI 57, 원곡 38.60s
    {20898, 21142, 196},   // MIDI 55, 원곡 39.00s
    {21281, 21514, 175},   // MIDI 53, 원곡 39.38s
    {21548, 23151, 196},   // MIDI 55, 원곡 39.65s
    {24532, 24637, 196},   // MIDI 55, 원곡 42.63s
    {24869, 24997, 220},   // MIDI 57, 원곡 42.97s
    {25112, 25705, 220},   // MIDI 57, 원곡 43.21s
    {25902, 26042, 233},   // MIDI 58, 원곡 44.00s
    {26099, 26912, 220},   // MIDI 57, 원곡 44.20s
    {27341, 27470, 196},   // MIDI 55, 원곡 45.44s
    {27527, 27620, 175},   // MIDI 53, 원곡 45.63s
    {27899, 28062, 196},   // MIDI 55, 원곡 46.00s
    {28247, 28398, 196},   // MIDI 55, 원곡 46.35s
    {28514, 28793, 196},   // MIDI 55, 원곡 46.61s
    {28793, 29100, 233},   // 보완 연결음 A#3, 원곡 약 46.89~47.20s (후보 음형 참고)
    {29100, 29989, 220},   // MIDI 57, A3 진입을 후보 타임라인에 맞춤
    {30546, 30662, 196},   // MIDI 55, 원곡 48.65s
    {30778, 31022, 175},   // MIDI 53, 원곡 48.88s
    {31184, 31324, 165},   // MIDI 52, 원곡 49.28s
    {31451, 31870, 175},   // MIDI 53, 원곡 49.55s
    {32125, 32230, 165},   // MIDI 52, 원곡 50.23s
    {32357, 32636, 175},   // MIDI 53, 원곡 50.46s
    {32636, 32996, 165},   // MIDI 52, 원곡 50.74s
    {33042, 33333, 175},   // MIDI 53, 원곡 51.14s
    {33448, 33576, 294},   // MIDI 62, 원곡 51.55s
    {33727, 34865, 262},   // MIDI 60, 원곡 51.83s
    {35492, 35643, 262},   // MIDI 60, 원곡 53.59s
    {35770, 35945, 233},   // MIDI 58, 원곡 53.87s
    {36142, 36316, 220},   // MIDI 57, 원곡 54.24s
    {36525, 36676, 262},   // MIDI 60, 원곡 54.62s
    {36955, 37199, 262},   // MIDI 60, 원곡 55.05s
    {37372, 37466, 294},   // MIDI 62, 원곡 55.47s
    {37663, 37884, 233},   // MIDI 58, 원곡 55.76s
    {37884, 38174, 220},   // MIDI 57, 원곡 55.98s
    {38255, 38987, 196},   // MIDI 55, 원곡 56.35s
    {39520, 39648, 220},   // MIDI 57, 원곡 57.62s
    {39648, 39718, 233},   // MIDI 58, 원곡 57.75s
    {39927, 40136, 233},   // MIDI 58, 원곡 58.03s
    {40298, 40426, 262},   // MIDI 60, 원곡 58.40s
    // 이전 0.1초 후보 분석에 나타난 짧은 하행 음형을 보충한다.
    {40600, 40900, 220},   // MIDI 57, A3 / 원곡 약 58.70~59.00s
    {41000, 41200, 196},   // MIDI 55, G3 / 원곡 약 59.10~59.30s
    {41200, 41320, 175},   // MIDI 53, F3 / 원곡 약 59.30~59.42s
    {41320, 41425, 175},   // MIDI 53, 원곡 59.42s
    {41842, 41912, 165},   // MIDI 52, 원곡 59.94s
    {41912, 42028, 175},   // MIDI 53, 원곡 60.01s
    {42156, 42516, 165},   // MIDI 52, 원곡 60.26s
    {42516, 42760, 175},   // MIDI 53, 원곡 60.62s
    {42945, 43015, 220},   // MIDI 57, 원곡 61.05s
    {43015, 43224, 233},   // MIDI 58, 원곡 61.12s
    {43224, 43677, 220},   // MIDI 57, 원곡 61.32s
    {43677, 43921, 233},   // MIDI 58, 원곡 61.78s
    {44118, 44397, 147},   // MIDI 50, 원곡 62.22s
    {44478, 44768, 175},   // MIDI 53, 원곡 62.58s
    {45325, 45500, 165},   // MIDI 52, 원곡 63.42s
    {45627, 46963, 175},   // MIDI 53, 원곡 63.73s
    {47206, 47404, 175},   // MIDI 53, 원곡 65.31s
    {48019, 48135, 175},   // MIDI 53, 원곡 66.12s
    {49075, 49169, 208},   // MIDI 56, 원곡 67.17s
    {49226, 49296, 233},   // MIDI 58, 원곡 67.33s
    {49424, 49679, 233},   // MIDI 58, 원곡 67.52s
    {49784, 50028, 233},   // MIDI 58, 원곡 67.88s
    {50120, 50318, 233},   // MIDI 58, 원곡 68.22s
    {50387, 50655, 220},   // MIDI 57, 원곡 68.49s
    {50794, 50898, 156},   // MIDI 51, 원곡 68.89s
    {50898, 51096, 165},   // MIDI 52, 원곡 69.00s
    {51270, 51386, 196},   // MIDI 55, 원곡 69.37s
    {51421, 51595, 220},   // MIDI 57, 원곡 69.52s
    {51618, 52268, 196},   // MIDI 55, 원곡 69.72s
    {52442, 52605, 175},   // MIDI 53, 원곡 70.54s
    {52686, 52965, 175},   // MIDI 53, 원곡 70.79s
    {52965, 53046, 165},   // MIDI 52, 원곡 71.06s
    {53371, 53499, 175},   // MIDI 53, 원곡 71.47s
    {53603, 53685, 220},   // MIDI 57, 원곡 71.70s
    {53685, 53847, 233},   // MIDI 58, 원곡 71.78s
    {53928, 54161, 220},   // MIDI 57, 원곡 72.03s
    {54323, 54579, 196},   // MIDI 55, 원곡 72.42s
    {54706, 55159, 220},   // MIDI 57, 원곡 72.81s
    {55171, 55345, 233},   // MIDI 58, 원곡 73.27s
    {55472, 55647, 220},   // MIDI 57, 원곡 73.57s
    {55739, 55937, 233},   // MIDI 58, 원곡 73.84s
    {56227, 56843, 294},   // MIDI 62, 원곡 74.33s
    {57051, 57133, 311},   // MIDI 63, 원곡 75.15s
    {57133, 57261, 330},   // MIDI 64, 원곡 75.23s
    {57330, 57609, 262},   // MIDI 60, 원곡 75.43s
    {57643, 58387, 233},   // MIDI 58, 원곡 75.74s
    {58479, 58619, 262},   // MIDI 60, 원곡 76.58s
    {58746, 58909, 208},   // MIDI 56, 원곡 76.85s
    {58909, 60105, 220},   // MIDI 57, 원곡 77.01s
    {61266, 61707, 294},   // MIDI 62, 원곡 79.37s
    {61939, 62195, 294},   // MIDI 62, 원곡 80.04s
    {62322, 62462, 294},   // MIDI 62, 원곡 80.42s
    {62496, 62926, 277},   // MIDI 61, 원곡 80.60s
    {63065, 63240, 294},   // MIDI 62, 원곡 81.17s
    {63344, 63681, 330},   // MIDI 64, 원곡 81.44s
    {64203, 64320, 311},   // MIDI 63, 원곡 82.30s
    {64320, 64505, 330},   // MIDI 64, 원곡 82.42s
    {64563, 64726, 349},   // MIDI 65, 원곡 82.66s
    {64853, 65202, 330},   // MIDI 64, 원곡 82.95s
    {65341, 65670, 262},   // C4, 원곡 83.44~83.77초
    // pYIN의 짧은 E3/F3/E3 흔들림을 정리한다.
    // 원래 추출 결과의 E3(약 83.89~84.17초)를 하나로 복원하고
    // 뒤의 짧은 F3만 남겨 불필요한 중간 음을 제거한다.
    {65794, 66073, 165},   // E3, 분절된 E3 구간 병합
    {66073, 66154, 175},   // F3, 짧은 마무리 음
    {67384, 67536, 233},   // MIDI 58, 원곡 85.48s
    {67570, 67710, 220},   // MIDI 57, 원곡 85.67s
    {68000, 68128, 196},   // MIDI 55, 원곡 86.10s
    {68824, 68964, 233},   // MIDI 58, 원곡 86.92s
    {69172, 69405, 220},   // MIDI 57, 원곡 87.27s
    {69497, 69823, 233},   // MIDI 58, 원곡 87.60s
    {70182, 74072, 262},   // C4, 원곡 88.28~92.17s: 같은 음의 검출 공백을 병합
    {76428, 76510, 330},   // MIDI 64, 원곡 94.53s
    {76510, 76673, 349},   // MIDI 65, 원곡 94.61s
    {76765, 76928, 349},   // MIDI 65, 원곡 94.86s
    {77021, 77207, 349},   // MIDI 65, 원곡 95.12s
    {77288, 77439, 262},   // MIDI 60, 원곡 95.39s
    {77531, 78507, 262},   // MIDI 60, 원곡 95.63s
    {79006, 79111, 262},   // MIDI 60, 원곡 97.11s
    {79517, 79877, 392},   // MIDI 67, 원곡 97.62s
    {79981, 80179, 392},   // MIDI 67, 원곡 98.08s
    {80469, 80643, 262},   // MIDI 60, 원곡 98.57s
    {80956, 81317, 277},   // MIDI 61, 원곡 99.06s
    {81653, 81851, 392},   // MIDI 67, 원곡 99.75s
    {82210, 82338, 440},   // MIDI 69, 원곡 100.31s
    {82431, 82594, 392},   // MIDI 67, 원곡 100.53s
    {82872, 83511, 349},   // MIDI 65, 원곡 100.97s
    {83696, 84138, 330},   // MIDI 64, 원곡 101.80s
    {84300, 84567, 349},   // MIDI 65, 원곡 102.40s
    {84672, 84823, 330},   // MIDI 64, 원곡 102.77s
    {84915, 84997, 247},   // MIDI 59, 원곡 103.02s
    {84997, 85322, 262},   // MIDI 60, 원곡 103.10s
    {85473, 85879, 294},   // MIDI 62, 원곡 103.57s
    {86088, 86228, 370},   // MIDI 66, 원곡 104.19s
    {86239, 87644, 392},   // MIDI 67, 원곡 104.34s
    {87980, 88213, 196},   // MIDI 55, 원곡 106.08s
    {88317, 88410, 220},   // MIDI 57, 원곡 106.42s
    {88514, 88759, 233},   // MIDI 58, 원곡 106.61s
    {88886, 89107, 220},   // MIDI 57, 원곡 106.99s
    {89281, 89455, 233},   // MIDI 58, 원곡 107.38s
    {89629, 89780, 294},   // MIDI 62, 원곡 107.73s
    {89966, 90639, 262},   // MIDI 60, 원곡 108.07s
    {91138, 91243, 220},   // MIDI 57, 원곡 109.24s
    {91312, 91441, 233},   // MIDI 58, 원곡 109.41s
    {91533, 91615, 233},   // MIDI 58, 원곡 109.63s
    {91661, 91777, 262},   // MIDI 60, 원곡 109.76s
    {91928, 92056, 262},   // MIDI 60, 원곡 110.03s
    {92288, 92381, 349},   // MIDI 65, 원곡 110.39s
    {92450, 92532, 392},   // MIDI 67, 원곡 110.55s
    {92648, 92822, 330},   // MIDI 64, 원곡 110.75s
    {92949, 93147, 349},   // MIDI 65, 원곡 111.05s
    {93576, 93658, 349},   // MIDI 65, 원곡 111.68s
    {93832, 94030, 330},   // MIDI 64, 원곡 111.93s
    {94285, 94389, 262},   // MIDI 60, 원곡 112.39s
    {94598, 94819, 233},   // MIDI 58, 원곡 112.70s
    {94888, 95098, 220},   // MIDI 57, 원곡 112.99s
    {95225, 95504, 233},   // MIDI 58, 원곡 113.33s
    {96165, 96433, 294},   // MIDI 62, 원곡 114.27s
    {96502, 96619, 415},   // MIDI 68, 원곡 114.60s
    {96619, 96793, 440},   // MIDI 69, 원곡 114.72s
    {96874, 97025, 392},   // MIDI 67, 원곡 114.97s
    {97268, 97536, 349},   // MIDI 65, 원곡 115.37s
    {97628, 99718, 392},   // MIDI 67, 원곡 115.73s
    {100287, 100392, 262}, // MIDI 60, 원곡 118.39s
    {100449, 100531, 330}, // MIDI 64, 원곡 118.55s
    {100821, 101193, 349}, // MIDI 65, 원곡 118.92s
    {101274, 101495, 349}, // MIDI 65, 원곡 119.37s
    {102028, 102842, 262}, // MIDI 60, 원곡 120.13s
    {103689, 103851, 349}, // F4, 원곡 121.79~121.95초: 다음 G4까지 살짝 연장
    {103851, 103968, 392}, // MIDI 67, 원곡 121.95s
    {104083, 104502, 392}, // MIDI 67, 원곡 122.18s
    {104641, 104931, 262}, // MIDI 60, 원곡 122.74s
    {105128, 105245, 277}, // MIDI 61, 원곡 123.23s
    {105430, 105651, 277}, // MIDI 61, 원곡 123.53s
    {105964, 106139, 392}, // MIDI 67, 원곡 124.06s
    {106371, 106464, 415}, // MIDI 68, 원곡 124.47s
    {106475, 106626, 440}, // MIDI 69, 원곡 124.58s
    {106742, 106917, 392}, // MIDI 67, 원곡 124.84s
    {107137, 107776, 349}, // MIDI 65, 원곡 125.24s
    {108066, 108147, 349}, // MIDI 65, 원곡 126.17s
    {108275, 108588, 330}, // MIDI 64, 원곡 126.38s
    {108588, 109030, 349}, // MIDI 65, 원곡 126.69s
    {109030, 109169, 330}, // MIDI 64, 원곡 127.13s
    {109238, 109749, 262}, // MIDI 60, 원곡 127.34s
    {109830, 110086, 294}, // MIDI 62, 원곡 127.93s
    {110179, 110342, 440}, // MIDI 69, 원곡 128.28s
    {110539, 110667, 415}, // MIDI 68, 원곡 128.64s
    {110678, 111851, 440}, // MIDI 69, 원곡 128.78s
    {112396, 112559, 233}, // MIDI 58, 원곡 130.50s
    {112582, 112687, 262}, // MIDI 60, 원곡 130.68s
    {112942, 113082, 294}, // MIDI 62, 원곡 131.04s
    {113116, 113418, 262}, // MIDI 60, 원곡 131.22s
    {113534, 113755, 294}, // MIDI 62, 원곡 131.63s
    {113917, 114068, 349}, // MIDI 65, 원곡 132.02s
    {114231, 114974, 330}, // MIDI 64, 원곡 132.33s
    {115450, 115543, 330}, // MIDI 64, 원곡 133.55s
    {115543, 115833, 311}, // 임시 연결 후보 D#4: 비어 보이는 구간 보완, 청취 확인 필요
    {115833, 116483, 277}, // C#4, 원곡 133.93~134.52s: 같은 음의 검출 공백 병합
    {116587, 116715, 415}, // MIDI 68, 원곡 134.69s
    {116715, 116890, 440}, // MIDI 69, 원곡 134.81s
    {116959, 117145, 392}, // MIDI 67, 원곡 135.06s
    {117226, 117517, 349}, // MIDI 65, 원곡 135.33s
    {117864, 118051, 349}, // MIDI 65, 원곡 135.96s
    {118062, 118329, 330}, // MIDI 64, 원곡 136.16s
    {118875, 119095, 233}, // MIDI 58, 원곡 136.97s
    {119234, 119490, 220}, // MIDI 57, 원곡 137.33s
    {119490, 119711, 233}, // MIDI 58, 원곡 137.59s
    {119954, 120048, 262}, // MIDI 60, 원곡 138.05s
    {120430, 120663, 294}, // MIDI 62, 원곡 138.53s
    {120999, 121081, 440}, // MIDI 69, 원곡 139.10s
    {121208, 121406, 392}, // MIDI 67, 원곡 139.31s
    {121556, 121766, 349}, // MIDI 65, 원곡 139.66s
    {121766, 121893, 370}, // MIDI 66, 원곡 139.87s
    {121940, 123043, 392}, // MIDI 67, 원곡 140.04s
    {123310, 123461, 349}, // MIDI 65, 원곡 141.41s
    {123565, 124215, 349}, // MIDI 65, 원곡 141.66s
    {124401, 124587, 330}, // MIDI 64, 원곡 142.50s
    {124668, 127050, 349}, // MIDI 65, 원곡 142.77s
};

constexpr size_t MELODY_COUNT = sizeof(melody) / sizeof(melody[0]);

uint8_t buzzerPin = 23;
bool confirmationAccepted = false;
int currentNoteIndex = -1;
uint16_t currentFrequency = 0;
uint32_t elapsedBeforePause = 0;
unsigned long playbackStartedAt = 0;
unsigned long lastPlayerScreenDrawMs = 0;

// startSong()과 resumeSong()에서 사용하므로 미리 선언한다.
void updateSong();

void silenceBuzzer() {
    noTone(buzzerPin);
}

uint32_t getPlaybackElapsed() {
    if (!playing || paused) {
        return elapsedBeforePause;
    }

    return elapsedBeforePause + (millis() - playbackStartedAt);
}

void startSong() {
    silenceBuzzer();

    elapsedBeforePause = 0;
    playbackStartedAt = millis();
    currentNoteIndex = -1;
    currentFrequency = 0;
    lastPlayerScreenDrawMs = 0;

    playing = true;
    paused = false;

    updateSong();
    Serial.println(F("[LETTER] Vocal melody started"));
}

void pauseSong() {
    if (!playing || paused) return;

    elapsedBeforePause = getPlaybackElapsed();
    if (elapsedBeforePause > SONG_DURATION_MS) {
        elapsedBeforePause = SONG_DURATION_MS;
    }

    paused = true;
    currentNoteIndex = -1;
    currentFrequency = 0;
    silenceBuzzer();

    Serial.println(F("[LETTER] Pause"));
}

void resumeSong() {
    if (!playing || !paused) return;

    playbackStartedAt = millis();
    paused = false;
    currentNoteIndex = -1;
    currentFrequency = 0;

    updateSong();
    Serial.println(F("[LETTER] Resume"));
}

void updateSong() {
    if (!playing || paused) return;

    const uint32_t elapsed = getPlaybackElapsed();

    if (elapsed >= SONG_DURATION_MS) {
        playing = false;
        paused = false;
        elapsedBeforePause = SONG_DURATION_MS;
        currentNoteIndex = -1;
        currentFrequency = 0;
        silenceBuzzer();
        Serial.println(F("[LETTER] Finished"));
        return;
    }

    int targetNoteIndex = -1;

    // 현재 시간에 실제로 재생되어야 하는 음표를 찾는다.
    for (size_t i = 0; i < MELODY_COUNT; ++i) {
        if (elapsed >= melody[i].startMs && elapsed < melody[i].endMs) {
            targetNoteIndex = static_cast<int>(i);
            break;
        }

        if (elapsed < melody[i].startMs) {
            break;
        }
    }

    // 음표 사이의 짧은 공백을 연결한다.
    // 같은 음은 최대 150ms, 다른 음은 최대 120ms까지 이전 음을 유지한다.
    if (targetNoteIndex < 0) {
        for (size_t i = 0; i + 1 < MELODY_COUNT; ++i) {
            const LetterNote& current = melody[i];
            const LetterNote& next = melody[i + 1];

            // 겹치는 음표 구간은 공백 연결 대상으로 취급하지 않는다.
            if (next.startMs < current.endMs) {
                continue;
            }

            if (elapsed >= current.endMs && elapsed < next.startMs) {
                const uint32_t gap = next.startMs - current.endMs;

                uint32_t allowedGap =
                    (current.frequency == next.frequency)
                    ? SAME_NOTE_BRIDGE_MS
                    : OTHER_NOTE_BRIDGE_MS;

                // 곡 중간 직전 구간의 짧은 분절을 완화한다.
                if (
                    elapsed >= MID_SECTION_START_MS &&
                    elapsed < MID_SECTION_END_MS &&
                    current.frequency != next.frequency
                ) {
                    allowedGap = MID_SECTION_BRIDGE_MS;
                }

                // 원곡 39.00~39.65초 구간:
                // G3(39.00~39.24)와 F3(39.38~39.61) 사이의
                // 약 139ms 공백을 연결해 불필요한 툭 끊김을 줄인다.
                // 상대 재생 시간은 원곡 시간에서 18.10초를 뺀 값이다.
                if (
                    elapsed >= 20898 &&
                    elapsed < 21548 &&
                    current.frequency != next.frequency
                ) {
                    allowedGap = 150;
                }

                // 플레이어 경과 약 1분35초(95초): A3→A#3 사이의 127ms 공백만 연결한다.
                // 이후 A#3→D4의 긴 공백은 실제 쉼표일 수 있어 보존한다.
                if (
                    elapsed >= 94800 &&
                    elapsed < 95300 &&
                    current.frequency == 220 &&
                    next.frequency == 233
                ) {
                    allowedGap = 140;
                }

                // 플레이어 경과 16~17초 구간:
                // 원곡 33.85초 A3와 34.10초 A#3 사이의 약 128ms를 연결한다.
                if (
                    elapsed >= EARLY_REVIEW_START_MS &&
                    elapsed < EARLY_REVIEW_END_MS &&
                    current.frequency != next.frequency
                ) {
                    allowedGap = EARLY_REVIEW_BRIDGE_MS;
                }

                // 플레이어 경과 41~43초 구간:
                // 약 128ms / 185ms의 짧은 검출 공백을 연결한다.
                // 417ms 공백은 보컬의 실제 쉼표일 수 있어 그대로 둔다.
                if (
                    elapsed >= LATER_REVIEW_START_MS &&
                    elapsed < LATER_REVIEW_END_MS &&
                    current.frequency != next.frequency
                ) {
                    allowedGap = LATER_REVIEW_BRIDGE_MS;
                }

                // 플레이어 경과 28~29초: 반복 G3 사이의 짧은 끊김과
                // G3에서 다음 A3로 넘어가기 전 공백을 테스트용으로 연결한다.
                if (
                    elapsed >= PLAYER_28_SECTION_START_MS &&
                    elapsed < PLAYER_28_SECTION_END_MS
                ) {
                    allowedGap = PLAYER_28_SECTION_BRIDGE_MS;
                }

                // 플레이어 경과 48~49초: F3 다음 G#3까지의 약 940ms 공백은
                // 실제 쉼표일 수 있고 F3가 길게 끌리므로 연결하지 않는다.
                if (
                    elapsed >= PLAYER_48_SECTION_START_MS &&
                    elapsed < PLAYER_48_SECTION_END_MS
                ) {
                    allowedGap = PLAYER_48_SECTION_BRIDGE_MS;
                }

                // 플레이어 경과 약 24.6초: G3(짧은 음)에서 A3로 넘어가는
                // 약 232ms 공백만 연결해 멜로디가 툭 끊기는 느낌을 줄인다.
                if (
                    elapsed >= PLAYER_24_G3_A3_GAP_START_MS &&
                    elapsed < PLAYER_24_G3_A3_GAP_END_MS &&
                    current.frequency == 196 &&
                    next.frequency == 220
                ) {
                    allowedGap = PLAYER_24_G3_A3_BRIDGE_MS;
                }

                // 플레이어 경과 17~18초: G3/F3/E3 진행 중
                // 약 244ms와 290ms의 짧은 검출 공백을 해당 구간에서만 연결한다.
                if (
                    elapsed >= PLAYER_17_SECTION_START_MS &&
                    elapsed < PLAYER_17_SECTION_END_MS
                ) {
                    allowedGap = PLAYER_17_SECTION_BRIDGE_MS;
                }

                // 플레이어 경과 40~41초: 보충한 A3→G3→F3 하행 음형까지
                // C4→A3의 짧은 경계만 연결한다.
                if (
                    elapsed >= PLAYER_40_SECTION_START_MS &&
                    elapsed < PLAYER_40_SECTION_END_MS
                ) {
                    allowedGap = PLAYER_40_SECTION_BRIDGE_MS;
                }

                // 플레이어 경과 46.95~48.15초: 같은 F3 검출 조각 사이의
                // 최대 650ms 공백을 연결해 중간의 툭 끊김을 줄인다.
                if (
                    elapsed >= PLAYER_47_SECTION_START_MS &&
                    elapsed < PLAYER_47_SECTION_END_MS &&
                    current.frequency == 175 &&
                    next.frequency == 175
                ) {
                    allowedGap = PLAYER_47_SAME_NOTE_BRIDGE_MS;
                }

                // 플레이어 경과 약 65.3~66.2초: C4에서 복원된 저음 E3로
                // 넘어가는 짧은 공백만 연결한다.
                if (
                    elapsed >= PLAYER_65_SECTION_START_MS &&
                    elapsed < PLAYER_65_SECTION_END_MS
                ) {
                    allowedGap = PLAYER_65_SECTION_BRIDGE_MS;
                }

                // 플레이어 경과 1:09~1:10: A#3/A3 반복 진행의 공백을
                // 최대 380ms까지 연결해 음이 툭툭 끊기는 느낌을 줄인다.
                if (
                    elapsed >= PLAYER_69_SECTION_START_MS &&
                    elapsed < PLAYER_69_SECTION_END_MS
                ) {
                    allowedGap = PLAYER_69_SECTION_BRIDGE_MS;
                }

                // 플레이어 경과 1:45 부근: C4→C#4 전환과 반복 C#4 사이를
                // 최대 220ms 연결한다.
                if (
                    elapsed >= PLAYER_105_SECTION_START_MS &&
                    elapsed < PLAYER_105_SECTION_END_MS
                ) {
                    allowedGap = PLAYER_105_SECTION_BRIDGE_MS;
                }

                // 47~48초 F3 반복 구간은 615ms 전체를 연결하면 너무 길게 들린다.
                // 첫 F3의 끝에서 최대 350ms까지만 유지한 뒤 남은 공백은 쉼표로 둔다.
                const bool partialBridge47 =
                    elapsed >= PLAYER_47_SECTION_START_MS &&
                    elapsed < PLAYER_47_SECTION_END_MS &&
                    current.frequency == 175 &&
                    next.frequency == 175 &&
                    gap > PLAYER_47_SAME_NOTE_BRIDGE_MS &&
                    elapsed < current.endMs + PLAYER_47_PARTIAL_EXTENSION_MS;

                if (gap <= allowedGap || partialBridge47) {
                    targetNoteIndex = static_cast<int>(i);
                }
                break;
            }

            if (elapsed < current.endMs) {
                break;
            }
        }
    }

    // 음표 인덱스가 바뀌어도 주파수가 같으면 tone()을 다시 호출하지 않는다.
    // 같은 음이 여러 조각으로 검출된 경우 재시작 클릭/끊김을 줄인다.
    if (targetNoteIndex != currentNoteIndex) {
        currentNoteIndex = targetNoteIndex;

        if (currentNoteIndex >= 0) {
            const uint16_t nextFrequency = melody[currentNoteIndex].frequency;

            if (nextFrequency != currentFrequency) {
                tone(buzzerPin, nextFrequency);
                currentFrequency = nextFrequency;
            }
        } else {
            if (currentFrequency != 0) {
                silenceBuzzer();
                currentFrequency = 0;
            }
        }
    }
}

} // namespace

void initLetterScreen(
    uint8_t sdaPin,
    uint8_t sclPin,
    uint8_t selectedBuzzerPin
) {
    buzzerPin = selectedBuzzerPin;
    pinMode(buzzerPin, OUTPUT);
    silenceBuzzer();

    Wire.begin(sdaPin, sclPin);
    oledReady = display.begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDRESS);

    if (!oledReady) {
        Serial.println(F("[LETTER] OLED initialization failed"));
    }

    elapsedBeforePause = 0;
    playbackStartedAt = 0;
    currentNoteIndex = -1;
    currentFrequency = 0;
    playing = false;
    paused = false;
    confirmationAccepted = false;
    lastPlayerScreenDrawMs = 0;

    // Entering LETTER only shows the safety prompt; audio does not start yet.
    drawLetterWarningScreen();
    Serial.println(F("[LETTER] Safety confirmation screen ready"));
}

void handleLetterButtons(bool sw1, bool sw2) {
    // SW1 is handled in main.cpp so the screen manager can return to HOME.
    (void)sw1;

    // SW2 means "없어요": confirm that nobody is nearby and start the melody.
    if (sw2 && !confirmationAccepted) {
        confirmationAccepted = true;
        startSong();
        Serial.println(F("[LETTER] Confirmed: nobody nearby; playback started"));
    }
}

void stepLetterScreen() {
    // 안내 화면은 정지 상태로 두고, SW2 확인 후에만 음악과 백구 애니메이션을 실행한다.
    updateSong();

    if (!confirmationAccepted) return;

    const unsigned long now = millis();
    if (lastPlayerScreenDrawMs == 0 ||
        now - lastPlayerScreenDrawMs >= PLAYER_SCREEN_REFRESH_MS) {
        lastPlayerScreenDrawMs = now;
        drawLetterPlaybackScreen();
    }
}

void exitLetterScreen() {
    silenceBuzzer();

    playing = false;
    paused = false;
    currentNoteIndex = -1;
    currentFrequency = 0;
    elapsedBeforePause = 0;
    confirmationAccepted = false;
    lastPlayerScreenDrawMs = 0;

    if (oledReady) {
        display.clearDisplay();
        display.display();
    }

    Serial.println(F("[LETTER] Stopped"));
}
