#include <Arduino.h>

#include "display_driver.h"
#include "wizard_game.h"
#include "wizard_ui.h"

namespace {
WizardGameState gameState;
}  // namespace

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("[WizardCYD] Booting...");

  const bool loaded = loadGameState(gameState);
  Serial.printf("[WizardCYD] NVS loaded=%d active=%d players=%u round=%u brightness=%u%%\n",
                loaded ? 1 : 0,
                gameState.gameActive ? 1 : 0,
                gameState.playerCount,
                gameState.currentRound,
                gameState.brightnessPercent);

  initDisplayAndTouch(gameState.brightnessPercent);
  initWizardUi(gameState);

  Serial.printf("[WizardCYD] Ready (players=%u, round=%u, freeHeap=%lu)\n",
                gameState.playerCount,
                gameState.currentRound,
                static_cast<unsigned long>(ESP.getFreeHeap()));
}

void loop() {
  pollDisplay();
  delay(5);
}
