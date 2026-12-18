#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include <RadioLib.h>
#include <U8g2lib.h>
#include <esp_system.h>
#include "Presence.h"
#include "Battery.h"

// Heltec WiFi LoRa 32 V3 (MakerFocus US915 kit), not WiFi Kit 32 or V4-R8.
constexpr int kSck = 9, kMiso = 11, kMosi = 10, kNss = 8;
constexpr int kDio1 = 14, kReset = 12, kBusy = 13;
constexpr int kVext = 36, kLed = 35, kModeButton = 0;  // PRG, sampled only after boot.
constexpr float kFrequencyMhz = 915.0f, kBandwidthKhz = 500.0f;
constexpr uint8_t kSpreadingFactor = 9;
constexpr int8_t kTxPowerDbm = 10;  // Do not increase without checking regional limits.
constexpr bool kShowUnitCount = false;  // Optional: display 1 + directly heard peers.
constexpr bool kLogPackets = false;

SX1262 radio = new Module(kNss, kDio1, kReset, kBusy);
U8G2_SSD1306_128X64_NONAME_F_HW_I2C oled(U8G2_R0, 21, 18, 17);
tracer::Presence presence;
volatile bool rxReady = false;
uint64_t ownId;
uint8_t packet[tracer::kPacketSize];
uint32_t nextTx = 0;
bool listenOk = false;
bool receiveOnly = false;
bool buttonRaw = HIGH, buttonStable = HIGH;
uint32_t buttonChangedAt = 0;
enum class Screen : uint8_t { Boot, Sending, Linked, NoLink, Error };
Screen lastScreen = Screen::Boot;
uint8_t lastAnimation = 255;
size_t lastPeerCount = 0;
bool hasRssi = false;
int lastRssi = 0, shownRssi = 0;
uint32_t lastPeerRx = 0, lastUiPaint = 0;
uint32_t lastBeaconSent = 0;
uint8_t beaconFrame = 255;
constexpr int kVbat = 1, kAdcCtrl = 37;
bool adcActiveHigh, batterySampling = false;
uint32_t lastBatteryStart = 0;
uint16_t batteryMv = 0;
int8_t batteryLevel = -1, shownBatteryLevel = -1;
bool shownBatteryBlink = false;
constexpr uint32_t kBatteryPeriodMs = 3000;

void sampleBattery(uint32_t now) {
  if (!receiveOnly) return;
  if (!batterySampling && now - lastBatteryStart >= kBatteryPeriodMs) {
    lastBatteryStart = now;
    digitalWrite(kAdcCtrl, adcActiveHigh ? HIGH : LOW);
    batterySampling = true;
  } else if (batterySampling && now - lastBatteryStart >= 40) {
    uint32_t sum = 0;
    for (int i = 0; i < 6; ++i) sum += analogReadMilliVolts(kVbat);
    digitalWrite(kAdcCtrl, adcActiveHigh ? LOW : HIGH);
    batterySampling = false;
    const uint16_t measured = (sum * 49 + 30) / 60;
    const int8_t raw = tracer::batteryBars(measured);
    batteryMv = raw < 0 ? 0 : batteryMv ? (batteryMv * 3 + measured) / 4 : measured;
    const int8_t current = tracer::batteryBars(batteryMv);
    if (current != batteryLevel) Serial.printf("BATTERY %u mV bars=%d\n", static_cast<unsigned>(batteryMv), static_cast<int>(current));
    batteryLevel = current;
  }
}

bool batteryBlink(uint32_t now) { return batteryLevel == 0 && ((now / 500) % 2); }

void IRAM_ATTR onRadioInterrupt() { rxReady = true; }

void renderStatus(Screen screen, uint8_t animation = 0, size_t peers = 0,
                  const char* error = nullptr, bool footerOnly = false) {
  const bool linked = screen == Screen::Linked;
  digitalWrite(kLed, linked ? HIGH : LOW);
  oled.clearBuffer();

  oled.drawBox(0, 0, 128, 13);
  oled.setDrawColor(0);
  const char* title = receiveOnly ? "PANEL SIDE (RX)" : "OUTLET SIDE (TX)";
  oled.setFont(u8g2_font_6x12_tr);
  oled.drawStr((128 - oled.getStrWidth(title)) / 2, 10, title);
  oled.setDrawColor(1);

  oled.setFont(u8g2_font_helvB14_tr);
  const char* headline = "STARTING";
  const char* footer = "Radio initialization";
  char count[24];
  switch (screen) {
    case Screen::Boot:
      break;
    case Screen::Sending:
      headline = animation < 4 ? "SIGNAL ON" : "SIGNAL OFF";
      footer = "";
      break;
    case Screen::Linked:
      headline = "REMOTE ON";
      snprintf(count, sizeof(count), "RSSI %d dBm", lastRssi);
      footer = count;
      if (kShowUnitCount) {
        snprintf(count, sizeof(count), "%u units incl. this",
                 static_cast<unsigned>(peers + 1));
        footer = count;
      }
      break;
    case Screen::NoLink:
      headline = "NO SIGNAL";
      if (hasRssi) {
        snprintf(count, sizeof(count), "Last %d dBm", lastRssi);
        footer = count;
      } else {
        footer = "";
      }
      break;
    case Screen::Error:
      headline = "RADIO ERROR";
      footer = error ? error : "See USB serial";
      break;
  }

  if (screen == Screen::Linked || screen == Screen::NoLink) {
    const bool pulse = !linked && (animation % 2 == 0);
    if (pulse) {
      oled.drawBox(1, 20, 126, 24);
      oled.setDrawColor(0);
    }
    oled.drawCircle(10, 32, 8);
    if (linked) {
      oled.drawLine(6, 32, 9, 35);
      oled.drawLine(9, 35, 15, 28);
    } else {
      oled.drawLine(7, 29, 13, 35);
      oled.drawLine(13, 29, 7, 35);
    }
    oled.setFont(u8g2_font_helvB12_tr);
    oled.drawStr(23, 39, headline);
    oled.setDrawColor(1);
  } else {
    oled.drawStr(3, 39, headline);
  }

  oled.drawHLine(3, 47, 122);
  oled.setFont(u8g2_font_6x12_tr);
  oled.drawStr(4, 60, footer);
  if (screen == Screen::Boot) {
    oled.drawFrame(94, 53, 31, 7);
    oled.drawBox(96, 55, (animation + 1) * 9, 3);
  }
  if (screen == Screen::Sending && animation < 4) {
    oled.drawDisc(64, 61, 1);
    for (uint8_t arc = 1; arc <= animation; ++arc) {
      oled.drawCircle(64, 61, 3 * arc, U8G2_DRAW_UPPER_LEFT | U8G2_DRAW_UPPER_RIGHT);
    }
  }
  if (receiveOnly && (screen == Screen::Linked || screen == Screen::NoLink)
      && batteryLevel >= 0 && !batteryBlink(millis())) {
    oled.drawFrame(107, 52, 18, 10);
    oled.drawBox(125, 55, 2, 4);
    for (int i = 0; i < batteryLevel; ++i) oled.drawBox(109 + 5 * i, 54, 4, 6);
  }
  const uint32_t displayStart = micros();
  if (footerOnly) oled.updateDisplayArea(0, 6, 16, 2);
  else oled.sendBuffer();
  const uint32_t displayMicros = micros() - displayStart;
  if (screen == Screen::Boot || displayMicros > 80000) {
    Serial.printf("OLED update: %lu us\n", static_cast<unsigned long>(displayMicros));
  }
}

void restartReceive() {
  rxReady = false;
  const int16_t state = radio.startReceive();
  listenOk = state == RADIOLIB_ERR_NONE;
  if (!listenOk) Serial.printf("RX startup failed: %d\n", state);
}

void setMode(bool rx) {
  if (receiveOnly == rx) return;
  radio.standby();
  receiveOnly = rx;
  if (batterySampling) digitalWrite(kAdcCtrl, adcActiveHigh ? LOW : HIGH);
  batterySampling = false;
  batteryMv = 0;
  batteryLevel = -1;
  lastBatteryStart = millis() - kBatteryPeriodMs;
  presence = tracer::Presence{};
  hasRssi = false;
  listenOk = false;
  rxReady = false;
  if (rx) restartReceive();
  else {
    beaconFrame = 255;
    nextTx = millis();
  }
  lastScreen = Screen::Boot;
  Serial.println(rx ? "MODE RX" : "MODE TX");
}

void readModeButton() {
  const bool sample = digitalRead(kModeButton);
  const uint32_t now = millis();
  if (sample != buttonRaw) {
    buttonRaw = sample;
    buttonChangedAt = now;
  }
  if (buttonRaw != buttonStable && now - buttonChangedAt >= 30) {
    buttonStable = buttonRaw;
    if (buttonStable == LOW) setMode(!receiveOnly);
  }
  // Diagnostic control for the USB-connected bench test.
  while (Serial.available()) {
    const int c = Serial.read();
    if (c == 'R') setMode(true);
    if (c == 'T') setMode(false);
  }
}

void setup() {
  Serial.begin(115200);  // Never wait for a PC or USB serial session.
  pinMode(kModeButton, INPUT_PULLUP);
  buttonRaw = buttonStable = digitalRead(kModeButton);
  // Earlier V3 boards have a pull-up here; V3.2 uses an active-high switch.
  pinMode(kAdcCtrl, INPUT_PULLDOWN);
  adcActiveHigh = digitalRead(kAdcCtrl) == LOW;
  pinMode(kAdcCtrl, OUTPUT);
  digitalWrite(kAdcCtrl, adcActiveHigh ? LOW : HIGH);
  analogSetPinAttenuation(kVbat, ADC_2_5db);
  pinMode(kLed, OUTPUT);
  digitalWrite(kLed, LOW);
  pinMode(kVext, OUTPUT);
  digitalWrite(kVext, LOW);  // V3 OLED power rail, active low.
  delay(30);
  oled.setBusClock(400000);
  oled.begin();
  renderStatus(Screen::Boot);

  ownId = ESP.getEfuseMac() & tracer::kIdMask;
  tracer::encode(ownId, packet);
  SPI.begin(kSck, kMiso, kMosi, kNss);
  renderStatus(Screen::Boot, 1);
  // Private sync word, CR 4/5, 8-symbol preamble, V3 1.8 V radio TCXO.
  const int16_t state = radio.begin(kFrequencyMhz, kBandwidthKhz, kSpreadingFactor,
                                   5, RADIOLIB_SX126X_SYNC_WORD_PRIVATE,
                                   kTxPowerDbm, 8, 1.8);
  if (state != RADIOLIB_ERR_NONE) {
    char code[25];
    snprintf(code, sizeof(code), "SX1262 error %d", state);
    renderStatus(Screen::Error, 0, 0, code);
    Serial.println(code);
    for (;;) delay(100);
  }
  renderStatus(Screen::Boot, 2);
  radio.setDio1Action(onRadioInterrupt);
  nextTx = millis();
  Serial.println("MODE TX");
  Serial.printf("CircuitTracer Heltec V3 US915  unit=%012llX\n",
                static_cast<unsigned long long>(ownId));
}

void loop() {
  readModeButton();
  if (receiveOnly && rxReady && listenOk) {
    rxReady = false;
    const auto len = radio.getPacketLength();
    if (len == tracer::kPacketSize) {
      uint8_t incoming[tracer::kPacketSize];
      if (radio.readData(incoming, sizeof(incoming)) == RADIOLIB_ERR_NONE) {
        const auto id = tracer::decode(incoming, sizeof(incoming));
        if (id && id != ownId) {
          lastPeerRx = millis();
          presence.observe(id, ownId, lastPeerRx);
          lastRssi = static_cast<int>(radio.getRSSI());
          hasRssi = true;
        }
        if (kLogPackets && id && id != ownId) {
          Serial.printf("Peer %012llX RSSI %.0f dBm SNR %.1f dB\n",
                        static_cast<unsigned long long>(id),
                        radio.getRSSI(), radio.getSNR());
        }
      }
    }
    restartReceive();
  }

  const uint32_t now = millis();
  sampleBattery(now);
  if (!receiveOnly && static_cast<int32_t>(now - nextTx) >= 0) {
    const int16_t status = radio.transmit(packet, sizeof(packet));
    if (status != RADIOLIB_ERR_NONE) Serial.printf("TX failed: %d\n", status);
    else {
      lastBeaconSent = millis();
      beaconFrame = (lastBeaconSent / 300) % 4;
    }
    nextTx = now + tracer::kHeartbeatMaxMs;
  }

  const uint32_t uiNow = millis();
  const auto count = presence.peers(uiNow);
  const Screen screen = !receiveOnly ? Screen::Sending :
      (count ? Screen::Linked : Screen::NoLink);
  const uint8_t animation = screen == Screen::Sending
      ? (uiNow - lastBeaconSent < 450 ? beaconFrame : 255)
      : static_cast<uint8_t>((uiNow / 500) % 2);
  const bool stateChanged = screen != lastScreen;
  const bool animate = screen == Screen::NoLink && animation != lastAnimation;
  const bool refreshRssi = screen == Screen::Linked && !kShowUnitCount &&
      lastRssi != shownRssi && uiNow - lastUiPaint >= 500;
  const bool blink = batteryBlink(uiNow);
  const bool refreshBattery = receiveOnly &&
      (batteryLevel != shownBatteryLevel || blink != shownBatteryBlink);
  const bool animateBeacon = screen == Screen::Sending && animation != lastAnimation;
  if (stateChanged || animate || animateBeacon || refreshRssi || refreshBattery ||
      (kShowUnitCount && count != lastPeerCount)) {
    renderStatus(screen, animation, count, nullptr, !stateChanged && !animate);
    shownBatteryLevel = batteryLevel;
    shownBatteryBlink = blink;
    shownRssi = lastRssi;
    lastUiPaint = uiNow;
    if (screen != lastScreen) {
      if (screen == Screen::Linked) Serial.println("LINKED");
      else if (screen == Screen::NoLink) {
        if (hasRssi) Serial.printf("NOT LINKED: %lu ms since last packet, RSSI %d dBm\n",
          static_cast<unsigned long>(uiNow - lastPeerRx), lastRssi);
        else Serial.println("NOT LINKED");
      }
    }
    lastScreen = screen;
    lastAnimation = animation;
    lastPeerCount = count;
  }
  delay(2);
}
