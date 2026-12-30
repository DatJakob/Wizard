#include "wizard_game.h"

#include <Arduino.h>
#include <Preferences.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

constexpr uint32_t kStorageMagic = 0x57495A31UL;  // "WIZ1"
constexpr uint16_t kStorageVersion = 1;
constexpr char kPrefsNamespace[] = "wizard_cyd";
constexpr char kPrefsStateKey[] = "state";
constexpr char kPrefsNamesKey[] = "names";

struct PersistedState {
  uint32_t magic;
  uint16_t version;
  uint16_t reserved;
  WizardGameState state;
  uint32_t checksum;
};

struct PersistedNames {
  uint32_t magic;
  uint16_t version;
  uint16_t reserved;
  char playerNames[kMaxPlayers][kMaxNameLen + 1];
  uint32_t checksum;
};

uint32_t computeChecksum(const uint8_t *data, size_t len) {
  uint32_t hash = 2166136261UL;
  for (size_t i = 0; i < len; i++) {
    hash ^= static_cast<uint32_t>(data[i]);
    hash *= 16777619UL;
  }
  return hash;
}

void resetRounds(WizardGameState &state) {
  for (uint8_t r = 0; r < kMaxRounds; r++) {
    for (uint8_t p = 0; p < kMaxPlayers; p++) {
      state.rounds[r].bid[p] = -1;
      state.rounds[r].tricks[p] = -1;
    }
    state.rounds[r].bidsEntered = false;
    state.rounds[r].completed = false;
  }
}

void sanitizeState(WizardGameState &state) {
  if (state.playerCount < kMinPlayers || state.playerCount > kMaxPlayers) {
    state.playerCount = 4;
  }
  const uint8_t maxR = maxRoundsForPlayers(state.playerCount);
  if (state.currentRound < 1) {
    state.currentRound = 1;
  } else if (state.currentRound > maxR) {
    state.currentRound = maxR;
  }
  if (state.firstDealer >= state.playerCount) {
    state.firstDealer = 0;
  }
  if (state.brightnessPercent < 10 || state.brightnessPercent > 100) {
    state.brightnessPercent = 75;
  }
  for (uint8_t p = 0; p < kMaxPlayers; p++) {
    state.playerNames[p][kMaxNameLen] = '\0';
    if (state.playerNames[p][0] == '\0') {
      snprintf(state.playerNames[p], kMaxNameLen + 1, "Sp %u", p + 1);
    }
  }
}

}  // namespace

void initDefaultGameState(WizardGameState &state) {
  std::memset(&state, 0, sizeof(state));
  state.playerCount = 4;
  for (uint8_t p = 0; p < kMaxPlayers; p++) {
    snprintf(state.playerNames[p], kMaxNameLen + 1, "Sp %u", p + 1);
  }
  state.currentRound = 1;
  state.phase = RoundPhase::kBidding;
  state.forbidExactBidSum = false;
  state.firstDealer = 0;
  state.gameActive = false;
  state.brightnessPercent = 75;
  resetRounds(state);
}

uint8_t maxRoundsForPlayers(uint8_t playerCount) {
  if (playerCount < kMinPlayers) {
    playerCount = kMinPlayers;
  }
  if (playerCount > kMaxPlayers) {
    playerCount = kMaxPlayers;
  }
  return static_cast<uint8_t>(60 / playerCount);
}

int16_t calculateRoundDelta(int8_t bid, int8_t tricks) {
  if (bid < 0 || tricks < 0) {
    return 0;
  }
  if (bid == tricks) {
    return static_cast<int16_t>(20 + 10 * tricks);
  }
  return static_cast<int16_t>(-10 * std::abs(bid - tricks));
}

int16_t getCumulativeScore(const WizardGameState &state, uint8_t playerIdx, uint8_t upToRound1Based) {
  if (playerIdx >= kMaxPlayers || upToRound1Based == 0) {
    return 0;
  }
  const uint8_t maxR = maxRoundsForPlayers(state.playerCount);
  if (upToRound1Based > maxR) {
    upToRound1Based = maxR;
  }
  int16_t total = 0;
  for (uint8_t r = 0; r < upToRound1Based; r++) {
    if (state.rounds[r].completed) {
      total += calculateRoundDelta(state.rounds[r].bid[playerIdx], state.rounds[r].tricks[playerIdx]);
    }
  }
  return total;
}

uint8_t getDealerForRound(const WizardGameState &state, uint8_t round1Based) {
  if (state.playerCount == 0 || round1Based == 0) {
    return 0;
  }
  return static_cast<uint8_t>((state.firstDealer + round1Based - 1) % state.playerCount);
}

uint8_t getFirstBidderForRound(const WizardGameState &state, uint8_t round1Based) {
  if (state.playerCount == 0) {
    return 0;
  }
  return static_cast<uint8_t>((getDealerForRound(state, round1Based) + 1) % state.playerCount);
}

bool isDefaultPlayerName(uint8_t playerIdx, const char *name) {
  char expected[kMaxNameLen + 1];
  snprintf(expected, sizeof(expected), "Sp %u", playerIdx + 1);
  return std::strcmp(name, expected) == 0;
}

void startNewGame(WizardGameState &state, uint8_t playerCount, bool forbidExactBidSum) {
  if (playerCount < kMinPlayers) {
    playerCount = kMinPlayers;
  }
  if (playerCount > kMaxPlayers) {
    playerCount = kMaxPlayers;
  }
  state.playerCount = playerCount;
  state.forbidExactBidSum = forbidExactBidSum;
  state.currentRound = 1;
  state.phase = RoundPhase::kBidding;
  state.firstDealer = 0;
  state.gameActive = true;
  resetRounds(state);
}

void commitRoundBids(WizardGameState &state, uint8_t round1Based, const int8_t bids[kMaxPlayers]) {
  const uint8_t maxR = maxRoundsForPlayers(state.playerCount);
  if (round1Based < 1 || round1Based > maxR) {
    return;
  }
  RoundData &rd = state.rounds[round1Based - 1];
  for (uint8_t p = 0; p < state.playerCount; p++) {
    rd.bid[p] = bids[p];
  }
  rd.bidsEntered = true;
  if (round1Based == state.currentRound && state.phase == RoundPhase::kBidding) {
    state.phase = RoundPhase::kScoring;
  }
}

void commitRoundTricks(WizardGameState &state, uint8_t round1Based, const int8_t tricks[kMaxPlayers]) {
  const uint8_t maxR = maxRoundsForPlayers(state.playerCount);
  if (round1Based < 1 || round1Based > maxR) {
    return;
  }
  RoundData &rd = state.rounds[round1Based - 1];
  for (uint8_t p = 0; p < state.playerCount; p++) {
    rd.tricks[p] = tricks[p];
  }
  rd.completed = true;
  if (round1Based == state.currentRound && state.phase != RoundPhase::kGameOver) {
    if (state.currentRound < maxR) {
      state.currentRound++;
      state.phase = RoundPhase::kBidding;
    } else {
      state.phase = RoundPhase::kGameOver;
    }
  }
}

uint8_t computeStandings(const WizardGameState &state, PlayerStanding out[kMaxPlayers]) {
  const uint8_t maxR = maxRoundsForPlayers(state.playerCount);
  const uint8_t count = state.playerCount;

  for (uint8_t p = 0; p < count; p++) {
    out[p].playerIdx = p;
    out[p].rank = 1;
    out[p].score = 0;
    out[p].hits = 0;
    out[p].roundsPlayed = 0;
    for (uint8_t r = 0; r < maxR; r++) {
      if (state.rounds[r].completed) {
        out[p].roundsPlayed++;
        out[p].score += calculateRoundDelta(state.rounds[r].bid[p], state.rounds[r].tricks[p]);
        if (state.rounds[r].bid[p] == state.rounds[r].tricks[p]) {
          out[p].hits++;
        }
      }
    }
  }

  // Insertion sort descending by score, then hits, then playerIdx
  for (uint8_t i = 1; i < count; i++) {
    const PlayerStanding key = out[i];
    int8_t j = static_cast<int8_t>(i) - 1;
    while (j >= 0 &&
           (out[j].score < key.score ||
            (out[j].score == key.score && out[j].hits < key.hits) ||
            (out[j].score == key.score && out[j].hits == key.hits && out[j].playerIdx > key.playerIdx))) {
      out[j + 1] = out[j];
      j--;
    }
    out[j + 1] = key;
  }

  for (uint8_t i = 0; i < count; i++) {
    if (i > 0 && out[i].score == out[i - 1].score && out[i].hits == out[i - 1].hits) {
      out[i].rank = out[i - 1].rank;
    } else {
      out[i].rank = static_cast<uint8_t>(i + 1);
    }
  }

  return count;
}

bool loadGameState(WizardGameState &state) {
  initDefaultGameState(state);

  Preferences prefs;
  if (!prefs.begin(kPrefsNamespace, true)) {
    return false;
  }

  bool loadedState = false;
  const size_t stateLen = prefs.getBytesLength(kPrefsStateKey);
  if (stateLen == sizeof(PersistedState)) {
    PersistedState persisted;
    if (prefs.getBytes(kPrefsStateKey, &persisted, sizeof(persisted)) == sizeof(persisted)) {
      const uint32_t expected = computeChecksum(
          reinterpret_cast<const uint8_t *>(&persisted.state), sizeof(persisted.state));
      if (persisted.magic == kStorageMagic &&
          persisted.version == kStorageVersion &&
          persisted.checksum == expected) {
        state = persisted.state;
        sanitizeState(state);
        loadedState = true;
      }
    }
  }

  if (!loadedState) {
    const size_t namesLen = prefs.getBytesLength(kPrefsNamesKey);
    if (namesLen == sizeof(PersistedNames)) {
      PersistedNames persistedNames;
      if (prefs.getBytes(kPrefsNamesKey, &persistedNames, sizeof(persistedNames)) == sizeof(persistedNames)) {
        const uint32_t expected = computeChecksum(
            reinterpret_cast<const uint8_t *>(persistedNames.playerNames), sizeof(persistedNames.playerNames));
        if (persistedNames.magic == kStorageMagic &&
            persistedNames.version == kStorageVersion &&
            persistedNames.checksum == expected) {
          std::memcpy(state.playerNames, persistedNames.playerNames, sizeof(state.playerNames));
          sanitizeState(state);
        }
      }
    }
  }

  prefs.end();
  return loadedState;
}

bool saveGameState(const WizardGameState &state) {
  Preferences prefs;
  if (!prefs.begin(kPrefsNamespace, false)) {
    return false;
  }

  PersistedState persisted;
  persisted.magic = kStorageMagic;
  persisted.version = kStorageVersion;
  persisted.reserved = 0;
  persisted.state = state;
  persisted.checksum = computeChecksum(
      reinterpret_cast<const uint8_t *>(&persisted.state), sizeof(persisted.state));

  const size_t writtenState = prefs.putBytes(kPrefsStateKey, &persisted, sizeof(persisted));

  PersistedNames persistedNames;
  persistedNames.magic = kStorageMagic;
  persistedNames.version = kStorageVersion;
  persistedNames.reserved = 0;
  std::memcpy(persistedNames.playerNames, state.playerNames, sizeof(persistedNames.playerNames));
  persistedNames.checksum = computeChecksum(
      reinterpret_cast<const uint8_t *>(persistedNames.playerNames), sizeof(persistedNames.playerNames));

  const size_t writtenNames = prefs.putBytes(kPrefsNamesKey, &persistedNames, sizeof(persistedNames));
  prefs.end();

  return writtenState == sizeof(persisted) && writtenNames == sizeof(persistedNames);
}
