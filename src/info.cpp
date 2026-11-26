
#include "info.h"

#include <Arduino.h>
#include <Wire.h>
#include <U8g2lib.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <string.h>

// ========================================
// OLED 설정
// ========================================

#define SCREEN_ADDRESS 0x3C

#define LI_ION_EMPTY_V 3.30f
#define LI_ION_FULL_V 4.20f
#define VOLTAGE_DIVIDER_RATIO 2.0f

static U8G2_SSD1306_128X64_NONAME_F_HW_I2C *display = nullptr;

static uint8_t batteryPin = 34;
static bool oledReady = false;
static bool needsRedraw = true;

// ========================================
// BLE 설정
// ========================================

#define BLE_DEVICE_NAME "ESP32_Keychain"

#define SERVICE_UUID \
  "12345678-1234-1234-1234-1234567890ab"

#define CHARACTERISTIC_UUID \
  "abcd1234-1234-1234-1234-1234567890ab"

static BLEServer *bleServer = nullptr;
static BLECharacteristic *bleCharacteristic = nullptr;

static volatile bool bleConnected = false;
static volatile bool advertisingRestartPending = false;
static bool prevBleConnected = false;

// 스마트폰에서 받은 데이터 임시 저장
static char pendingPacket[160] = {0};
static volatile bool packetPending = false;

static portMUX_TYPE rxMux = portMUX_INITIALIZER_UNLOCKED;

// ========================================
// 정보 데이터
// ========================================

struct InfoData
{
  String dateStr = "26-11-26";
  String timeStr = "00:00";

  WeatherType weather = WX_SUN;

  int tempC = 0;

  float batteryVolt = 3.70f;
  int batteryPct = 50;

  bool btConnected = false;
};

static InfoData info;

static unsigned long lastBatSampleMs = 0;

// ========================================
// 배터리
// ========================================

static int readLithiumPercent(float volt)
{

  float pct =
      ((volt - LI_ION_EMPTY_V) /
       (LI_ION_FULL_V - LI_ION_EMPTY_V)) *
      100.0f;

  if (pct < 0)
    pct = 0;
  if (pct > 100)
    pct = 100;

  return (int)(pct + 0.5f);
}

static void sampleLithiumBattery()
{

  uint32_t mv = analogReadMilliVolts(batteryPin);

  float pinVolt = mv / 1000.0f;

  info.batteryVolt =
      pinVolt * VOLTAGE_DIVIDER_RATIO;

  info.batteryPct =
      readLithiumPercent(info.batteryVolt);
}

// ========================================
// BLE 데이터 수신
// ========================================

class ServerCallbacks : public BLEServerCallbacks
{

  void onConnect(BLEServer *server) override
  {

    bleConnected = true;

    Serial.println("[BLE] 스마트폰 연결됨");
  }

  void onDisconnect(BLEServer *server) override
  {

    bleConnected = false;

    advertisingRestartPending = true;

    Serial.println("[BLE] 연결 해제");
  }
};

class CharacteristicCallbacks : public BLECharacteristicCallbacks
{

  void onWrite(BLECharacteristic *characteristic) override
  {

    String value = characteristic->getValue().c_str();

    if (value.length() == 0)
      return;

    portENTER_CRITICAL(&rxMux);

    size_t len = value.length();

    if (len >= sizeof(pendingPacket))
    {
      len = sizeof(pendingPacket) - 1;
    }

    memcpy(pendingPacket, value.c_str(), len);

    pendingPacket[len] = '\0';

    packetPending = true;

    portEXIT_CRITICAL(&rxMux);
  }
};

// ========================================
// BLE 초기화
// ========================================

static void initBLE()
{

  BLEDevice::init(BLE_DEVICE_NAME);

  bleServer = BLEDevice::createServer();

  bleServer->setCallbacks(new ServerCallbacks());

  BLEService *service =
      bleServer->createService(SERVICE_UUID);

  bleCharacteristic =
      service->createCharacteristic(
          CHARACTERISTIC_UUID,
          BLECharacteristic::PROPERTY_WRITE |
              BLECharacteristic::PROPERTY_WRITE_NR);

  bleCharacteristic->setCallbacks(
      new CharacteristicCallbacks());

  service->start();

  BLEAdvertising *advertising =
      BLEDevice::getAdvertising();

  advertising->addServiceUUID(SERVICE_UUID);

  advertising->setScanResponse(true);

  advertising->start();

  Serial.println("[BLE] 서버 시작");
  Serial.println("[BLE] ESP32_Keychain");
}

// ========================================
// BLE 패킷 파싱
// ========================================

static String getField(String packet, const char *key)
{

  String searchKey = String(key);

  int start = packet.indexOf(searchKey);

  if (start == -1)
    return "";

  start += searchKey.length();

  int end = packet.indexOf(';', start);

  if (end == -1)
  {
    end = packet.length();
  }

  String result = packet.substring(start, end);

  result.trim();

  return result;
}

static void parseBLEPacket(String packet)
{

  packet.trim();

  if (packet.length() == 0)
    return;

  Serial.print("[BLE 수신] ");
  Serial.println(packet);

  // 날짜 및 시간
  String dt = getField(packet, "DT=");

  if (dt.length() > 0)
  {

    int sp = dt.indexOf(' ');

    if (sp != -1)
    {

      String date = dt.substring(0, sp);

      info.timeStr = dt.substring(sp + 1);

      // 2026-11-26 -> 26-11-26
      if (date.length() >= 10)
      {

        info.dateStr =
            date.substring(2, 4) + "-" +
            date.substring(5, 7) + "-" +
            date.substring(8, 10);
      }
      else
      {

        info.dateStr = date;
      }
    }
  }

  // 날씨
  String wx = getField(packet, "WX=");

  wx.toUpperCase();

  if (wx == "SUN")
  {
    info.weather = WX_SUN;
  }
  else if (wx == "CLD" || wx == "CLOUD")
  {
    info.weather = WX_CLOUD;
  }
  else if (wx == "RAIN")
  {
    info.weather = WX_RAIN;
  }

  // 기온
  String tp = getField(packet, "TEMP=");

  if (tp.length() > 0)
  {
    info.tempC = tp.toInt();
  }

  needsRedraw = true;
}

// ========================================
// BLE 수신 데이터 처리
// ========================================

static void pollBLE()
{

  info.btConnected = bleConnected;

  if (info.btConnected != prevBleConnected)
  {

    prevBleConnected = info.btConnected;

    needsRedraw = true;
  }

  // 연결 해제 후 광고 재시작
  if (advertisingRestartPending)
  {

    advertisingRestartPending = false;

    BLEDevice::startAdvertising();

    Serial.println("[BLE] 재연결 대기");
  }

  char localPacket[160];

  bool hasPacket = false;

  portENTER_CRITICAL(&rxMux);

  if (packetPending)
  {

    memcpy(
        localPacket,
        pendingPacket,
        sizeof(localPacket));

    packetPending = false;

    hasPacket = true;
  }

  portEXIT_CRITICAL(&rxMux);

  if (hasPacket)
  {

    parseBLEPacket(String(localPacket));
  }
}

// ========================================
// 날씨 아이콘
// ========================================

static void drawSun(int x, int y)
{

  display->drawCircle(x, y, 5);

  display->drawLine(x, y - 9, x, y - 7);
  display->drawLine(x, y + 7, x, y + 9);

  display->drawLine(x - 9, y, x - 7, y);
  display->drawLine(x + 7, y, x + 9, y);

  display->drawLine(x - 7, y - 7, x - 5, y - 5);
  display->drawLine(x + 7, y - 7, x + 5, y - 5);

  display->drawLine(x - 7, y + 7, x - 5, y + 5);
  display->drawLine(x + 7, y + 7, x + 5, y + 5);
}

static void drawCloud(int x, int y)
{

  display->drawCircle(x - 5, y, 5);
  display->drawCircle(x + 1, y - 3, 7);
  display->drawCircle(x + 8, y, 5);

  display->drawLine(x - 10, y + 4, x + 12, y + 4);
}

static void drawWeatherIcon()
{

  if (info.weather == WX_SUN)
  {

    drawSun(16, 30);
  }
  else if (info.weather == WX_CLOUD)
  {

    drawCloud(16, 30);
  }
  else if (info.weather == WX_RAIN)
  {

    drawCloud(16, 26);

    display->drawLine(9, 38, 6, 43);
    display->drawLine(17, 38, 14, 43);
    display->drawLine(25, 38, 22, 43);
  }
}

// ========================================
// 날씨별 옷차림 추천
// ========================================

static String getClothingMessage()
{

  String clothing;

  if (info.tempC <= 5)
  {

    clothing = "패딩 입어!";
  }
  else if (info.tempC <= 14)
  {

    clothing = "두꺼운 겉옷!";
  }
  else if (info.tempC <= 19)
  {

    clothing = "겉옷 챙겨!";
  }
  else if (info.tempC <= 25)
  {

    clothing = "긴팔 입어!";
  }
  else
  {

    clothing = "반팔 입어!";
  }

  // 비가 오면 우산 안내 추가
  if (info.weather == WX_RAIN)
  {

    if (info.tempC <= 5)
    {
      return "우산+패딩!";
    }
    else if (info.tempC <= 14)
    {
      return "우산+두꺼운 옷!";
    }
    else if (info.tempC <= 19)
    {
      return "우산+겉옷!";
    }
    else if (info.tempC <= 25)
    {
      return "우산+긴팔!";
    }
    else
    {
      return "우산+반팔!";
    }
  }

  return clothing;
}

// ========================================
// 배터리 표시
// ========================================

static void drawBatteryWidget(int x, int y, int pct)
{

  display->drawFrame(x, y, 17, 9);

  display->drawBox(x + 17, y + 2, 2, 5);

  int fillW = (pct * 13) / 100;

  if (fillW < 0)
    fillW = 0;
  if (fillW > 13)
    fillW = 13;

  if (fillW > 0)
  {

    display->drawBox(x + 2, y + 2, fillW, 5);
  }
}

// ========================================
// OLED 대시보드
// ========================================

static void drawDashboard()
{

  if (!oledReady || display == nullptr)
    return;

  display->clearBuffer();

  // 상단 정보
  display->setFont(u8g2_font_5x8_tf);

  display->drawStr(
      0, 8,
      info.dateStr.c_str());

  display->drawStr(
      53, 8,
      info.btConnected ? "BLE+" : "BLE-");

  drawBatteryWidget(83, 0, info.batteryPct);

  char batteryText[8];

  snprintf(
      batteryText,
      sizeof(batteryText),
      "%d%%",
      info.batteryPct);

  display->drawStr(104, 8, batteryText);

  display->drawHLine(0, 12, 128);

  // 날씨 아이콘
  drawWeatherIcon();

  // 시간
  display->setFont(u8g2_font_ncenB14_tr);

  display->drawStr(
      38, 33,
      info.timeStr.c_str());

  // 기온 및 날씨
  display->setFont(u8g2_font_6x10_tf);

  char tempText[24];

  const char *weatherText =
      info.weather == WX_SUN ? "SUN" : info.weather == WX_CLOUD ? "CLOUD"
                                                                : "RAIN";

  snprintf(
      tempText,
      sizeof(tempText),
      "%d C  %s",
      info.tempC,
      weatherText);

  display->drawStr(38, 44, tempText);

  // 하단 구분선
  display->drawHLine(0, 48, 128);

  // 한글 옷차림 안내
  display->setFont(u8g2_font_unifont_t_korean1);

  String message = getClothingMessage();

  int textWidth =
      display->getUTF8Width(message.c_str());

  int x = (128 - textWidth) / 2;

  if (x < 0)
    x = 0;

  display->drawUTF8(
      x,
      63,
      message.c_str());

  display->sendBuffer();
}

// ========================================
// 외부 호출 함수
// ========================================

void initInfoScreen(
    uint8_t sdaPin,
    uint8_t sclPin,
    uint8_t batPin)
{

  batteryPin = batPin;

  analogReadResolution(12);

  pinMode(batteryPin, INPUT);

  // U8g2 OLED 생성
  display =
      new U8G2_SSD1306_128X64_NONAME_F_HW_I2C(
          U8G2_R0,
          U8X8_PIN_NONE,
          sclPin,
          sdaPin);

  display->setI2CAddress(SCREEN_ADDRESS << 1);

  display->begin();

  display->enableUTF8Print();

  oledReady = true;

  // BLE 초기화
  initBLE();

  sampleLithiumBattery();

  lastBatSampleMs = millis();

  needsRedraw = true;

  Serial.println("[INFO] 화면 초기화 완료");
}

void resetInfoScreen()
{

  sampleLithiumBattery();

  needsRedraw = true;
}

void stepInfoScreen()
{

  if (!oledReady)
    return;

  // BLE 데이터 처리
  pollBLE();

  // 배터리 측정
  unsigned long now = millis();

  if (now - lastBatSampleMs >= 5000)
  {

    lastBatSampleMs = now;

    int prevPct = info.batteryPct;

    sampleLithiumBattery();

    if (prevPct != info.batteryPct)
    {

      needsRedraw = true;
    }
  }

  // 화면 갱신
  if (needsRedraw)
  {

    drawDashboard();

    needsRedraw = false;
  }
}
