#pragma once

#include <stdint.h>

constexpr uint8_t kMinPlayers = 3;
constexpr uint8_t kMaxPlayers = 6;
constexpr uint8_t kMaxRounds = 20;
constexpr uint8_t kMaxNameLen = 8;

struct RoundData {
  int8_t bid[kMaxPlayers];     // -1 = unset
  int8_t tricks[kMaxPlayers];  // -1 = unset
  bool bidsEntered;
  bool completed;
};

enum class RoundPhase : uint8_t {
  kBidding = 0,
  kScoring = 1,
  kGameOver = 2,
};

struct WizardGameState {
  uint8_t playerCount;
  char playerNames[kMaxPlayers][kMaxNameLen + 1];
  uint8_t currentRound;  // 1-based: 1..maxRounds
  RoundPhase phase;
  bool forbidExactBidSum;
  uint8_t firstDealer;
  bool gameActive;
  uint8_t brightnessPercent;
  RoundData rounds[kMaxRounds];
};

struct PlayerStanding {
  uint8_t playerIdx;
  uint8_t rank;  // 1-based, ties share rank
  int16_t score;
  uint8_t hits;
  uint8_t roundsPlayed;
};

void initDefaultGameState(WizardGameState &state);
uint8_t maxRoundsForPlayers(uint8_t playerCount);
int16_t calculateRoundDelta(int8_t bid, int8_t tricks);
int16_t getCumulativeScore(const WizardGameState &state, uint8_t playerIdx, uint8_t upToRound1Based);
uint8_t getDealerForRound(const WizardGameState &state, uint8_t round1Based);
uint8_t getFirstBidderForRound(const WizardGameState &state, uint8_t round1Based);
bool isDefaultPlayerName(uint8_t playerIdx, const char *name);
void startNewGame(WizardGameState &state, uint8_t playerCount, bool forbidExactBidSum);
void commitRoundBids(WizardGameState &state, uint8_t round1Based, const int8_t bids[kMaxPlayers]);
void commitRoundTricks(WizardGameState &state, uint8_t round1Based, const int8_t tricks[kMaxPlayers]);
uint8_t computeStandings(const WizardGameState &state, PlayerStanding out[kMaxPlayers]);

bool loadGameState(WizardGameState &state);
bool saveGameState(const WizardGameState &state);
