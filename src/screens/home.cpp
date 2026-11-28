#include "home.h"
#include "../animations/snot_animation.h"
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <stdio.h>
#include <string.h>

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
#define SCREEN_ADDRESS 0x3C

static Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);
static bool oledReady = false;
static int currentFrame = 0;

static bool homeAnimationEnabled = true;
static unsigned long lastHomeFrameMs = 0;
static int homeFrame = 0;
static unsigned long homeClockBaseMs = 0;
static unsigned long homeLastClockMs = 0;
static int homeYear = 2026;
static int homeMonth = 1;
static int homeDay = 1;
static int homeHour = 0;
static int homeMinute = 0;
static int homeSecond = 0;
static bool homeClockInitialized = false;

static int monthFromText(const char *month)
{
    const char *names[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    for (int i = 0; i < 12; ++i)
    {
        if (strncmp(month, names[i], 3) == 0)
            return i + 1;
    }
    return 1;
}

static bool isLeapYear(int year)
{
    return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}

static int daysInMonth(int year, int month)
{
    static const uint8_t days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month == 2 && isLeapYear(year))
        return 29;
    return days[month - 1];
}

static void initializeBuildClock()
{
    char monthText[4] = {0};
    int day = 1, year = 2026, hour = 0, minute = 0, second = 0;
    sscanf(__DATE__, "%3s %d %d", monthText, &day, &year);
    sscanf(__TIME__, "%d:%d:%d", &hour, &minute, &second);

    homeYear = year;
    homeMonth = monthFromText(monthText);
    homeDay = day;
    homeHour = hour;
    homeMinute = minute;
    homeSecond = second;
    homeClockBaseMs = millis();
    homeLastClockMs = homeClockBaseMs;
    homeClockInitialized = true;
}

static void updateHomeClock()
{
    if (!homeClockInitialized)
        initializeBuildClock();

    const unsigned long now = millis();
    const unsigned long elapsed = now - homeLastClockMs;
    if (elapsed < 1000)
        return;

    const unsigned long elapsedSeconds = elapsed / 1000;
    homeLastClockMs += elapsedSeconds * 1000;

    unsigned long totalSeconds = (unsigned long)homeSecond + elapsedSeconds;
    homeSecond = totalSeconds % 60;
    unsigned long totalMinutes = (unsigned long)homeMinute + totalSeconds / 60;
    homeMinute = totalMinutes % 60;
    unsigned long totalHours = (unsigned long)homeHour + totalMinutes / 60;
    homeHour = totalHours % 24;
    unsigned long addedDays = totalHours / 24;

    while (addedDays > 0)
    {
        const int remaining = daysInMonth(homeYear, homeMonth) - homeDay;
        if (addedDays <= (unsigned long)remaining)
        {
            homeDay += addedDays;
            addedDays = 0;
        }
        else
        {
            addedDays -= (unsigned long)(remaining + 1);
            homeDay = 1;
            homeMonth++;
            if (homeMonth > 12)
            {
                homeMonth = 1;
                homeYear++;
            }
        }
    }
}

void initHomeScreen(uint8_t sdaPin, uint8_t sclPin)
{
    Wire.begin(sdaPin, sclPin);

    if (!display.begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDRESS))
    {
        Serial.println("SSD1306 OLED initialization failed");
        oledReady = false;
        return;
    }

    oledReady = true;
    display.clearDisplay();
    display.display();
    initializeBuildClock();
    Serial.println("OLED ready");
}

void resetHomeScreen()
{
    homeFrame = 0;
    lastHomeFrameMs = 0;
    homeAnimationEnabled = true;
    if (!homeClockInitialized)
        initializeBuildClock();
}

void toggleHomeAnimation()
{
    homeAnimationEnabled = !homeAnimationEnabled;
}

bool isHomeAnimationEnabled()
{
    return homeAnimationEnabled;
}

void stepHomeScreen()
{
    if (!oledReady)
        return;

    updateHomeClock();
    const unsigned long now = millis();
    if (homeAnimationEnabled && (now - lastHomeFrameMs >= SnotAnimation::frameDelay(homeFrame)))
    {
        lastHomeFrameMs = now;
        homeFrame = (homeFrame + 1) % SnotAnimation::frameCount();
    }

    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);

    display.setTextSize(1);
    display.setCursor(2, 1);
    display.printf("%04d.%02d.%02d", homeYear, homeMonth, homeDay);

    display.setCursor(80, 1);
    if (homeClockInitialized)
    {
        if (homeHour < 10)
            display.print('0');
        display.print(homeHour);
        display.print(':');
        if (homeMinute < 10)
            display.print('0');
        display.print(homeMinute);
        display.print(':');
        if (homeSecond < 10)
            display.print('0');
        display.print(homeSecond);
    }

    SnotAnimation::drawFrame(display, homeFrame, 41, 10, 46, 41);

    // Three physical buttons: SW1 / SW2 / SW3
    const int boxY = 53;
    const int boxH = 11;
    const int boxW = 42;
    const char *labels[3] = {"TIMER", "LETTER", "GAME"};

    for (int i = 0; i < 3; ++i)
    {
        const int x = i * 43;
        display.drawRect(x, boxY, boxW, boxH, SSD1306_WHITE);
        display.setTextSize(1);

        const int textWidth = (int)strlen(labels[i]) * 6;
        const int textX = x + (boxW - textWidth) / 2;

        display.setCursor(textX, boxY + 2);
        display.print(labels[i]);
    }

    if (!homeAnimationEnabled)
    {
        display.fillRect(105, 10, 21, 9, SSD1306_BLACK);
        display.drawRect(105, 10, 21, 9, SSD1306_WHITE);
        display.setTextSize(1);
        display.setCursor(107, 11);
        display.print("PAU");
    }

    display.display();
}
