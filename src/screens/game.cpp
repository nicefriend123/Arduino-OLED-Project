#include "game.h"

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

namespace {
constexpr int SCREEN_WIDTH = 128;
constexpr int SCREEN_HEIGHT = 64;
constexpr int OLED_RESET = -1;
constexpr uint8_t SCREEN_ADDRESS = 0x3C;

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);
bool oledReady = false;

enum class GamePage : uint8_t {
    GAME_MENU,
    ROULETTE,
    DICE,
    CHOICE_MENU,
    CHOICE
};

enum class RouletteState : uint8_t {
    READY,
    SPINNING,
    RESULT
};

enum class DiceState : uint8_t {
    READY,
    ROLLING,
    RESULT
};

enum class ChoiceState : uint8_t {
    READY,
    DECIDING,
    RESULT
};

GamePage page = GamePage::GAME_MENU;
int gameMenuIndex = 0;
int choiceMenuIndex = 0;

const char *gameMenuItems[] = {
    "ROULETTE",
    "DICE",
    "CHOICE",
    "BACK"
};

const char *choiceMenuItems[] = {
    "DO IT?",
    "GO?",
    "BUY IT?",
    "BACK"
};

struct FoodCategory {
    const char *name;
    const char *items[5];
    uint8_t count;
};

const FoodCategory categories[] = {
    {"RICE", {"RICE BOWL", "FRIED RICE", "BIBIMBAP", "GIMBAP", "RICE SOUP"}, 5},
    {"NOODLES", {"PASTA", "RAMEN", "COLD NOODLES", "NOODLE SOUP", "UDON"}, 5},
    {"SOUP", {"STEW", "HOT POT", "CASSEROLE", "SOUP", "BEEF SOUP"}, 5},
    {"MEAT/SEA", {"GRILLED", "STEAMED", "BRAISED", "FRIED", "SASHIMI"}, 5},
    {"QUICK BITES", {"TTEOKBOKKI", "SOONDAE", "FRIED BITES", "SANDWICH", "BURGER"}, 5},
    {"WILDCARD", {"PIZZA", "CHICKEN", "SUSHI", "TACOS", "SALAD"}, 5}
};

constexpr uint8_t CATEGORY_COUNT = sizeof(categories) / sizeof(categories[0]);

RouletteState rouletteState = RouletteState::READY;
int rouletteDisplayCategory = 0;
int rouletteResultCategory = 0;
int rouletteResultItem = 0;
unsigned long rouletteStartedMs = 0;
unsigned long rouletteLastTickMs = 0;
unsigned long rouletteTickIntervalMs = 65;

DiceState diceState = DiceState::READY;
int diceFace = 1;
int diceAccelerations = 0;
unsigned long diceLastTickMs = 0;
unsigned long diceResultAtMs = 0;
unsigned long diceTickIntervalMs = 220;

ChoiceState choiceState = ChoiceState::READY;
int choiceType = 0;
bool choicePreviewYes = true;
bool choiceResultYes = false;
unsigned long choiceStartedMs = 0;
unsigned long choiceLastFlipMs = 0;

void drawCentered(const char *text, int y, uint8_t size = 1) {
    display.setTextSize(size);
    int16_t x1, y1;
    uint16_t w, h;
    display.getTextBounds(text, 0, 0, &x1, &y1, &w, &h);
    int x = (SCREEN_WIDTH - (int)w) / 2;
    if (x < 0) x = 0;
    display.setCursor(x, y);
    display.print(text);
}

void drawHeader(const char *title) {
    display.setTextSize(1);
    display.setCursor(0, 0);
    display.print(title);
    display.drawLine(0, 10, 127, 10, SSD1306_WHITE);
}

void drawFooter(const char *text) {
    display.drawLine(0, 53, 127, 53, SSD1306_WHITE);
    drawCentered(text, 56, 1);
}

void resetRoulette() {
    rouletteState = RouletteState::READY;
    rouletteDisplayCategory = 0;
    rouletteResultCategory = 0;
    rouletteResultItem = 0;
    rouletteStartedMs = 0;
    rouletteLastTickMs = 0;
    rouletteTickIntervalMs = 65;
}

void resetDice() {
    diceState = DiceState::READY;
    diceFace = 1;
    diceAccelerations = 0;
    diceLastTickMs = 0;
    diceResultAtMs = 0;
    diceTickIntervalMs = 220;
}

void resetChoice() {
    choiceState = ChoiceState::READY;
    choicePreviewYes = true;
    choiceResultYes = false;
    choiceStartedMs = 0;
    choiceLastFlipMs = 0;
}

void startRoulette() {
    rouletteState = RouletteState::SPINNING;
    rouletteStartedMs = millis();
    rouletteLastTickMs = rouletteStartedMs;
    rouletteTickIntervalMs = 65;
    rouletteDisplayCategory = random(CATEGORY_COUNT);
}

void updateRoulette() {
    if (rouletteState != RouletteState::SPINNING) return;

    const unsigned long now = millis();
    const unsigned long elapsed = now - rouletteStartedMs;

    if (now - rouletteLastTickMs >= rouletteTickIntervalMs) {
        rouletteLastTickMs = now;
        rouletteDisplayCategory = (rouletteDisplayCategory + 1) % CATEGORY_COUNT;

        if (rouletteTickIntervalMs < 260) {
            rouletteTickIntervalMs += 9;
        }
    }

    if (elapsed >= 2800) {
        rouletteResultCategory = rouletteDisplayCategory;
        rouletteResultItem = random(categories[rouletteResultCategory].count);
        rouletteState = RouletteState::RESULT;
    }
}

void startDice() {
    diceState = DiceState::ROLLING;
    diceAccelerations = 0;
    diceFace = random(1, 7);
    diceTickIntervalMs = 220;
    diceLastTickMs = millis();
    diceResultAtMs = 0;
}

void accelerateDice() {
    if (diceState != DiceState::ROLLING || diceAccelerations >= 5) return;

    diceAccelerations++;
    // Five button presses progressively shorten the roll interval.
    diceTickIntervalMs = 220 - (diceAccelerations * 34);
    if (diceAccelerations == 5) {
        diceResultAtMs = millis() + 1000;
    }
}

void updateDice() {
    if (diceState != DiceState::ROLLING) return;

    const unsigned long now = millis();

    if (now - diceLastTickMs >= diceTickIntervalMs) {
        diceLastTickMs = now;
        diceFace = random(1, 7);
    }

    if (diceAccelerations >= 5 && now >= diceResultAtMs) {
        diceFace = random(1, 7);
        diceState = DiceState::RESULT;
    }
}

void startChoice() {
    choiceState = ChoiceState::DECIDING;
    choiceStartedMs = millis();
    choiceLastFlipMs = choiceStartedMs;
    choicePreviewYes = random(0, 2) == 1;
}

void updateChoice() {
    if (choiceState != ChoiceState::DECIDING) return;

    const unsigned long now = millis();

    if (now - choiceLastFlipMs >= 110) {
        choiceLastFlipMs = now;
        choicePreviewYes = !choicePreviewYes;
    }

    if (now - choiceStartedMs >= 3000) {
        choiceResultYes = random(0, 2) == 1;
        choiceState = ChoiceState::RESULT;
    }
}

void drawGameMenu() {
    drawHeader("MINI GAMES");
    for (int i = 0; i < 4; ++i) {
        const int y = 15 + (i * 9);
        if (i == gameMenuIndex) {
            display.fillRect(8, y - 1, 112, 9, SSD1306_WHITE);
            display.setTextColor(SSD1306_BLACK);
        } else {
            display.setTextColor(SSD1306_WHITE);
        }
        display.setCursor(15, y);
        display.print(gameMenuItems[i]);
    }
    display.setTextColor(SSD1306_WHITE);
    drawFooter("SW1/3 MOVE  SW2 SELECT");
}

void drawRoulette() {
    drawHeader("FOOD ROULETTE");

    if (rouletteState == RouletteState::READY) {
        drawCentered("PICK A FOOD", 22, 1);
        drawCentered("CATEGORY", 34, 2);
        drawFooter("PRESS ANY BUTTON");
    } else if (rouletteState == RouletteState::SPINNING) {
        drawCentered("CHOOSING CATEGORY", 17, 1);
        drawCentered(categories[rouletteDisplayCategory].name, 29, 2);
        drawFooter("PLEASE WAIT...");
    } else {
        drawCentered("TODAY'S MENU", 14, 1);
        drawCentered(categories[rouletteResultCategory].name, 25, 1);
        drawCentered(categories[rouletteResultCategory].items[rouletteResultItem], 36, 2);
        drawFooter("SW2: GAME MENU");
    }
}

void drawDice() {
    drawHeader("DICE");

    if (diceState == DiceState::READY) {
        drawCentered("ROLL THE DICE", 22, 1);
        drawCentered("1 - 6", 34, 2);
        drawFooter("PRESS ANY BUTTON");
        return;
    }

    if (diceState == DiceState::ROLLING) {
        char progress[24];
        snprintf(progress, sizeof(progress), "BOOST %d / 5", diceAccelerations);
        drawCentered(progress, 14, 1);
        drawCentered("ROLLING", 24, 1);
        char face[2] = {(char)('0' + diceFace), '\0'};
        drawCentered(face, 32, 3);
        drawFooter(diceAccelerations < 5 ? "TAP TO SPEED UP" : "FINAL COUNTDOWN");
    } else {
        drawCentered("RESULT", 16, 1);
        char face[2] = {(char)('0' + diceFace), '\0'};
        drawCentered(face, 25, 3);
        drawFooter("SW2: GAME MENU");
    }
}

void drawChoiceMenu() {
    drawHeader("MAKE A CHOICE");
    for (int i = 0; i < 4; ++i) {
        const int y = 15 + (i * 9);
        if (i == choiceMenuIndex) {
            display.fillRect(8, y - 1, 112, 9, SSD1306_WHITE);
            display.setTextColor(SSD1306_BLACK);
        } else {
            display.setTextColor(SSD1306_WHITE);
        }
        display.setCursor(15, y);
        display.print(choiceMenuItems[i]);
    }
    display.setTextColor(SSD1306_WHITE);
    drawFooter("SW1/3 MOVE  SW2 SELECT");
}

void drawChoice() {
    drawHeader("YES OR NO?");

    if (choiceState == ChoiceState::READY) {
        const char *question = choiceMenuItems[choiceType];
        drawCentered(question, 20, 2);
        drawCentered("YES / NO", 36, 1);
        drawFooter("PRESS ANY BUTTON");
    } else if (choiceState == ChoiceState::DECIDING) {
        drawCentered(choiceMenuItems[choiceType], 14, 1);
        drawCentered(choicePreviewYes ? "YES" : "NO", 25, 3);
        drawFooter("DECIDING...");
    } else {
        drawCentered("FINAL ANSWER", 14, 1);
        drawCentered(choiceResultYes ? "YES!" : "NO!", 24, 3);
        drawFooter("SW2: GAME MENU");
    }
}
} // namespace

void initGameScreen(uint8_t sdaPin, uint8_t sclPin) {
    Wire.begin(sdaPin, sclPin);

    if (!display.begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDRESS)) {
        Serial.println("[GAME] OLED initialization failed");
        oledReady = false;
        return;
    }

    oledReady = true;
    randomSeed((uint32_t)micros());
    page = GamePage::GAME_MENU;
    gameMenuIndex = 0;
    choiceMenuIndex = 0;
    resetRoulette();
    resetDice();
    resetChoice();
    display.clearDisplay();
    display.display();
    Serial.println("[GAME] Ready");
}

void exitGameScreen() {
    page = GamePage::GAME_MENU;
    resetRoulette();
    resetDice();
    resetChoice();
}

bool handleGameButtons(bool sw1, bool sw2, bool sw3) {
    const bool any = sw1 || sw2 || sw3;
    if (!any) return false;

    if (page == GamePage::GAME_MENU) {
        if (sw1) gameMenuIndex = (gameMenuIndex + 3) % 4;
        if (sw3) gameMenuIndex = (gameMenuIndex + 1) % 4;

        if (sw2) {
            switch (gameMenuIndex) {
                case 0:
                    page = GamePage::ROULETTE;
                    resetRoulette();
                    break;
                case 1:
                    page = GamePage::DICE;
                    resetDice();
                    break;
                case 2:
                    page = GamePage::CHOICE_MENU;
                    choiceMenuIndex = 0;
                    break;
                case 3:
                    return true;
            }
        }
        return false;
    }

    if (page == GamePage::ROULETTE) {
        if (rouletteState == RouletteState::READY) {
            startRoulette();
        } else if (rouletteState == RouletteState::RESULT && sw2) {
            page = GamePage::GAME_MENU;
        }
        return false;
    }

    if (page == GamePage::DICE) {
        if (diceState == DiceState::READY) {
            startDice();
        } else if (diceState == DiceState::ROLLING) {
            // Any button press during the roll adds one acceleration.
            accelerateDice();
        } else if (diceState == DiceState::RESULT && sw2) {
            page = GamePage::GAME_MENU;
        }
        return false;
    }

    if (page == GamePage::CHOICE_MENU) {
        if (sw1) choiceMenuIndex = (choiceMenuIndex + 3) % 4;
        if (sw3) choiceMenuIndex = (choiceMenuIndex + 1) % 4;

        if (sw2) {
            if (choiceMenuIndex == 3) {
                page = GamePage::GAME_MENU;
            } else {
                choiceType = choiceMenuIndex;
                resetChoice();
                page = GamePage::CHOICE;
            }
        }
        return false;
    }

    if (page == GamePage::CHOICE) {
        if (choiceState == ChoiceState::READY) {
            startChoice();
        } else if (choiceState == ChoiceState::RESULT && sw2) {
            page = GamePage::CHOICE_MENU;
        }
        return false;
    }

    return false;
}

void stepGameScreen() {
    if (!oledReady) return;

    updateRoulette();
    updateDice();
    updateChoice();

    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);

    switch (page) {
        case GamePage::GAME_MENU:
            drawGameMenu();
            break;
        case GamePage::ROULETTE:
            drawRoulette();
            break;
        case GamePage::DICE:
            drawDice();
            break;
        case GamePage::CHOICE_MENU:
            drawChoiceMenu();
            break;
        case GamePage::CHOICE:
            drawChoice();
            break;
    }

    display.display();
}
