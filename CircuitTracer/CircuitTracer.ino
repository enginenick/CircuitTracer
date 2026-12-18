#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include <driver/gpio.h>
#include <esp_sleep.h>
#include <nvs.h>
#include <RadioLib.h>
#include <U8g2lib.h>
#include <esp_system.h>
#include "Presence.h"
#include "Battery.h"
#include "PowerButton.h"
#include "Mode.h"

// Heltec WiFi LoRa 32 V3 (MakerFocus US915 kit), not WiFi Kit 32 or V4-R8.
constexpr int kSck = 9, kMiso = 11, kMosi = 10, kNss = 8;
constexpr int kDio1 = 14, kReset = 12, kBusy = 13;
constexpr int kVext = 36, kLed = 35, kModeButton = 0;  // PRG, sampled only after boot.
constexpr float kFrequencyMhz = 915.0f, kBandwidthKhz = 500.0f;
constexpr uint8_t kSpreadingFactor = 9;
constexpr int8_t kTxPowerDbm = 10;  // Do not increase without checking regional limits.
constexpr bool kLogPackets = false;
constexpr char kFirmwareVersion[] = "v0.1.1-rc.1";
constexpr uint8_t kBootLogo[] PROGMEM = {
    0x00, 0x00, 0x00, 0x80, 0x01, 0x00, 0x7f, 0x00, 0x80, 0x03, 0x80, 0x3f, 0x00, 0x00, 0x03,
    0xc0, 0x1f, 0x00, 0x10, 0x06, 0xc0, 0x1f, 0x00, 0x38, 0x04, 0xe0, 0x0f, 0x00, 0x30, 0x0c,
    0xf0, 0x0f, 0x00, 0x60, 0x0c, 0xf0, 0x07, 0x00, 0x63, 0x18, 0xf8, 0x03, 0x00, 0xc3, 0x18,
    0xf8, 0xff, 0x00, 0xc6, 0x18, 0xfc, 0x7f, 0x00, 0xc6, 0x10, 0xfe, 0x3f, 0x00, 0x84, 0x10,
    0x80, 0x1f, 0x00, 0x84, 0x10, 0x80, 0x0f, 0x00, 0x84, 0x10, 0xc0, 0x07, 0x00, 0xc6, 0x10,
    0xc0, 0x03, 0x00, 0xc6, 0x18, 0xc0, 0x03, 0x00, 0xc3, 0x18, 0xe0, 0x01, 0x00, 0x63, 0x18,
    0xe0, 0x00, 0x00, 0x60, 0x0c, 0x60, 0x00, 0x00, 0x30, 0x0c, 0x20, 0x00, 0x00, 0x38, 0x04,
    0x10, 0x00, 0x00, 0x10, 0x06, 0x00, 0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x80, 0x03
};
static_assert(sizeof(kBootLogo) == 40 * 24 / 8);
constexpr uint32_t kBootSplashMs = 1500;
uint32_t bootSplashSince = 0;
bool bootSplashActive = true;

SX1262 radio = new Module(kNss, kDio1, kReset, kBusy);
U8G2_SSD1306_128X64_NONAME_F_HW_I2C oled(U8G2_R0, 21, 18, 17);
tracer::Presence presence;
volatile bool rxReady = false;
uint64_t ownId;
uint8_t packet[tracer::kPacketSize];
uint32_t nextTx = 0;
bool listenOk = false;
bool receiveOnly = false;
tracer::Mode operatingMode = tracer::Mode::Outlet;
bool buttonRaw = HIGH, buttonStable = HIGH;
uint32_t buttonChangedAt = 0;
tracer::PowerButton powerButton;
bool buttonArmed = false;
uint8_t shownSleepTenths = 0;
enum class Screen : uint8_t { Boot, Sending, Linked, NoLink, Error };
Screen lastScreen = Screen::Boot;
uint8_t lastAnimation = 255;
bool hasRssi = false;
int lastRssi = 0, shownRssi = 0;
uint32_t lastPeerRx = 0, lastUiPaint = 0;
uint32_t lastBeaconSent = 0, lastRippleFrame = 0;
uint8_t ripplePhase = 0;
bool beaconSent = false;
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

void renderBattery() {
  if (batteryLevel < 0 || batteryBlink(millis())) return;
  oled.drawFrame(107, 52, 18, 10);
  oled.drawBox(125, 55, 2, 4);
  for (int i = 0; i < batteryLevel; ++i) oled.drawBox(109 + 5 * i, 54, 4, 6);
}

void renderPanel(bool linked, uint8_t sleepTenths) {
  if (linked) oled.drawBox(1, 1, 126, 49);
  else oled.drawFrame(1, 1, 126, 49);
  oled.setDrawColor(linked ? 0 : 1);
  oled.setFont(u8g2_font_helvB24_tr);
  const char* state = linked ? "ON" : "OFF";
  oled.drawStr((128 - oled.getStrWidth(state)) / 2, 37, state);
  oled.setDrawColor(1);
  if (!sleepTenths) {
    oled.drawFrame(3, 54, 52, 8);
    if (linked) {
      oled.drawBox(5, 56, tracer::signalBarWidth(lastRssi), 4);
    }
    oled.setFont(u8g2_font_5x7_tr);
    char value[16];
    if (linked) snprintf(value, sizeof(value), "%d dBm", lastRssi);
    else snprintf(value, sizeof(value), "-- dBm");
    oled.drawStr(59, 61, value);
    renderBattery();
  }
}

void renderOutlet(uint8_t wavePhase, bool sleepCountdown) {
  const uint8_t y = sleepCountdown ? 4 : 10;
  oled.drawRFrame(26, y, 37, 44, 8);
  oled.drawRFrame(27, y + 1, 35, 42, 7);
  oled.drawRBox(34, y + 10, 5, 12, 1);
  oled.drawRBox(48, y + 10, 5, 10, 1);
  oled.drawDisc(44, y + 30, 4, U8G2_DRAW_UPPER_LEFT | U8G2_DRAW_UPPER_RIGHT);
  oled.drawBox(40, y + 30, 9, 4);
  if (wavePhase == tracer::kRippleHidden) return;
  const int cx = 68, cy = y + 22;
  // Approximate a circular wavefront from the center to 52 degrees.
  constexpr uint8_t xScale[] = {100, 97, 90, 78, 62};
  constexpr uint8_t yScale[] = {0, 22, 44, 63, 79};
  for (uint8_t wave = 0; wave < tracer::kRippleWaves; ++wave) {
    const uint8_t radius = tracer::outletWaveRadius(wavePhase, wave);
    // A monochrome fade: thin the wave, then retract the tips as it exits.
    const uint8_t width = radius >= 27 ? 1 : 2;
    const uint8_t segments = radius >= 31 ? 1 : radius >= 29 ? 2 : radius >= 28 ? 3 : 4;
    for (uint8_t i = 1; i <= segments; ++i) {
      const int x0 = cx + (radius * xScale[i - 1] + 50) / 100;
      const int x1 = cx + (radius * xScale[i] + 50) / 100;
      const int y0 = (radius * yScale[i - 1] + 50) / 100;
      const int y1 = (radius * yScale[i] + 50) / 100;
      for (int dx = 0; dx < width; ++dx) {
        oled.drawLine(x0 + dx, cy - y0, x1 + dx, cy - y1);
        oled.drawLine(x0 + dx, cy + y0, x1 + dx, cy + y1);
      }
    }
  }

}

void renderStatus(Screen screen, uint8_t animation = 0, const char* error = nullptr,
                  bool footerOnly = false, uint8_t sleepTenths = 0, bool waveOnly = false) {
  const bool linked = screen == Screen::Linked;
  digitalWrite(kLed, linked ? HIGH : LOW);
  oled.clearBuffer();
  if (screen == Screen::Boot) {
    oled.drawXBMP(44, 5, 40, 24, kBootLogo);
    oled.setFont(u8g2_font_helvB14_tr);
    const char* name = "CircuitTracer";
    oled.drawStr((128 - oled.getStrWidth(name)) / 2, 43, name);
    oled.setFont(u8g2_font_6x12_tr);
    oled.drawStr((128 - oled.getStrWidth(kFirmwareVersion)) / 2, 59, kFirmwareVersion);
    oled.sendBuffer();
    return;
  }

  if (linked || screen == Screen::NoLink) {
    renderPanel(linked, sleepTenths);
  } else if (screen == Screen::Sending) {
    renderOutlet(animation, sleepTenths != 0);
  } else {
    oled.setFont(u8g2_font_helvB12_tr);
    oled.drawStr(11, 30, "RADIO ERROR");
    oled.setFont(u8g2_font_6x12_tr);
    oled.drawStr(5, 55, error ? error : "See USB serial");
  }
  if (sleepTenths) {
    char label[24];
    snprintf(label, sizeof(label), "POWER DOWN IN %u.%u",
             static_cast<unsigned>(sleepTenths / 10), static_cast<unsigned>(sleepTenths % 10));
    oled.setFont(u8g2_font_6x12_tr);
    oled.drawStr((128 - oled.getStrWidth(label)) / 2, 61, label);
  }
  const uint32_t displayStart = micros();
  if (waveOnly) oled.updateDisplayArea(8, 0, 5, 8);
  else if (footerOnly) oled.updateDisplayArea(0, 6, 16, 2);
  else oled.sendBuffer();
  const uint32_t displayMicros = micros() - displayStart;
  if (displayMicros > 80000) {
    Serial.printf("OLED update: %lu us\n", static_cast<unsigned long>(displayMicros));
  }
}

void restartReceive() {
  rxReady = false;
  const int16_t state = radio.startReceive();
  listenOk = state == RADIOLIB_ERR_NONE;
  if (!listenOk) Serial.printf("RX startup failed: %d\n", state);
}

tracer::Mode loadMode() {
  nvs_handle_t handle;
  if (nvs_open("ct_role", NVS_READONLY, &handle) != ESP_OK) return tracer::Mode::Outlet;
  uint8_t rx = 0;
  nvs_get_u8(handle, "receive", &rx);
  nvs_close(handle);
  return tracer::modeFromStorage(rx);
}

void saveMode(tracer::Mode mode) {
  nvs_handle_t handle;
  esp_err_t status = nvs_open("ct_role", NVS_READWRITE, &handle);
  if (status == ESP_OK) {
    // Preserve the original receive flag so an older image still restores TX vs RX.
    status = nvs_set_u8(handle, "receive", uint8_t(tracer::isReceive(mode)));
    if (status == ESP_OK) status = nvs_commit(handle);
    nvs_close(handle);
  }
  if (status != ESP_OK) Serial.printf("Mode save failed: %d\n", static_cast<int>(status));
}

void logMode() {
  Serial.println(receiveOnly ? "MODE RX" : "MODE TX");
}

void setMode(tracer::Mode mode) {
  if (operatingMode == mode) return;
  operatingMode = mode;
  const bool rx = tracer::isReceive(mode);
  lastScreen = Screen::Boot;
  {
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
      beaconSent = false;
      nextTx = millis();
    }
  }
  logMode();
}

void enterDeepSleep() {
  const int16_t status = radio.sleep(false);
  if (status != RADIOLIB_ERR_NONE) Serial.printf("Radio sleep failed: %d\n", status);
  oled.setPowerSave(1);
  Wire.end();
  pinMode(17, INPUT);  // Do not backfeed the unpowered OLED through I2C.
  pinMode(18, INPUT);
  pinMode(21, INPUT);
  pinMode(kNss, OUTPUT);
  digitalWrite(kNss, HIGH);  // Keep the sleeping SX1262 deselected.
  digitalWrite(kAdcCtrl, adcActiveHigh ? LOW : HIGH);
  digitalWrite(kLed, LOW);
  digitalWrite(kVext, HIGH);  // Cut the OLED rail.
  gpio_hold_en(static_cast<gpio_num_t>(kAdcCtrl));
  gpio_hold_en(static_cast<gpio_num_t>(kVext));
  gpio_hold_en(static_cast<gpio_num_t>(kNss));
  gpio_hold_en(static_cast<gpio_num_t>(kLed));
  gpio_deep_sleep_hold_en();
  Serial.println("SLEEP");
  Serial.flush();
  // No periodic wakeup: the physical RESET button restarts the board.
  esp_deep_sleep_start();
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
  }
  if (!buttonArmed && buttonStable == HIGH) buttonArmed = true;
  if (buttonArmed) {
    const auto action = powerButton.update(buttonStable == LOW, buttonRaw == LOW, now);
    if (action == tracer::ButtonAction::ToggleMode) {
      setMode(tracer::nextMode(operatingMode));
      saveMode(operatingMode);
    }
    if (action == tracer::ButtonAction::Sleep) enterDeepSleep();
  }
  // Diagnostic control for the USB-connected bench test.
  while (Serial.available()) {
    const int c = Serial.read();
    if (c == 'R') setMode(tracer::Mode::Panel);
    if (c == 'T') setMode(tracer::Mode::Outlet);
  }
}

void setup() {
  gpio_deep_sleep_hold_dis();
  gpio_hold_dis(static_cast<gpio_num_t>(kAdcCtrl));
  gpio_hold_dis(static_cast<gpio_num_t>(kVext));
  gpio_hold_dis(static_cast<gpio_num_t>(kNss));
  gpio_hold_dis(static_cast<gpio_num_t>(kLed));
  Serial.begin(115200);  // Never wait for a PC or USB serial session.
  operatingMode = loadMode();
  receiveOnly = tracer::isReceive(operatingMode);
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
  bootSplashSince = millis();

  ownId = ESP.getEfuseMac() & tracer::kIdMask;
  tracer::encode(ownId, packet);
  SPI.begin(kSck, kMiso, kMosi, kNss);
  // Private sync word, CR 4/5, 8-symbol preamble, V3 1.8 V radio TCXO.
  const int16_t state = radio.begin(kFrequencyMhz, kBandwidthKhz, kSpreadingFactor,
                                   5, RADIOLIB_SX126X_SYNC_WORD_PRIVATE,
                                   kTxPowerDbm, 8, 1.8);
  if (state != RADIOLIB_ERR_NONE) {
    char code[25];
    snprintf(code, sizeof(code), "SX1262 error %d", state);
    renderStatus(Screen::Error, 0, code);
    Serial.println(code);
    for (;;) delay(100);
  }
  radio.setDio1Action(onRadioInterrupt);
  if (receiveOnly) {
    lastBatteryStart = millis() - kBatteryPeriodMs;
    restartReceive();
  } else {
    nextTx = millis();
  }
  logMode();
  Serial.printf("CircuitTracer %s Heltec V3 US915  unit=%012llX\n",
                kFirmwareVersion,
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
      const uint32_t sentAt = millis();
      if (!beaconSent || sentAt - lastBeaconSent >= tracer::kRippleFreshMs) {
        ripplePhase = 0;
        lastRippleFrame = sentAt;
      }
      lastBeaconSent = sentAt;
      beaconSent = true;
    }
    nextTx = now + tracer::kHeartbeatMaxMs;
  }

  const uint32_t uiNow = millis();
  // Draw the boot title once. Process TX/RX above before considering this display hold.
  if (bootSplashActive) {
    if (uiNow - bootSplashSince < kBootSplashMs) {
      delay(2);
      return;
    }
    bootSplashActive = false;
  }
  const auto count = presence.peers(uiNow);
  const Screen screen = !receiveOnly ? Screen::Sending :
      (count ? Screen::Linked : Screen::NoLink);
  uint8_t animation = tracer::kRippleHidden;
  if (screen == Screen::Sending && beaconSent && uiNow - lastBeaconSent < tracer::kRippleFreshMs) {
    if (uiNow - lastRippleFrame >= tracer::kRippleFrameMs) {
      // Advance one pixel rather than jumping to catch up after a radio send.
      ripplePhase = tracer::nextRipplePhase(ripplePhase);
      lastRippleFrame = uiNow;
    }
    animation = ripplePhase;
  }
  const bool stateChanged = screen != lastScreen;
  const bool refreshRssi = screen == Screen::Linked &&
      lastRssi != shownRssi && uiNow - lastUiPaint >= 350;
  const bool blink = batteryBlink(uiNow);
  const bool refreshBattery = receiveOnly &&
      (batteryLevel != shownBatteryLevel || blink != shownBatteryBlink);
  const bool animateBeacon = screen == Screen::Sending && animation != lastAnimation;
  const uint8_t sleepTenths = powerButton.countdown(uiNow);
  const bool updateSleepCountdown = sleepTenths != shownSleepTenths;
  if (stateChanged || animateBeacon || refreshRssi || refreshBattery ||
      updateSleepCountdown) {
    const bool outletLayoutChanged = !receiveOnly && bool(sleepTenths) != bool(shownSleepTenths);
    const bool footerOnly = !stateChanged && !animateBeacon && !outletLayoutChanged;
    const bool waveOnly = animateBeacon && !stateChanged && !outletLayoutChanged && !updateSleepCountdown;
    renderStatus(screen, animation, nullptr, footerOnly, sleepTenths, waveOnly);
    shownSleepTenths = sleepTenths;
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
  }
  delay(2);
}
