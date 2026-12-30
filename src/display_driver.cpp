#include "display_driver.h"

#include <Arduino.h>
#include "Setup501_ST7789.h"
#include <TFT_eSPI.h>
#include <lvgl.h>

#ifndef TOUCH_CALDATA
#define TOUCH_CALDATA 275, 3620, 264, 3532, 7
#endif

namespace {

constexpr uint8_t kTouchClkPin = 25;
constexpr uint8_t kTouchMosiPin = 32;
constexpr uint8_t kTouchMisoPin = 39;
constexpr uint8_t kTouchCsPin = 33;
constexpr uint8_t kTouchIrqPin = 36;
constexpr uint32_t kTouchSpiFrequency = 2500000;
constexpr uint16_t kTouchThreshold = 250;
constexpr uint8_t kTouchSamples = 3;
constexpr bool kTouchFlipX = true;
constexpr bool kTouchFlipY = true;

constexpr uint8_t kBacklightLevels[] = {25, 50, 75, 100};

TFT_eSPI tft;
SPIClass touchSpi(HSPI);

lv_disp_draw_buf_t drawBuffer;
lv_color_t drawBuffer1[kScreenWidth * 16];
lv_color_t drawBuffer2[kScreenWidth * 16];

uint8_t currentBrightness = 75;

uint8_t backlightDutyFromPercent(uint8_t percent) {
  const uint8_t clamped = min<uint8_t>(percent, 100);
  const uint8_t duty = static_cast<uint8_t>((static_cast<uint16_t>(clamped) * 255U) / 100U);
  return TFT_BACKLIGHT_ON == HIGH ? duty : static_cast<uint8_t>(255U - duty);
}

int32_t touchCalX0() {
  constexpr uint16_t calData[] = {TOUCH_CALDATA};
  return static_cast<int32_t>(calData[0]);
}

int32_t touchCalX1() {
  constexpr uint16_t calData[] = {TOUCH_CALDATA};
  return static_cast<int32_t>(calData[1]);
}

int32_t touchCalY0() {
  constexpr uint16_t calData[] = {TOUCH_CALDATA};
  return static_cast<int32_t>(calData[2]);
}

int32_t touchCalY1() {
  constexpr uint16_t calData[] = {TOUCH_CALDATA};
  return static_cast<int32_t>(calData[3]);
}

uint8_t touchCalFlags() {
  constexpr uint16_t calData[] = {TOUCH_CALDATA};
  return static_cast<uint8_t>(calData[4]);
}

void beginTouchTransaction() {
  touchSpi.beginTransaction(SPISettings(kTouchSpiFrequency, MSBFIRST, SPI_MODE0));
  digitalWrite(kTouchCsPin, LOW);
}

void endTouchTransaction() {
  digitalWrite(kTouchCsPin, HIGH);
  touchSpi.endTransaction();
}

uint16_t readTouchPressure() {
  beginTouchTransaction();
  int16_t z = 0x0FFF;
  touchSpi.transfer(0xB0);
  z += touchSpi.transfer16(0xC0) >> 3;
  z -= touchSpi.transfer16(0x00) >> 3;
  endTouchTransaction();

  if (z == 4095) {
    z = 0;
  }
  return static_cast<uint16_t>(max<int16_t>(z, 0));
}

void readTouchRaw(uint16_t &x, uint16_t &y) {
  beginTouchTransaction();

  touchSpi.transfer(0xD0);
  touchSpi.transfer(0);
  touchSpi.transfer(0xD0);
  touchSpi.transfer(0);
  touchSpi.transfer(0xD0);
  touchSpi.transfer(0);
  touchSpi.transfer(0xD0);

  uint16_t tmp = touchSpi.transfer(0);
  tmp <<= 5;
  tmp |= 0x1F & (touchSpi.transfer(0x90) >> 3);
  x = tmp;

  touchSpi.transfer(0);
  touchSpi.transfer(0x90);
  touchSpi.transfer(0);
  touchSpi.transfer(0x90);
  touchSpi.transfer(0);
  touchSpi.transfer(0x90);

  tmp = touchSpi.transfer(0);
  tmp <<= 5;
  tmp |= 0x1F & (touchSpi.transfer(0) >> 3);
  y = tmp;

  endTouchTransaction();
}

void convertTouchToScreen(uint16_t rawX, uint16_t rawY, uint16_t &screenX, uint16_t &screenY) {
  const bool rotate = (touchCalFlags() & 0x01) != 0;
  const bool invertX = ((touchCalFlags() & 0x02) != 0) ^ kTouchFlipX;
  const bool invertY = ((touchCalFlags() & 0x04) != 0) ^ kTouchFlipY;

  const int32_t calX0 = touchCalX0();
  const int32_t calX1 = max<int32_t>(touchCalX1(), 1);
  const int32_t calY0 = touchCalY0();
  const int32_t calY1 = max<int32_t>(touchCalY1(), 1);

  int32_t mappedX = 0;
  int32_t mappedY = 0;

  if (!rotate) {
    mappedX = ((static_cast<int32_t>(rawX) - calX0) * static_cast<int32_t>(kScreenWidth)) / calX1;
    mappedY = ((static_cast<int32_t>(rawY) - calY0) * static_cast<int32_t>(kScreenHeight)) / calY1;
  } else {
    mappedX = ((static_cast<int32_t>(rawY) - calX0) * static_cast<int32_t>(kScreenWidth)) / calX1;
    mappedY = ((static_cast<int32_t>(rawX) - calY0) * static_cast<int32_t>(kScreenHeight)) / calY1;
  }

  if (invertX) {
    mappedX = static_cast<int32_t>(kScreenWidth) - mappedX;
  }
  if (invertY) {
    mappedY = static_cast<int32_t>(kScreenHeight) - mappedY;
  }

  screenX = static_cast<uint16_t>(constrain(mappedX, 0, static_cast<int32_t>(kScreenWidth) - 1));
  screenY = static_cast<uint16_t>(constrain(mappedY, 0, static_cast<int32_t>(kScreenHeight) - 1));
}

bool readTouchPoint(uint16_t &x, uint16_t &y) {
  if (digitalRead(kTouchIrqPin) == HIGH) {
    return false;
  }

  uint32_t sumX = 0;
  uint32_t sumY = 0;
  uint8_t validSamples = 0;

  for (uint8_t i = 0; i < kTouchSamples; i++) {
    if (readTouchPressure() <= kTouchThreshold) {
      continue;
    }

    uint16_t rawX = 0;
    uint16_t rawY = 0;
    readTouchRaw(rawX, rawY);

    sumX += rawX;
    sumY += rawY;
    validSamples++;
    delay(1);
  }

  if (validSamples == 0) {
    return false;
  }

  const uint16_t avgRawX = static_cast<uint16_t>(sumX / validSamples);
  const uint16_t avgRawY = static_cast<uint16_t>(sumY / validSamples);
  convertTouchToScreen(avgRawX, avgRawY, x, y);
  return true;
}

void displayFlush(lv_disp_drv_t *disp, const lv_area_t *area, lv_color_t *colorP) {
  const uint32_t width = static_cast<uint32_t>(area->x2 - area->x1 + 1);
  const uint32_t height = static_cast<uint32_t>(area->y2 - area->y1 + 1);

  tft.startWrite();
  tft.setAddrWindow(area->x1, area->y1, width, height);
  tft.pushColors(reinterpret_cast<uint16_t *>(&colorP->full), width * height, true);
  tft.endWrite();

  lv_disp_flush_ready(disp);
}

void touchRead(lv_indev_drv_t *indev, lv_indev_data_t *data) {
  static_cast<void>(indev);
  uint16_t x = 0;
  uint16_t y = 0;

  if (readTouchPoint(x, y)) {
    data->state = LV_INDEV_STATE_PR;
    data->point.x = static_cast<lv_coord_t>(x);
    data->point.y = static_cast<lv_coord_t>(y);
  } else {
    data->state = LV_INDEV_STATE_REL;
  }
}

}  // namespace

void initDisplayAndTouch(uint8_t initialBrightnessPercent) {
  pinMode(TFT_BL, OUTPUT);
  pinMode(kTouchCsPin, OUTPUT);
  digitalWrite(kTouchCsPin, HIGH);
  pinMode(kTouchIrqPin, INPUT);
  touchSpi.begin(kTouchClkPin, kTouchMisoPin, kTouchMosiPin, kTouchCsPin);

  tft.begin();
  digitalWrite(TFT_BL, TFT_BACKLIGHT_ON == HIGH ? LOW : HIGH);
  tft.setRotation(1);
  tft.fillScreen(TFT_BLACK);
  currentBrightness = static_cast<uint8_t>(constrain(initialBrightnessPercent, 10, 100));

  lv_init();
  lv_disp_draw_buf_init(&drawBuffer, drawBuffer1, drawBuffer2, kScreenWidth * 16);

  static lv_disp_drv_t displayDriver;
  lv_disp_drv_init(&displayDriver);
  displayDriver.hor_res = kScreenWidth;
  displayDriver.ver_res = kScreenHeight;
  displayDriver.flush_cb = displayFlush;
  displayDriver.draw_buf = &drawBuffer;
  lv_disp_drv_register(&displayDriver);

  static lv_indev_drv_t inputDriver;
  lv_indev_drv_init(&inputDriver);
  inputDriver.type = LV_INDEV_TYPE_POINTER;
  inputDriver.read_cb = touchRead;
  lv_indev_drv_register(&inputDriver);
}

void enableDisplayBacklight() {
  lv_refr_now(nullptr);
  setBacklightBrightness(currentBrightness);
}

void setBacklightBrightness(uint8_t percent) {
  currentBrightness = static_cast<uint8_t>(constrain(percent, 10, 100));
  analogWrite(TFT_BL, backlightDutyFromPercent(currentBrightness));
}

uint8_t getBacklightBrightness() {
  return currentBrightness;
}

uint8_t nextBacklightStep(uint8_t currentPercent, int8_t direction) {
  const uint8_t count = sizeof(kBacklightLevels) / sizeof(kBacklightLevels[0]);
  if (direction > 0) {
    for (uint8_t i = 0; i < count; i++) {
      if (kBacklightLevels[i] > currentPercent) {
        return kBacklightLevels[i];
      }
    }
    return kBacklightLevels[count - 1];
  }
  for (int8_t i = static_cast<int8_t>(count) - 1; i >= 0; i--) {
    if (kBacklightLevels[i] < currentPercent) {
      return kBacklightLevels[i];
    }
  }
  return kBacklightLevels[0];
}

void pollDisplay() {
  lv_timer_handler();
}
