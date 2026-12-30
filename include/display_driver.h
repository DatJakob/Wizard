#pragma once

#include <stdint.h>

constexpr uint16_t kScreenWidth = 320;
constexpr uint16_t kScreenHeight = 240;

void initDisplayAndTouch(uint8_t initialBrightnessPercent);
void enableDisplayBacklight();
void setBacklightBrightness(uint8_t percent);
uint8_t getBacklightBrightness();
uint8_t nextBacklightStep(uint8_t currentPercent, int8_t direction);
void pollDisplay();
