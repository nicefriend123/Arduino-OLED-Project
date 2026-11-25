#include "info.h"
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <BluetoothSerial.h>
#include <pgmspace.h>

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
#define SCREEN_ADDRESS 0x3C

#define VOLTAGE_DIVIDER_RATIO 2.0f
#define LI_ION_EMPTY_V 3.30f
#define LI_ION_FULL_V  4.20f

static Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);
static BluetoothSerial SerialBT;

static uint8_t batteryPin = 34;
static bool oledReady = false;
static bool needsRedraw = true;
static bool prevBtConnected = false;
static unsigned long lastBatSampleMs = 0;
static String btBuffer = "";

static const unsigned char icon_sun_24x24[] PROGMEM = {
  0x00, 0x18, 0x00, 0x00, 0x18, 0x00, 0x04, 0x18, 0x20, 0x02, 0x00, 0x40,
  0x01, 0x3c, 0x80, 0x00, 0x7e, 0x00, 0x00, 0xff, 0x00, 0x00, 0xff, 0x00,
  0x01, 0xff, 0x80, 0x7f, 0xff, 0xfe, 0x7f, 0xff, 0xfe, 0x01, 0xff, 0x80,
  0x00, 0xff, 0x00, 0x00, 0xff, 0x00, 0x00, 0x7e, 0x00, 0x01, 0x3c, 0x80,
  0x02, 0x00, 0x40, 0x04, 0x18, 0x20, 0x00, 0x18, 0x00, 0x00, 0x18, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
};

static const unsigned char icon_cloud_24x24[] PROGMEM = {
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x3e, 0x00, 0x00, 0x7f, 0x00, 0x01, 0xff, 0x80,
  0x03, 0xff, 0xc0, 0x07, 0xff, 0xe0, 0x1f, 0xff, 0xf8, 0x3f, 0xff, 0xfc,
  0x7f, 0xff, 0xfe, 0x7f, 0xff, 0xfe, 0x7f, 0xff, 0xfe, 0x7f, 0xff, 0xfe,
  0x3f, 0xff, 0xfc, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
};

static const unsigned char icon_rain_24x24[] PROGMEM = {
  0x00, 0x3e, 0x00, 0x00, 0x7f, 0x00, 0x01, 0xff, 0x80, 0x03, 0xff, 0xc0,
  0x07, 0xff, 0xe0, 0x1f, 0xff, 0xf8, 0x3f, 0xff, 0xfc, 0x7f, 0xff, 0xfe,
  0x7f, 0xff, 0xfe, 0x7f, 0xff, 0xfe, 0x3f, 0xff, 0xfc, 0x00, 0x00, 0x00,
  0x09, 0x24, 0x90, 0x12, 0x49, 0x20, 0x24, 0x92, 0x40, 0x09, 0x24, 0x90,
  0x12, 0x49, 0x20, 0x24, 0x92, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
};

struct InfoData {
  String dateStr = "26-11-25";
  String timeStr = "00:00";
  WeatherType weather = WX_SUN;
  int tempC = 0;
  float batteryVolt = 3.70f;
  int batteryPct = 50;
  bool btConnected = false;
};

static InfoData info;

static int readLithiumPercent(float volt) {
  float pct = ((volt - LI_ION_EMPTY_V) / (LI_ION_FULL_V - LI_ION_EMPTY_V)) * 100.0f;
  if (pct < 0.0f) pct = 0.0f;
  if (pct > 100.0f) pct = 100.0f;
  return (int)(pct + 0.5f);
}

static void sampleLithiumBattery() {
  uint32_t mv = analogReadMilliVolts(batteryPin);
  float pinVolt = mv / 1000.0f;
  info.batteryVolt = pinVolt * VOLTAGE_DIVIDER_RATIO;
  info.batteryPct = readLithiumPercent(info.batteryVolt);
}

static void parseBluetoothLine(String line) {
  line.trim();
  if (line.length() == 0) return;

  Serial.print("[BT 수신] ");
  Serial.println(line);

  int pDt = line.indexOf("DT=");
  int pWx = line.indexOf("WX=");
  int pTp = line.indexOf("TEMP=");

  if (pDt != -1) {
    int endDt = line.indexOf(';', pDt);
    String dt = (endDt == -1) ? line.substring(pDt + 3) : line.substring(pDt + 3, endDt);
    dt.trim();
    int sp = dt.indexOf(' ');
    if (sp != -1) {
      info.dateStr = dt.substring(0, sp);
      info.timeStr = dt.substring(sp + 1);
    } else {
      info.timeStr = dt;
    }
  }

  if (pWx != -1) {
    int endWx = line.indexOf(';', pWx);
    String wx = (endWx == -1) ? line.substring(pWx + 3) : line.substring(pWx + 3, endWx);
    wx.trim();
    wx.toUpperCase();
    if (wx == "SUN") info.weather = WX_SUN;
    else if (wx == "CLD" || wx == "CLOUD") info.weather = WX_CLOUD;
    else if (wx == "RAIN") info.weather = WX_RAIN;
  }

  if (pTp != -1) {
    int endTp = line.indexOf(';', pTp);
    String tp = (endTp == -1) ? line.substring(pTp + 5) : line.substring(pTp + 5, endTp);
    tp.trim();
    info.tempC = tp.toInt();
  }

  needsRedraw = true;
}

static void pollBluetooth() {
  info.btConnected = SerialBT.hasClient();
  if (info.btConnected != prevBtConnected) {
    prevBtConnected = info.btConnected;
    Serial.println(info.btConnected ? "[BT 상태] 클라이언트 연결됨" : "[BT 상태] 클라이언트 연결 해제됨");
    needsRedraw = true;
  }

  while (SerialBT.available()) {
    char c = (char)SerialBT.read();
    if (c == '\n') {
      parseBluetoothLine(btBuffer);
      btBuffer = "";
    } else if (c != '\r') {
      btBuffer += c;
    }
  }
}

static const char* weatherLabel(WeatherType w) {
  switch (w) {
    case WX_CLOUD: return "CLOUD";
    case WX_RAIN:  return "RAIN";
    case WX_SUN:
    default:       return "SUN";
  }
}

static const unsigned char* weatherIcon(WeatherType w) {
  switch (w) {
    case WX_CLOUD: return icon_cloud_24x24;
    case WX_RAIN:  return icon_rain_24x24;
    case WX_SUN:
    default:       return icon_sun_24x24;
  }
}

static void drawBatteryWidget(int x, int y, int pct) {
  display.drawRect(x, y, 18, 10, SSD1306_WHITE);
  display.fillRect(x + 18, y + 3, 2, 4, SSD1306_WHITE);

  int fillW = (pct * 14) / 100;
  if (fillW < 0) fillW = 0;
  if (fillW > 14) fillW = 14;
  if (fillW > 0) {
    display.fillRect(x + 2, y + 2, fillW, 6, SSD1306_WHITE);
  }
}

static void drawDashboard() {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);

  display.setCursor(0, 2);
  display.print(info.dateStr);

  drawBatteryWidget(82, 0, info.batteryPct);
  display.setCursor(104, 2);
  display.print(info.batteryPct);
  display.print("%");

  display.drawFastHLine(0, 12, 128, SSD1306_WHITE);

  display.drawBitmap(4, 22, weatherIcon(info.weather), 24, 24, SSD1306_WHITE);

  display.setTextSize(2);
  display.setCursor(36, 17);
  display.print(info.timeStr);

  display.setTextSize(1);
  display.setCursor(36, 38);
  display.print(info.tempC);
  display.print("C  ");
  display.print(weatherLabel(info.weather));

  display.drawFastHLine(0, 52, 128, SSD1306_WHITE);
  display.setCursor(0, 55);
  display.print("Li:");
  display.print(info.batteryVolt, 2);
  display.print("V  BT:");
  display.print(info.btConnected ? "CONN" : "WAIT");

  display.display();
}

void initInfoScreen(uint8_t sdaPin, uint8_t sclPin, uint8_t batPin) {
  batteryPin = batPin;
  analogReadResolution(12);
  pinMode(batteryPin, INPUT);

  Wire.begin(sdaPin, sclPin);
  if (!display.begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDRESS)) {
    Serial.println("SSD1306 OLED 초기화 실패 (info)");
    oledReady = false;
    return;
  }

  oledReady = true;
  SerialBT.enableSSP();
  if (!SerialBT.begin("ESP32_Keychain")) {
    Serial.println("BluetoothSerial 시작 실패");
  } else {
    Serial.println("BluetoothSerial 준비 완료: ESP32_Keychain (SSP 활성)");
  }

  sampleLithiumBattery();
  needsRedraw = true;
}

void resetInfoScreen() {
  sampleLithiumBattery();
  needsRedraw = true;
}

void stepInfoScreen() {
  if (!oledReady) return;

  pollBluetooth();

  unsigned long now = millis();
  if (now - lastBatSampleMs >= 5000) {
    lastBatSampleMs = now;
    int prevPct = info.batteryPct;
    sampleLithiumBattery();
    if (prevPct != info.batteryPct) {
      needsRedraw = true;
    }
  }

  if (needsRedraw) {
    drawDashboard();
    needsRedraw = false;
  }
}