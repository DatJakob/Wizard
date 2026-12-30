#include "wizard_ui.h"

#include "display_driver.h"

#include <Arduino.h>
#include <lvgl.h>
#include <cstdio>
#include <cstring>

namespace {

// Color palette (paper scorepad meets crisp navy/gold Wizard theme)
constexpr uint32_t kColNavy = 0x1B365D;
constexpr uint32_t kColNavyDark = 0x122440;
constexpr uint32_t kColSlateBar = 0x1E293B;
constexpr uint32_t kColSlateHeader = 0x334155;
constexpr uint32_t kColPaperBg = 0xF8FAFC;
constexpr uint32_t kColRowOdd = 0xFFFFFF;
constexpr uint32_t kColRowEven = 0xE5EAF0;
constexpr uint32_t kColRowActive = 0xFEF3C7;
constexpr uint32_t kColHeaderBg = 0xE2E8F0;
constexpr uint32_t kColGridBorder = 0x475569;
constexpr uint32_t kColSubBorder = 0x94A3B8;
constexpr uint32_t kColTextDark = 0x0F172A;
constexpr uint32_t kColTextMuted = 0x475569;
constexpr uint32_t kColWhite = 0xFFFFFF;

constexpr uint32_t kColGold = 0xF59E0B;
constexpr uint32_t kColGoldDark = 0xD97706;
constexpr uint32_t kColBlue = 0x2563EB;
constexpr uint32_t kColBlueDark = 0x1D4ED8;
constexpr uint32_t kColBlueBg = 0xDBEAFE;
constexpr uint32_t kColBlueText = 0x1E40AF;
constexpr uint32_t kColGreen = 0x16A34A;
constexpr uint32_t kColGreenDark = 0x15803D;
constexpr uint32_t kColGreenBg = 0xDCFCE7;
constexpr uint32_t kColGreenText = 0x166534;
constexpr uint32_t kColRed = 0xDC2626;
constexpr uint32_t kColRedBg = 0xFEE2E2;
constexpr uint32_t kColRedText = 0x991B1B;

// 4-tier left margin shading matching the classic Wizard paper block
constexpr uint32_t kColMarginTier1 = 0xF1F5F9;  // Rounds 1-10
constexpr uint32_t kColMarginTier2 = 0xCBD5E1;  // Rounds 11-12
constexpr uint32_t kColMarginTier3 = 0x94A3B8;  // Rounds 13-15
constexpr uint32_t kColMarginTier4 = 0x475569;  // Rounds 16-20

constexpr lv_coord_t kScorepadTopH = 28;
constexpr lv_coord_t kScorepadHeaderH = 24;
constexpr lv_coord_t kScorepadGridY = kScorepadTopH + kScorepadHeaderH;  // 52
constexpr lv_coord_t kScorepadRowH = 22;
constexpr uint8_t kVisibleRows = 7;
constexpr lv_coord_t kScorepadGridH = kVisibleRows * kScorepadRowH;  // 154
constexpr lv_coord_t kMarginColW = 24;
constexpr lv_coord_t kScorepadBottomY = 206;
constexpr lv_coord_t kScorepadBottomH = 34;
constexpr uint8_t kKbCharCount = 26;
constexpr uint8_t kMaxEntryNums = kMaxRounds + 1;  // 0..20

enum class ScreenId : uint8_t {
  kScorepad = 0,
  kEntry = 1,
  kNameEditor = 2,
  kSetup = 3,
  kRankings = 4,
};

enum class EntryMode : uint8_t {
  kBids = 0,
  kTricks = 1,
};

// Shared lightweight styles (reduces per-object LVGL RAM dramatically)
lv_style_t gStyleCellBase;
lv_style_t gStyleScore14;
lv_style_t gStyleScore12;
lv_style_t gStyleBid;
lv_style_t gStyleMargin;

WizardGameState *gState = nullptr;
ScreenId gCurrentScreen = ScreenId::kScorepad;
ScreenId gNameReturnScreen = ScreenId::kSetup;

// Setup draft state
uint8_t gSetupPlayerCount = 4;
bool gSetupForbidExactSum = false;

// Entry screen draft state
uint8_t gEntryRound = 1;
EntryMode gEntryMode = EntryMode::kBids;
uint8_t gEntrySelectedPlayer = 0;
int8_t gEntryDraft[kMaxPlayers];
bool gEntryIsEditingExisting = false;

// Name editor state
uint8_t gEditingPlayerIdx = 0;
char gNameBuffer[kMaxNameLen + 1];
bool gNameShift = true;
bool gNameNumbers = false;
bool gNameClearOnFirstKey = false;
char gKbChars[kKbCharCount];

// Options overlay state
bool gOptionsResetArmed = false;

// Screen roots
lv_obj_t *gScorepadScreen = nullptr;
lv_obj_t *gEntryScreen = nullptr;
lv_obj_t *gNameScreen = nullptr;
lv_obj_t *gSetupScreen = nullptr;
lv_obj_t *gRankingsScreen = nullptr;
lv_obj_t *gOptionsOverlay = nullptr;

// Scorepad widgets (virtualized 7-row window)
lv_obj_t *gSpTitleRoundLabel = nullptr;
lv_obj_t *gSpHeaderRow = nullptr;
lv_obj_t *gSpHeaderBoxes[kMaxPlayers] = {};
lv_obj_t *gSpHeaderLabels[kMaxPlayers] = {};
lv_obj_t *gSpDealerBars[kMaxPlayers] = {};
lv_obj_t *gSpGridCont = nullptr;
lv_obj_t *gSpRowObjs[kVisibleRows] = {};
lv_obj_t *gSpMarginLabels[kVisibleRows] = {};
lv_obj_t *gSpScoreLabels[kVisibleRows][kMaxPlayers] = {};
lv_obj_t *gSpBidLabels[kVisibleRows][kMaxPlayers] = {};
lv_obj_t *gSpUpBtn = nullptr;
lv_obj_t *gSpDownBtn = nullptr;
lv_obj_t *gSpCtaBtn = nullptr;
lv_obj_t *gSpCtaLabel = nullptr;
uint8_t gSpBuiltPlayerCount = 0;
uint8_t gSpTopRow = 0;

// Entry widgets (pre-allocated once, repositioned/updated in place)
lv_obj_t *gEntryTopBar = nullptr;
lv_obj_t *gEntryTitleLabel = nullptr;
lv_obj_t *gEntryModeSwitchBtn = nullptr;
lv_obj_t *gEntryModeSwitchLabel = nullptr;
lv_obj_t *gEntrySumLabel = nullptr;
lv_obj_t *gEntryPlayerStrip = nullptr;
lv_obj_t *gEntryPlayerCards[kMaxPlayers] = {};
lv_obj_t *gEntryPlayerNameLbls[kMaxPlayers] = {};
lv_obj_t *gEntryPlayerValLbls[kMaxPlayers] = {};
lv_obj_t *gEntryPlayerBidLbls[kMaxPlayers] = {};
lv_obj_t *gEntryNumGrid = nullptr;
lv_obj_t *gEntryNumBtns[kMaxEntryNums] = {};
lv_obj_t *gEntryNumLbls[kMaxEntryNums] = {};
lv_obj_t *gEntryStatusLabel = nullptr;
lv_obj_t *gEntrySaveBtn = nullptr;
lv_obj_t *gEntrySaveLabel = nullptr;

// Name editor widgets (pre-allocated once, updated in place)
lv_obj_t *gNamePreviewLabel = nullptr;
lv_obj_t *gNameKeyContainer = nullptr;
lv_obj_t *gKbCharBtns[kKbCharCount] = {};
lv_obj_t *gKbCharLabels[kKbCharCount] = {};
lv_obj_t *gKbShiftBtn = nullptr;
lv_obj_t *gKbShiftLabel = nullptr;
lv_obj_t *gKbModeBtn = nullptr;
lv_obj_t *gKbModeLabel = nullptr;

// Setup widgets
lv_obj_t *gSetupResumeBtn = nullptr;
lv_obj_t *gSetupCountBtns[4] = {};
lv_obj_t *gSetupRoundsHintLabel = nullptr;
lv_obj_t *gSetupNameBtns[kMaxPlayers] = {};
lv_obj_t *gSetupNameLabels[kMaxPlayers] = {};
lv_obj_t *gSetupRuleBtn = nullptr;
lv_obj_t *gSetupRuleLabel = nullptr;

// Rankings widgets (pre-allocated once, updated in place)
lv_obj_t *gRankTitleLabel = nullptr;
lv_obj_t *gRankRows[kMaxPlayers] = {};
lv_obj_t *gRankPosLbls[kMaxPlayers] = {};
lv_obj_t *gRankNameLbls[kMaxPlayers] = {};
lv_obj_t *gRankHitsLbls[kMaxPlayers] = {};
lv_obj_t *gRankScoreLbls[kMaxPlayers] = {};

// Options widgets
lv_obj_t *gOptBrightnessLabel = nullptr;
lv_obj_t *gOptRuleBtn = nullptr;
lv_obj_t *gOptRuleLabel = nullptr;
lv_obj_t *gOptDealerLabel = nullptr;
lv_obj_t *gOptResetBtn = nullptr;
lv_obj_t *gOptResetLabel = nullptr;

// Forward declarations
void showScreen(ScreenId id);
void refreshScorepad(bool autoScroll = false);
void layoutEntryWidgets();
void refreshEntryUi();
void updateKeyboardLabels();
void refreshNamePreview();
void refreshSetupUi();
void refreshRankingsUi();
void refreshOptionsUi();

void initStyles() {
  lv_style_init(&gStyleCellBase);
  lv_style_set_bg_opa(&gStyleCellBase, LV_OPA_COVER);
  lv_style_set_border_width(&gStyleCellBase, 1);
  lv_style_set_border_side(&gStyleCellBase,
                           static_cast<lv_border_side_t>(LV_BORDER_SIDE_BOTTOM | LV_BORDER_SIDE_RIGHT));
  lv_style_set_radius(&gStyleCellBase, 0);
  lv_style_set_text_align(&gStyleCellBase, LV_TEXT_ALIGN_CENTER);
  lv_style_set_pad_left(&gStyleCellBase, 0);
  lv_style_set_pad_right(&gStyleCellBase, 0);
  lv_style_set_pad_bottom(&gStyleCellBase, 0);

  lv_style_init(&gStyleScore14);
  lv_style_set_text_font(&gStyleScore14, &lv_font_montserrat_14);
  lv_style_set_pad_top(&gStyleScore14, 3);
  lv_style_set_border_color(&gStyleScore14, lv_color_hex(kColSubBorder));

  lv_style_init(&gStyleScore12);
  lv_style_set_text_font(&gStyleScore12, &lv_font_montserrat_12);
  lv_style_set_pad_top(&gStyleScore12, 4);
  lv_style_set_border_color(&gStyleScore12, lv_color_hex(kColSubBorder));

  lv_style_init(&gStyleBid);
  lv_style_set_text_font(&gStyleBid, &lv_font_montserrat_12);
  lv_style_set_pad_top(&gStyleBid, 4);
  lv_style_set_border_color(&gStyleBid, lv_color_hex(kColGridBorder));

  lv_style_init(&gStyleMargin);
  lv_style_set_text_font(&gStyleMargin, &lv_font_montserrat_12);
  lv_style_set_pad_top(&gStyleMargin, 4);
  lv_style_set_border_color(&gStyleMargin, lv_color_hex(kColGridBorder));
}

// Utility helpers
lv_obj_t *makePlainBox(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, lv_coord_t w, lv_coord_t h,
                       uint32_t bgHex, lv_coord_t radius = 0) {
  lv_obj_t *obj = lv_obj_create(parent);
  lv_obj_remove_style_all(obj);
  lv_obj_set_pos(obj, x, y);
  lv_obj_set_size(obj, w, h);
  lv_obj_set_style_bg_color(obj, lv_color_hex(bgHex), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_radius(obj, radius, LV_PART_MAIN);
  lv_obj_clear_flag(obj, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
  return obj;
}

lv_obj_t *makeButton(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, lv_coord_t w, lv_coord_t h,
                     uint32_t bgHex, const char *text, const lv_font_t *font, uint32_t textHex,
                     lv_coord_t radius = 5, lv_obj_t **labelOut = nullptr) {
  lv_obj_t *btn = lv_btn_create(parent);
  lv_obj_remove_style_all(btn);
  lv_obj_set_pos(btn, x, y);
  lv_obj_set_size(btn, w, h);
  lv_obj_set_style_bg_color(btn, lv_color_hex(bgHex), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_radius(btn, radius, LV_PART_MAIN);
  lv_obj_set_style_bg_opa(btn, LV_OPA_80, LV_PART_MAIN | LV_STATE_PRESSED);
  lv_obj_clear_flag(btn, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_t *lbl = lv_label_create(btn);
  lv_obj_set_style_text_font(lbl, font, LV_PART_MAIN);
  lv_obj_set_style_text_color(lbl, lv_color_hex(textHex), LV_PART_MAIN);
  lv_label_set_text(lbl, text);
  lv_obj_center(lbl);
  if (labelOut != nullptr) {
    *labelOut = lbl;
  }
  return btn;
}

lv_obj_t *makeLabel(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, lv_coord_t w, lv_coord_t h,
                    const char *text, const lv_font_t *font, uint32_t textHex,
                    lv_text_align_t align = LV_TEXT_ALIGN_LEFT) {
  lv_obj_t *lbl = lv_label_create(parent);
  lv_obj_set_pos(lbl, x, y);
  if (w > 0) {
    lv_obj_set_width(lbl, w);
  }
  if (h > 0) {
    lv_obj_set_height(lbl, h);
  }
  lv_obj_set_style_text_font(lbl, font, LV_PART_MAIN);
  lv_obj_set_style_text_color(lbl, lv_color_hex(textHex), LV_PART_MAIN);
  lv_obj_set_style_text_align(lbl, align, LV_PART_MAIN);
  lv_label_set_text(lbl, text);
  return lbl;
}

void formatShortName(const char *src, char *dst, size_t dstSize, uint8_t maxChars) {
  if (dstSize == 0) {
    return;
  }
  size_t len = std::strlen(src);
  if (len > maxChars) {
    len = maxChars;
  }
  if (len >= dstSize) {
    len = dstSize - 1;
  }
  std::memcpy(dst, src, len);
  dst[len] = '\0';
}

uint32_t marginColorForRound(uint8_t round1Based) {
  if (round1Based <= 10) {
    return kColMarginTier1;
  }
  if (round1Based <= 12) {
    return kColMarginTier2;
  }
  if (round1Based <= 15) {
    return kColMarginTier3;
  }
  return kColMarginTier4;
}

void openNameEditor(uint8_t playerIdx, ScreenId returnTo) {
  if (gState == nullptr || playerIdx >= kMaxPlayers) {
    return;
  }
  gEditingPlayerIdx = playerIdx;
  gNameReturnScreen = returnTo;
  std::strncpy(gNameBuffer, gState->playerNames[playerIdx], kMaxNameLen);
  gNameBuffer[kMaxNameLen] = '\0';
  gNameNumbers = false;
  gNameClearOnFirstKey = isDefaultPlayerName(playerIdx, gNameBuffer);
  gNameShift = (std::strlen(gNameBuffer) == 0) || gNameClearOnFirstKey;
  updateKeyboardLabels();
  refreshNamePreview();
  showScreen(ScreenId::kNameEditor);
}

void openEntryScreen(uint8_t round1Based, EntryMode mode, bool editingExisting) {
  if (gState == nullptr) {
    return;
  }
  const uint8_t maxR = maxRoundsForPlayers(gState->playerCount);
  if (round1Based < 1 || round1Based > maxR) {
    return;
  }
  gEntryRound = round1Based;
  gEntryMode = mode;
  gEntryIsEditingExisting = editingExisting;

  const RoundData &rd = gState->rounds[round1Based - 1];
  for (uint8_t p = 0; p < kMaxPlayers; p++) {
    if (mode == EntryMode::kBids) {
      gEntryDraft[p] = rd.bid[p];
    } else {
      gEntryDraft[p] = rd.tricks[p];
    }
  }

  // Pick first unset player starting from first bidder clockwise
  const uint8_t firstBidder = getFirstBidderForRound(*gState, round1Based);
  gEntrySelectedPlayer = firstBidder;
  for (uint8_t i = 0; i < gState->playerCount; i++) {
    const uint8_t p = static_cast<uint8_t>((firstBidder + i) % gState->playerCount);
    if (gEntryDraft[p] < 0) {
      gEntrySelectedPlayer = p;
      break;
    }
  }

  layoutEntryWidgets();
  refreshEntryUi();
  showScreen(ScreenId::kEntry);
}

void openSetupScreen() {
  if (gState == nullptr) {
    return;
  }
  gSetupPlayerCount = gState->playerCount;
  gSetupForbidExactSum = gState->forbidExactBidSum;
  refreshSetupUi();
  showScreen(ScreenId::kSetup);
}

void openOptionsOverlay() {
  gOptionsResetArmed = false;
  refreshOptionsUi();
  lv_obj_clear_flag(gOptionsOverlay, LV_OBJ_FLAG_HIDDEN);
  lv_obj_move_foreground(gOptionsOverlay);
}

void closeOptionsOverlay() {
  gOptionsResetArmed = false;
  lv_obj_add_flag(gOptionsOverlay, LV_OBJ_FLAG_HIDDEN);
}

// ---------- Scorepad Callbacks ----------

void onScorepadMenuClicked(lv_event_t *e) {
  static_cast<void>(e);
  openOptionsOverlay();
}

void onScorepadRankClicked(lv_event_t *e) {
  static_cast<void>(e);
  refreshRankingsUi();
  showScreen(ScreenId::kRankings);
}

void onScorepadNewClicked(lv_event_t *e) {
  static_cast<void>(e);
  openSetupScreen();
}

void onScorepadHeaderClicked(lv_event_t *e) {
  const uint8_t playerIdx = static_cast<uint8_t>(reinterpret_cast<uintptr_t>(lv_event_get_user_data(e)));
  openNameEditor(playerIdx, ScreenId::kScorepad);
}

void onScorepadRowClicked(lv_event_t *e) {
  if (gState == nullptr) {
    return;
  }
  const uint8_t visIdx = static_cast<uint8_t>(reinterpret_cast<uintptr_t>(lv_event_get_user_data(e)));
  const uint8_t maxR = maxRoundsForPlayers(gState->playerCount);
  const uint8_t round1Based = static_cast<uint8_t>(gSpTopRow + visIdx + 1);
  if (round1Based < 1 || round1Based > maxR) {
    return;
  }
  const RoundData &rd = gState->rounds[round1Based - 1];

  if (rd.completed) {
    openEntryScreen(round1Based, EntryMode::kTricks, true);
  } else if (round1Based == gState->currentRound) {
    if (gState->phase == RoundPhase::kBidding) {
      openEntryScreen(round1Based, EntryMode::kBids, false);
    } else if (gState->phase == RoundPhase::kScoring) {
      openEntryScreen(round1Based, EntryMode::kTricks, rd.bidsEntered);
    }
  } else if (rd.bidsEntered) {
    openEntryScreen(round1Based, EntryMode::kBids, true);
  }
}

void onScorepadScrollUp(lv_event_t *e) {
  static_cast<void>(e);
  if (gSpTopRow == 0) {
    return;
  }
  gSpTopRow = (gSpTopRow > 3) ? static_cast<uint8_t>(gSpTopRow - 3) : 0;
  refreshScorepad(false);
}

void onScorepadScrollDown(lv_event_t *e) {
  static_cast<void>(e);
  if (gState == nullptr) {
    return;
  }
  const uint8_t maxR = maxRoundsForPlayers(gState->playerCount);
  const uint8_t maxTop = (maxR > kVisibleRows) ? static_cast<uint8_t>(maxR - kVisibleRows) : 0;
  if (gSpTopRow >= maxTop) {
    return;
  }
  const uint8_t nextTop = static_cast<uint8_t>(gSpTopRow + 3);
  gSpTopRow = (nextTop > maxTop) ? maxTop : nextTop;
  refreshScorepad(false);
}

void onScorepadCtaClicked(lv_event_t *e) {
  static_cast<void>(e);
  if (gState == nullptr) {
    return;
  }
  if (gState->phase == RoundPhase::kBidding) {
    openEntryScreen(gState->currentRound, EntryMode::kBids, false);
  } else if (gState->phase == RoundPhase::kScoring) {
    openEntryScreen(gState->currentRound, EntryMode::kTricks, gState->rounds[gState->currentRound - 1].bidsEntered);
  } else {
    refreshRankingsUi();
    showScreen(ScreenId::kRankings);
  }
}

void rebuildScorepadGrid() {
  if (gState == nullptr || gSpGridCont == nullptr || gSpHeaderRow == nullptr) {
    return;
  }

  lv_obj_clean(gSpHeaderRow);
  lv_obj_clean(gSpGridCont);

  const uint8_t n = gState->playerCount;
  const lv_coord_t availW = kScreenWidth - kMarginColW;  // 296 px
  const lv_coord_t baseColW = static_cast<lv_coord_t>(availW / n);

  // Corner "#" cell (single label with shared style)
  lv_obj_t *corner = lv_label_create(gSpHeaderRow);
  lv_obj_remove_style_all(corner);
  lv_obj_add_style(corner, &gStyleCellBase, LV_PART_MAIN);
  lv_obj_add_style(corner, &gStyleMargin, LV_PART_MAIN);
  lv_obj_set_pos(corner, 0, 0);
  lv_obj_set_size(corner, kMarginColW, kScorepadHeaderH);
  lv_obj_set_style_bg_color(corner, lv_color_hex(kColSlateHeader), LV_PART_MAIN);
  lv_obj_set_style_text_color(corner, lv_color_hex(kColWhite), LV_PART_MAIN);
  lv_obj_set_style_border_side(corner,
                               static_cast<lv_border_side_t>(LV_BORDER_SIDE_BOTTOM | LV_BORDER_SIDE_RIGHT | LV_BORDER_SIDE_TOP),
                               LV_PART_MAIN);
  lv_label_set_text(corner, "#");

  // Player header boxes
  for (uint8_t p = 0; p < kMaxPlayers; p++) {
    gSpHeaderBoxes[p] = nullptr;
    gSpHeaderLabels[p] = nullptr;
    gSpDealerBars[p] = nullptr;
  }

  lv_coord_t curX = kMarginColW;
  for (uint8_t p = 0; p < n; p++) {
    const lv_coord_t colW = (p == n - 1) ? static_cast<lv_coord_t>(kScreenWidth - curX) : baseColW;
    lv_obj_t *hdr = lv_btn_create(gSpHeaderRow);
    lv_obj_remove_style_all(hdr);
    lv_obj_set_pos(hdr, curX, 0);
    lv_obj_set_size(hdr, colW, kScorepadHeaderH);
    lv_obj_set_style_bg_color(hdr, lv_color_hex(kColHeaderBg), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(hdr, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_border_width(hdr, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(hdr, lv_color_hex(kColGridBorder), LV_PART_MAIN);
    lv_obj_set_style_border_side(hdr,
                                 static_cast<lv_border_side_t>(LV_BORDER_SIDE_BOTTOM | LV_BORDER_SIDE_RIGHT | LV_BORDER_SIDE_TOP),
                                 LV_PART_MAIN);
    lv_obj_clear_flag(hdr, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(hdr, onScorepadHeaderClicked, LV_EVENT_CLICKED, reinterpret_cast<void *>(static_cast<uintptr_t>(p)));

    lv_obj_t *bar = makePlainBox(hdr, 0, 0, colW, 3, kColGold);
    lv_obj_add_flag(bar, LV_OBJ_FLAG_HIDDEN);

    lv_obj_t *lbl = lv_label_create(hdr);
    lv_obj_set_width(lbl, colW - 2);
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_12, LV_PART_MAIN);
    lv_obj_set_style_text_color(lbl, lv_color_hex(kColTextDark), LV_PART_MAIN);
    lv_obj_set_style_text_align(lbl, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_label_set_long_mode(lbl, LV_LABEL_LONG_CLIP);
    lv_obj_align(lbl, LV_ALIGN_CENTER, 0, 1);

    gSpHeaderBoxes[p] = hdr;
    gSpHeaderLabels[p] = lbl;
    gSpDealerBars[p] = bar;
    curX += colW;
  }

  for (uint8_t v = 0; v < kVisibleRows; v++) {
    gSpRowObjs[v] = nullptr;
    gSpMarginLabels[v] = nullptr;
    for (uint8_t p = 0; p < kMaxPlayers; p++) {
      gSpScoreLabels[v][p] = nullptr;
      gSpBidLabels[v][p] = nullptr;
    }
  }

  lv_style_t *scoreStyle = (n <= 4) ? &gStyleScore14 : &gStyleScore12;

  // Build ONLY kVisibleRows (7) fixed rows using single-label cells
  for (uint8_t v = 0; v < kVisibleRows; v++) {
    lv_obj_t *row = lv_obj_create(gSpGridCont);
    lv_obj_remove_style_all(row);
    lv_obj_set_pos(row, 0, static_cast<lv_coord_t>(v * kScorepadRowH));
    lv_obj_set_size(row, kScreenWidth, kScorepadRowH);
    lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(row, onScorepadRowClicked, LV_EVENT_CLICKED, reinterpret_cast<void *>(static_cast<uintptr_t>(v)));
    gSpRowObjs[v] = row;

    // Margin round number cell (single label)
    lv_obj_t *mLbl = lv_label_create(row);
    lv_obj_remove_style_all(mLbl);
    lv_obj_add_style(mLbl, &gStyleCellBase, LV_PART_MAIN);
    lv_obj_add_style(mLbl, &gStyleMargin, LV_PART_MAIN);
    lv_obj_set_pos(mLbl, 0, 0);
    lv_obj_set_size(mLbl, kMarginColW, kScorepadRowH);
    lv_obj_clear_flag(mLbl, LV_OBJ_FLAG_CLICKABLE);
    lv_label_set_text(mLbl, "");
    gSpMarginLabels[v] = mLbl;

    curX = kMarginColW;
    for (uint8_t p = 0; p < n; p++) {
      const lv_coord_t colW = (p == n - 1) ? static_cast<lv_coord_t>(kScreenWidth - curX) : baseColW;
      const lv_coord_t bidW = static_cast<lv_coord_t>((colW * 33) / 100);
      const lv_coord_t scoreW = static_cast<lv_coord_t>(colW - bidW);

      // Score cell (single label)
      lv_obj_t *sLbl = lv_label_create(row);
      lv_obj_remove_style_all(sLbl);
      lv_obj_add_style(sLbl, &gStyleCellBase, LV_PART_MAIN);
      lv_obj_add_style(sLbl, scoreStyle, LV_PART_MAIN);
      lv_obj_set_pos(sLbl, curX, 0);
      lv_obj_set_size(sLbl, scoreW, kScorepadRowH);
      lv_obj_clear_flag(sLbl, LV_OBJ_FLAG_CLICKABLE);
      lv_label_set_text(sLbl, "");

      // Bid cell (single label)
      lv_obj_t *bLbl = lv_label_create(row);
      lv_obj_remove_style_all(bLbl);
      lv_obj_add_style(bLbl, &gStyleCellBase, LV_PART_MAIN);
      lv_obj_add_style(bLbl, &gStyleBid, LV_PART_MAIN);
      lv_obj_set_pos(bLbl, static_cast<lv_coord_t>(curX + scoreW), 0);
      lv_obj_set_size(bLbl, bidW, kScorepadRowH);
      lv_obj_clear_flag(bLbl, LV_OBJ_FLAG_CLICKABLE);
      lv_label_set_text(bLbl, "");

      gSpScoreLabels[v][p] = sLbl;
      gSpBidLabels[v][p] = bLbl;
      curX += colW;
    }
  }

  gSpBuiltPlayerCount = n;
  gSpTopRow = 0;
}

void refreshScorepad(bool autoScroll) {
  if (gState == nullptr) {
    return;
  }
  const uint8_t n = gState->playerCount;
  const uint8_t maxR = maxRoundsForPlayers(n);

  if (gSpBuiltPlayerCount != n) {
    rebuildScorepadGrid();
  }

  const uint8_t maxTop = (maxR > kVisibleRows) ? static_cast<uint8_t>(maxR - kVisibleRows) : 0;
  if (autoScroll && gState->phase != RoundPhase::kGameOver) {
    const uint8_t desired = (gState->currentRound > 4) ? static_cast<uint8_t>(gState->currentRound - 4) : 0;
    gSpTopRow = (desired > maxTop) ? maxTop : desired;
  }
  if (gSpTopRow > maxTop) {
    gSpTopRow = maxTop;
  }

  // Top title
  char titleBuf[24];
  if (gState->phase == RoundPhase::kGameOver) {
    snprintf(titleBuf, sizeof(titleBuf), "ENDE (%u R)", maxR);
  } else {
    snprintf(titleBuf, sizeof(titleBuf), "R %u/%u", gState->currentRound, maxR);
  }
  lv_label_set_text(gSpTitleRoundLabel, titleBuf);

  // Headers
  const uint8_t dealer = getDealerForRound(*gState, gState->currentRound);
  const uint8_t maxHdrChars = (n >= 6) ? 6 : ((n == 5) ? 7 : 8);
  for (uint8_t p = 0; p < n; p++) {
    char shortName[kMaxNameLen + 1];
    formatShortName(gState->playerNames[p], shortName, sizeof(shortName), maxHdrChars);
    lv_label_set_text(gSpHeaderLabels[p], shortName);

    const bool isDealer = (gState->phase != RoundPhase::kGameOver) && (p == dealer);
    lv_obj_set_style_bg_color(gSpHeaderBoxes[p], lv_color_hex(isDealer ? kColRowActive : kColHeaderBg), LV_PART_MAIN);
    if (isDealer) {
      lv_obj_clear_flag(gSpDealerBars[p], LV_OBJ_FLAG_HIDDEN);
    } else {
      lv_obj_add_flag(gSpDealerBars[p], LV_OBJ_FLAG_HIDDEN);
    }
  }

  // Pre-compute running totals for rounds before gSpTopRow
  int16_t runningTotal[kMaxPlayers] = {};
  for (uint8_t r = 0; r < gSpTopRow && r < maxR; r++) {
    const RoundData &rd = gState->rounds[r];
    if (rd.completed) {
      for (uint8_t p = 0; p < n; p++) {
        runningTotal[p] += calculateRoundDelta(rd.bid[p], rd.tricks[p]);
      }
    }
  }

  // Populate the 7 visible rows
  for (uint8_t v = 0; v < kVisibleRows; v++) {
    const uint8_t r = static_cast<uint8_t>(gSpTopRow + v);
    if (r >= maxR) {
      lv_obj_add_flag(gSpRowObjs[v], LV_OBJ_FLAG_HIDDEN);
      continue;
    }
    lv_obj_clear_flag(gSpRowObjs[v], LV_OBJ_FLAG_HIDDEN);

    const uint8_t round1 = static_cast<uint8_t>(r + 1);
    const RoundData &rd = gState->rounds[r];
    const bool isCurrent = (gState->phase != RoundPhase::kGameOver) && (round1 == gState->currentRound);
    const uint32_t baseRowBg = isCurrent ? kColRowActive : ((r % 2 == 0) ? kColRowOdd : kColRowEven);

    // Margin cell
    char rStr[8];
    snprintf(rStr, sizeof(rStr), "%u", round1);
    lv_label_set_text(gSpMarginLabels[v], rStr);
    if (isCurrent) {
      lv_obj_set_style_bg_color(gSpMarginLabels[v], lv_color_hex(kColGold), LV_PART_MAIN);
      lv_obj_set_style_text_color(gSpMarginLabels[v], lv_color_hex(kColWhite), LV_PART_MAIN);
    } else {
      lv_obj_set_style_bg_color(gSpMarginLabels[v], lv_color_hex(marginColorForRound(round1)), LV_PART_MAIN);
      lv_obj_set_style_text_color(gSpMarginLabels[v], lv_color_hex(round1 >= 16 ? kColWhite : kColTextDark), LV_PART_MAIN);
    }

    for (uint8_t p = 0; p < n; p++) {
      // Score cell
      lv_obj_set_style_bg_color(gSpScoreLabels[v][p], lv_color_hex(baseRowBg), LV_PART_MAIN);
      if (rd.completed) {
        runningTotal[p] += calculateRoundDelta(rd.bid[p], rd.tricks[p]);
        char sBuf[12];
        snprintf(sBuf, sizeof(sBuf), "%d", runningTotal[p]);
        lv_label_set_text(gSpScoreLabels[v][p], sBuf);
        lv_obj_set_style_text_color(gSpScoreLabels[v][p],
                                    lv_color_hex(runningTotal[p] < 0 ? kColRedText : kColTextDark),
                                    LV_PART_MAIN);
      } else {
        lv_label_set_text(gSpScoreLabels[v][p], "");
      }

      // Bid cell
      if (rd.completed && rd.bid[p] >= 0) {
        const bool hit = (rd.bid[p] == rd.tricks[p]);
        char bBuf[8];
        snprintf(bBuf, sizeof(bBuf), "%d", rd.bid[p]);
        lv_label_set_text(gSpBidLabels[v][p], bBuf);
        lv_obj_set_style_bg_color(gSpBidLabels[v][p], lv_color_hex(hit ? kColGreenBg : kColRedBg), LV_PART_MAIN);
        lv_obj_set_style_text_color(gSpBidLabels[v][p], lv_color_hex(hit ? kColGreenText : kColRedText), LV_PART_MAIN);
      } else if (rd.bidsEntered && rd.bid[p] >= 0) {
        char bBuf[8];
        snprintf(bBuf, sizeof(bBuf), "%d", rd.bid[p]);
        lv_label_set_text(gSpBidLabels[v][p], bBuf);
        lv_obj_set_style_bg_color(gSpBidLabels[v][p], lv_color_hex(kColBlueBg), LV_PART_MAIN);
        lv_obj_set_style_text_color(gSpBidLabels[v][p], lv_color_hex(kColBlueText), LV_PART_MAIN);
      } else {
        lv_label_set_text(gSpBidLabels[v][p], "");
        lv_obj_set_style_bg_color(gSpBidLabels[v][p], lv_color_hex(baseRowBg), LV_PART_MAIN);
      }
    }
  }

  // Update scroll button enabled/dimmed state
  const bool canUp = (gSpTopRow > 0);
  const bool canDown = (gSpTopRow < maxTop);
  lv_obj_set_style_bg_color(gSpUpBtn, lv_color_hex(canUp ? kColSlateHeader : kColNavyDark), LV_PART_MAIN);
  lv_obj_set_style_bg_color(gSpDownBtn, lv_color_hex(canDown ? kColSlateHeader : kColNavyDark), LV_PART_MAIN);
  lv_obj_t *upLbl = lv_obj_get_child(gSpUpBtn, 0);
  lv_obj_t *dnLbl = lv_obj_get_child(gSpDownBtn, 0);
  if (upLbl != nullptr) {
    lv_obj_set_style_text_color(upLbl, lv_color_hex(canUp ? kColWhite : kColTextMuted), LV_PART_MAIN);
  }
  if (dnLbl != nullptr) {
    lv_obj_set_style_text_color(dnLbl, lv_color_hex(canDown ? kColWhite : kColTextMuted), LV_PART_MAIN);
  }

  // CTA button
  char ctaBuf[36];
  if (gState->phase == RoundPhase::kBidding) {
    snprintf(ctaBuf, sizeof(ctaBuf), "R%u: Ansagen eintragen " LV_SYMBOL_RIGHT, gState->currentRound);
    lv_obj_set_style_bg_color(gSpCtaBtn, lv_color_hex(kColBlue), LV_PART_MAIN);
  } else if (gState->phase == RoundPhase::kScoring) {
    snprintf(ctaBuf, sizeof(ctaBuf), "R%u: Stiche eintragen " LV_SYMBOL_RIGHT, gState->currentRound);
    lv_obj_set_style_bg_color(gSpCtaBtn, lv_color_hex(kColGreen), LV_PART_MAIN);
  } else {
    snprintf(ctaBuf, sizeof(ctaBuf), "Endergebnis anzeigen " LV_SYMBOL_RIGHT);
    lv_obj_set_style_bg_color(gSpCtaBtn, lv_color_hex(kColGoldDark), LV_PART_MAIN);
  }
  lv_label_set_text(gSpCtaLabel, ctaBuf);
}

void buildScorepadScreen() {
  gScorepadScreen = makePlainBox(lv_scr_act(), 0, 0, kScreenWidth, kScreenHeight, kColPaperBg);

  // Top bar
  lv_obj_t *top = makePlainBox(gScorepadScreen, 0, 0, kScreenWidth, kScorepadTopH, kColNavy);
  lv_obj_t *menuBtn = makeButton(top, 4, 2, 34, 24, kColNavyDark, LV_SYMBOL_BARS, &lv_font_montserrat_14, kColWhite, 4);
  lv_obj_add_event_cb(menuBtn, onScorepadMenuClicked, LV_EVENT_CLICKED, nullptr);

  makeLabel(top, 44, 5, 74, 18, "WIZARD", &lv_font_montserrat_16, kColGold, LV_TEXT_ALIGN_LEFT);
  gSpTitleRoundLabel = makeLabel(top, 118, 6, 86, 18, "R 1/15", &lv_font_montserrat_14, kColWhite, LV_TEXT_ALIGN_LEFT);

  lv_obj_t *rankBtn = makeButton(top, 208, 2, 54, 24, kColSlateHeader, "Rang", &lv_font_montserrat_12, kColWhite, 4);
  lv_obj_add_event_cb(rankBtn, onScorepadRankClicked, LV_EVENT_CLICKED, nullptr);

  lv_obj_t *newBtn = makeButton(top, 266, 2, 50, 24, kColGoldDark, "Neu", &lv_font_montserrat_12, kColWhite, 4);
  lv_obj_add_event_cb(newBtn, onScorepadNewClicked, LV_EVENT_CLICKED, nullptr);

  // Fixed player header row
  gSpHeaderRow = makePlainBox(gScorepadScreen, 0, kScorepadTopH, kScreenWidth, kScorepadHeaderH, kColHeaderBg);

  // Fixed 7-row virtualized grid container (non-scrollable)
  gSpGridCont = makePlainBox(gScorepadScreen, 0, kScorepadGridY, kScreenWidth, kScorepadGridH, kColPaperBg);

  // Bottom action bar
  lv_obj_t *bottom = makePlainBox(gScorepadScreen, 0, kScorepadBottomY, kScreenWidth, kScorepadBottomH, kColSlateBar);
  gSpUpBtn = makeButton(bottom, 4, 3, 34, 28, kColSlateHeader, LV_SYMBOL_UP, &lv_font_montserrat_14, kColWhite, 5);
  lv_obj_add_event_cb(gSpUpBtn, onScorepadScrollUp, LV_EVENT_CLICKED, nullptr);

  gSpDownBtn = makeButton(bottom, 42, 3, 34, 28, kColSlateHeader, LV_SYMBOL_DOWN, &lv_font_montserrat_14, kColWhite, 5);
  lv_obj_add_event_cb(gSpDownBtn, onScorepadScrollDown, LV_EVENT_CLICKED, nullptr);

  gSpCtaBtn = makeButton(bottom, 82, 3, 234, 28, kColBlue, "R1: Ansagen eintragen " LV_SYMBOL_RIGHT,
                         &lv_font_montserrat_14, kColWhite, 5, &gSpCtaLabel);
  lv_obj_add_event_cb(gSpCtaBtn, onScorepadCtaClicked, LV_EVENT_CLICKED, nullptr);
}

// ---------- Entry Screen Callbacks & Logic (Zero In-Callback Deletion) ----------

int16_t computeDraftSum(uint8_t &unsetCount, uint8_t &lastUnsetIdx, int16_t &sumOthersForSelected) {
  int16_t total = 0;
  unsetCount = 0;
  lastUnsetIdx = 0;
  sumOthersForSelected = 0;
  if (gState == nullptr) {
    return 0;
  }
  for (uint8_t p = 0; p < gState->playerCount; p++) {
    if (gEntryDraft[p] < 0) {
      unsetCount++;
      lastUnsetIdx = p;
    } else {
      total += gEntryDraft[p];
      if (p != gEntrySelectedPlayer) {
        sumOthersForSelected += gEntryDraft[p];
      }
    }
  }
  return total;
}

bool isNumberForbiddenForSelected(int8_t value) {
  if (gState == nullptr || gEntryMode != EntryMode::kBids || !gState->forbidExactBidSum) {
    return false;
  }
  uint8_t unsetCount = 0;
  uint8_t lastUnsetIdx = 0;
  int16_t sumOthers = 0;
  computeDraftSum(unsetCount, lastUnsetIdx, sumOthers);
  const bool selectedIsLast = (unsetCount == 1 && lastUnsetIdx == gEntrySelectedPlayer) || (unsetCount == 0);
  if (!selectedIsLast) {
    return false;
  }
  return (sumOthers + value) == static_cast<int16_t>(gEntryRound);
}

void onEntryBackClicked(lv_event_t *e) {
  static_cast<void>(e);
  refreshScorepad(false);
  showScreen(ScreenId::kScorepad);
}

void onEntryModeSwitchClicked(lv_event_t *e) {
  static_cast<void>(e);
  if (gState == nullptr) {
    return;
  }
  const RoundData &rd = gState->rounds[gEntryRound - 1];
  const EntryMode nextMode = (gEntryMode == EntryMode::kBids) ? EntryMode::kTricks : EntryMode::kBids;
  if (nextMode == EntryMode::kTricks && !rd.bidsEntered) {
    return;
  }
  openEntryScreen(gEntryRound, nextMode, true);
}

void onEntryPlayerClicked(lv_event_t *e) {
  const uint8_t p = static_cast<uint8_t>(reinterpret_cast<uintptr_t>(lv_event_get_user_data(e)));
  gEntrySelectedPlayer = p;
  refreshEntryUi();
}

void onEntryNumberClicked(lv_event_t *e) {
  if (gState == nullptr) {
    return;
  }
  const int8_t val = static_cast<int8_t>(reinterpret_cast<uintptr_t>(lv_event_get_user_data(e)));
  if (isNumberForbiddenForSelected(val)) {
    return;
  }
  gEntryDraft[gEntrySelectedPlayer] = val;

  // Auto-advance clockwise to the next unset player
  for (uint8_t step = 1; step < gState->playerCount; step++) {
    const uint8_t nextP = static_cast<uint8_t>((gEntrySelectedPlayer + step) % gState->playerCount);
    if (gEntryDraft[nextP] < 0) {
      gEntrySelectedPlayer = nextP;
      break;
    }
  }
  refreshEntryUi();
}

void onEntrySaveClicked(lv_event_t *e) {
  static_cast<void>(e);
  if (gState == nullptr) {
    return;
  }
  uint8_t unsetCount = 0;
  uint8_t lastUnsetIdx = 0;
  int16_t sumOthers = 0;
  const int16_t sum = computeDraftSum(unsetCount, lastUnsetIdx, sumOthers);
  if (unsetCount > 0) {
    return;
  }
  if (gEntryMode == EntryMode::kBids) {
    if (gState->forbidExactBidSum && sum == static_cast<int16_t>(gEntryRound)) {
      return;
    }
    commitRoundBids(*gState, gEntryRound, gEntryDraft);
  } else {
    if (sum != static_cast<int16_t>(gEntryRound)) {
      return;
    }
    commitRoundTricks(*gState, gEntryRound, gEntryDraft);
  }
  saveGameState(*gState);

  if (gState->phase == RoundPhase::kGameOver && gEntryMode == EntryMode::kTricks && !gEntryIsEditingExisting) {
    refreshRankingsUi();
    showScreen(ScreenId::kRankings);
  } else {
    refreshScorepad(true);
    showScreen(ScreenId::kScorepad);
  }
}

void layoutEntryWidgets() {
  if (gState == nullptr) {
    return;
  }
  const uint8_t n = gState->playerCount;
  const lv_coord_t gap = 2;
  const lv_coord_t totalW = 312;
  const lv_coord_t cardW = static_cast<lv_coord_t>((totalW - gap * (n - 1)) / n);

  for (uint8_t p = 0; p < kMaxPlayers; p++) {
    if (p < n) {
      const lv_coord_t x = static_cast<lv_coord_t>(p * (cardW + gap));
      const lv_coord_t w = (p == n - 1) ? static_cast<lv_coord_t>(totalW - x) : cardW;
      lv_obj_clear_flag(gEntryPlayerCards[p], LV_OBJ_FLAG_HIDDEN);
      lv_obj_set_pos(gEntryPlayerCards[p], x, 0);
      lv_obj_set_size(gEntryPlayerCards[p], w, 46);
      lv_obj_set_width(gEntryPlayerNameLbls[p], w - 2);
      lv_obj_align(gEntryPlayerNameLbls[p], LV_ALIGN_TOP_MID, 0, 2);
    } else {
      lv_obj_add_flag(gEntryPlayerCards[p], LV_OBJ_FLAG_HIDDEN);
    }
  }

  const uint8_t count = static_cast<uint8_t>(gEntryRound + 1);  // 0..roundNum
  uint8_t cols = 7;
  uint8_t rows = 3;
  lv_coord_t yStart = 2;
  lv_coord_t btnH = 35;
  const lv_coord_t numGap = 3;

  if (count <= 5) {
    cols = count;
    rows = 1;
    btnH = 56;
    yStart = 28;
  } else if (count <= 6) {
    cols = 3;
    rows = 2;
    btnH = 52;
    yStart = 3;
  } else if (count <= 12) {
    cols = 6;
    rows = 2;
    btnH = 52;
    yStart = 3;
  } else {
    cols = 7;
    rows = 3;
    btnH = 35;
    yStart = 2;
  }

  const lv_coord_t btnW = static_cast<lv_coord_t>((totalW - numGap * (cols - 1)) / cols);
  const lv_font_t *numFont = (rows <= 2) ? &lv_font_montserrat_20 : &lv_font_montserrat_16;

  for (uint8_t i = 0; i < kMaxEntryNums; i++) {
    if (i < count) {
      const uint8_t col = static_cast<uint8_t>(i % cols);
      const uint8_t row = static_cast<uint8_t>(i / cols);
      const lv_coord_t x = static_cast<lv_coord_t>(col * (btnW + numGap));
      const lv_coord_t y = static_cast<lv_coord_t>(yStart + row * (btnH + numGap));
      lv_obj_clear_flag(gEntryNumBtns[i], LV_OBJ_FLAG_HIDDEN);
      lv_obj_set_pos(gEntryNumBtns[i], x, y);
      lv_obj_set_size(gEntryNumBtns[i], btnW, btnH);
      lv_obj_set_style_text_font(gEntryNumLbls[i], numFont, LV_PART_MAIN);
      lv_obj_center(gEntryNumLbls[i]);
    } else {
      lv_obj_add_flag(gEntryNumBtns[i], LV_OBJ_FLAG_HIDDEN);
    }
  }
}

void refreshEntryUi() {
  if (gState == nullptr) {
    return;
  }
  const uint8_t n = gState->playerCount;
  const bool isBids = (gEntryMode == EntryMode::kBids);
  lv_obj_set_style_bg_color(gEntryTopBar, lv_color_hex(isBids ? kColBlueDark : kColGreenDark), LV_PART_MAIN);

  char titleBuf[24];
  snprintf(titleBuf, sizeof(titleBuf), "R%u %s", gEntryRound, isBids ? "Ansagen" : "Stiche");
  lv_label_set_text(gEntryTitleLabel, titleBuf);

  const RoundData &rd = gState->rounds[gEntryRound - 1];
  if (gEntryIsEditingExisting && rd.bidsEntered) {
    lv_obj_clear_flag(gEntryModeSwitchBtn, LV_OBJ_FLAG_HIDDEN);
    lv_label_set_text(gEntryModeSwitchLabel, isBids ? "-> Sti" : "-> Ans");
  } else {
    lv_obj_add_flag(gEntryModeSwitchBtn, LV_OBJ_FLAG_HIDDEN);
  }

  uint8_t unsetCount = 0;
  uint8_t lastUnsetIdx = 0;
  int16_t sumOthers = 0;
  const int16_t sum = computeDraftSum(unsetCount, lastUnsetIdx, sumOthers);

  char sumBuf[20];
  snprintf(sumBuf, sizeof(sumBuf), "Sum: %d/%u", sum, gEntryRound);
  lv_label_set_text(gEntrySumLabel, sumBuf);

  bool validToSave = (unsetCount == 0);
  if (validToSave && isBids && gState->forbidExactBidSum && sum == static_cast<int16_t>(gEntryRound)) {
    validToSave = false;
  }
  if (validToSave && !isBids && sum != static_cast<int16_t>(gEntryRound)) {
    validToSave = false;
  }

  if (isBids) {
    if (unsetCount == 0 && gState->forbidExactBidSum && sum == static_cast<int16_t>(gEntryRound)) {
      lv_obj_set_style_text_color(gEntrySumLabel, lv_color_hex(kColGold), LV_PART_MAIN);
    } else {
      lv_obj_set_style_text_color(gEntrySumLabel, lv_color_hex(kColWhite), LV_PART_MAIN);
    }
  } else {
    lv_obj_set_style_text_color(
        gEntrySumLabel,
        lv_color_hex(sum == static_cast<int16_t>(gEntryRound) ? 0xBBF7D0 : (unsetCount == 0 ? 0xFECACA : kColWhite)),
        LV_PART_MAIN);
  }

  // Update player selector cards in place
  const uint8_t dealer = getDealerForRound(*gState, gEntryRound);
  const uint8_t maxNameChars = (n >= 6) ? 5 : ((n == 5) ? 6 : 8);

  for (uint8_t p = 0; p < n; p++) {
    const bool selected = (p == gEntrySelectedPlayer);
    const int8_t val = gEntryDraft[p];
    const int8_t bidVal = rd.bid[p];

    uint32_t bg = kColWhite;
    uint32_t valColor = kColTextDark;
    if (!isBids && val >= 0 && bidVal >= 0) {
      if (val == bidVal) {
        bg = kColGreenBg;
        valColor = kColGreenText;
      } else {
        bg = kColRedBg;
        valColor = kColRedText;
      }
    } else if (selected) {
      bg = isBids ? kColBlueBg : kColGreenBg;
    }

    lv_obj_set_style_bg_color(gEntryPlayerCards[p], lv_color_hex(bg), LV_PART_MAIN);
    lv_obj_set_style_border_width(gEntryPlayerCards[p], selected ? 3 : 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(gEntryPlayerCards[p],
                                  lv_color_hex(selected ? (isBids ? kColBlue : kColGold) : kColSubBorder),
                                  LV_PART_MAIN);

    char shortName[kMaxNameLen + 2];
    formatShortName(gState->playerNames[p], shortName, sizeof(shortName) - 1, maxNameChars);
    if (p == dealer) {
      std::strcat(shortName, "*");
    }
    lv_label_set_text(gEntryPlayerNameLbls[p], shortName);

    char valBuf[12];
    if (val < 0) {
      snprintf(valBuf, sizeof(valBuf), "?");
    } else {
      snprintf(valBuf, sizeof(valBuf), "%d", val);
    }

    const bool showBidHint = (!isBids && bidVal >= 0);
    lv_obj_set_style_text_font(gEntryPlayerValLbls[p],
                               showBidHint ? &lv_font_montserrat_14 : &lv_font_montserrat_16,
                               LV_PART_MAIN);
    lv_obj_set_style_text_color(gEntryPlayerValLbls[p], lv_color_hex(val < 0 ? kColTextMuted : valColor), LV_PART_MAIN);
    lv_label_set_text(gEntryPlayerValLbls[p], valBuf);
    lv_obj_align(gEntryPlayerValLbls[p], LV_ALIGN_CENTER, 0, showBidHint ? 2 : 6);

    if (showBidHint) {
      char bidBuf[10];
      snprintf(bidBuf, sizeof(bidBuf), "A:%d", bidVal);
      lv_label_set_text(gEntryPlayerBidLbls[p], bidBuf);
      lv_obj_clear_flag(gEntryPlayerBidLbls[p], LV_OBJ_FLAG_HIDDEN);
      lv_obj_align(gEntryPlayerBidLbls[p], LV_ALIGN_BOTTOM_MID, 0, -1);
    } else {
      lv_obj_add_flag(gEntryPlayerBidLbls[p], LV_OBJ_FLAG_HIDDEN);
    }
  }

  // Update number grid buttons in place
  const uint8_t count = static_cast<uint8_t>(gEntryRound + 1);
  const int16_t remaining = static_cast<int16_t>(gEntryRound) - sumOthers;
  const int8_t selectedBid = rd.bid[gEntrySelectedPlayer];
  const int8_t selectedCur = gEntryDraft[gEntrySelectedPlayer];

  for (uint8_t i = 0; i < count; i++) {
    const bool forbidden = isNumberForbiddenForSelected(static_cast<int8_t>(i));
    const bool isCurrentVal = (selectedCur == static_cast<int8_t>(i));
    const bool isBidHint = (!isBids && selectedBid == static_cast<int8_t>(i));
    const bool isAutoRemaining = (!isBids &&
                                  (unsetCount == 1 && lastUnsetIdx == gEntrySelectedPlayer) &&
                                  remaining == static_cast<int16_t>(i));

    uint32_t bg = kColWhite;
    uint32_t txtCol = kColTextDark;
    uint32_t borderCol = kColSubBorder;
    lv_coord_t borderW = 1;

    if (forbidden) {
      bg = kColRedBg;
      txtCol = kColRedText;
      borderCol = kColRed;
      borderW = 2;
    } else if (isCurrentVal) {
      bg = isBids ? kColBlue : kColGreen;
      txtCol = kColWhite;
      borderCol = isBids ? kColBlueDark : kColGreenDark;
      borderW = 2;
    } else if (isAutoRemaining) {
      borderCol = kColGreen;
      borderW = 3;
    } else if (isBidHint) {
      borderCol = kColBlue;
      borderW = 2;
    }

    char numBuf[10];
    if (forbidden) {
      snprintf(numBuf, sizeof(numBuf), "X%u", i);
      lv_obj_add_state(gEntryNumBtns[i], LV_STATE_DISABLED);
    } else {
      snprintf(numBuf, sizeof(numBuf), "%u", i);
      lv_obj_clear_state(gEntryNumBtns[i], LV_STATE_DISABLED);
    }

    lv_obj_set_style_bg_color(gEntryNumBtns[i], lv_color_hex(bg), LV_PART_MAIN);
    lv_obj_set_style_border_width(gEntryNumBtns[i], borderW, LV_PART_MAIN);
    lv_obj_set_style_border_color(gEntryNumBtns[i], lv_color_hex(borderCol), LV_PART_MAIN);
    lv_obj_set_style_text_color(gEntryNumLbls[i], lv_color_hex(txtCol), LV_PART_MAIN);
    lv_label_set_text(gEntryNumLbls[i], numBuf);
    lv_obj_center(gEntryNumLbls[i]);
  }

  // Status line
  char statusBuf[48];
  if (isBids) {
    if (unsetCount == 0 && gState->forbidExactBidSum && sum == static_cast<int16_t>(gEntryRound)) {
      snprintf(statusBuf, sizeof(statusBuf), "Summe != %u!", gEntryRound);
      lv_obj_set_style_text_color(gEntryStatusLabel, lv_color_hex(kColRedText), LV_PART_MAIN);
    } else {
      snprintf(statusBuf, sizeof(statusBuf), "Geber: %s", gState->playerNames[dealer]);
      lv_obj_set_style_text_color(gEntryStatusLabel, lv_color_hex(kColTextDark), LV_PART_MAIN);
    }
  } else {
    if (unsetCount == 0 && sum != static_cast<int16_t>(gEntryRound)) {
      snprintf(statusBuf, sizeof(statusBuf), "Summe muss %u sein!", gEntryRound);
      lv_obj_set_style_text_color(gEntryStatusLabel, lv_color_hex(kColRedText), LV_PART_MAIN);
    } else if (gEntryDraft[gEntrySelectedPlayer] >= 0 && rd.bid[gEntrySelectedPlayer] >= 0) {
      const int16_t delta = calculateRoundDelta(rd.bid[gEntrySelectedPlayer], gEntryDraft[gEntrySelectedPlayer]);
      snprintf(statusBuf, sizeof(statusBuf), "%s: %+d Pkt", gState->playerNames[gEntrySelectedPlayer], delta);
      lv_obj_set_style_text_color(gEntryStatusLabel, lv_color_hex(delta >= 0 ? kColGreenText : kColRedText), LV_PART_MAIN);
    } else {
      const int16_t diff = static_cast<int16_t>(gEntryRound) - sum;
      snprintf(statusBuf, sizeof(statusBuf), "Offen: %d Stich(e)", diff);
      lv_obj_set_style_text_color(gEntryStatusLabel, lv_color_hex(kColTextDark), LV_PART_MAIN);
    }
  }
  lv_label_set_text(gEntryStatusLabel, statusBuf);

  if (validToSave) {
    lv_obj_set_style_bg_color(gEntrySaveBtn, lv_color_hex(kColGreen), LV_PART_MAIN);
    lv_obj_set_style_text_color(gEntrySaveLabel, lv_color_hex(kColWhite), LV_PART_MAIN);
    lv_obj_clear_state(gEntrySaveBtn, LV_STATE_DISABLED);
  } else {
    lv_obj_set_style_bg_color(gEntrySaveBtn, lv_color_hex(0x94A3B8), LV_PART_MAIN);
    lv_obj_set_style_text_color(gEntrySaveLabel, lv_color_hex(0xE2E8F0), LV_PART_MAIN);
    lv_obj_add_state(gEntrySaveBtn, LV_STATE_DISABLED);
  }
}

void buildEntryScreen() {
  gEntryScreen = makePlainBox(lv_scr_act(), 0, 0, kScreenWidth, kScreenHeight, kColPaperBg);

  gEntryTopBar = makePlainBox(gEntryScreen, 0, 0, kScreenWidth, 30, kColBlueDark);
  lv_obj_t *backBtn = makeButton(gEntryTopBar, 4, 3, 34, 24, kColNavyDark, LV_SYMBOL_LEFT, &lv_font_montserrat_14, kColWhite, 4);
  lv_obj_add_event_cb(backBtn, onEntryBackClicked, LV_EVENT_CLICKED, nullptr);

  gEntryTitleLabel = makeLabel(gEntryTopBar, 42, 6, 124, 18, "R1 Ansagen", &lv_font_montserrat_16, kColWhite, LV_TEXT_ALIGN_LEFT);

  gEntryModeSwitchBtn = makeButton(gEntryTopBar, 168, 3, 58, 24, kColNavyDark, "-> Sti",
                                   &lv_font_montserrat_12, kColGold, 4, &gEntryModeSwitchLabel);
  lv_obj_add_event_cb(gEntryModeSwitchBtn, onEntryModeSwitchClicked, LV_EVENT_CLICKED, nullptr);

  gEntrySumLabel = makeLabel(gEntryTopBar, 228, 7, 88, 18, "Sum: 0/1", &lv_font_montserrat_14, kColWhite, LV_TEXT_ALIGN_RIGHT);

  // Pre-create player selector cards once
  gEntryPlayerStrip = makePlainBox(gEntryScreen, 4, 33, 312, 46, kColPaperBg);
  for (uint8_t p = 0; p < kMaxPlayers; p++) {
    lv_obj_t *card = lv_btn_create(gEntryPlayerStrip);
    lv_obj_remove_style_all(card);
    lv_obj_set_pos(card, 0, 0);
    lv_obj_set_size(card, 50, 46);
    lv_obj_set_style_bg_color(card, lv_color_hex(kColWhite), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(card, 5, LV_PART_MAIN);
    lv_obj_set_style_border_width(card, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(card, lv_color_hex(kColSubBorder), LV_PART_MAIN);
    lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(card, onEntryPlayerClicked, LV_EVENT_CLICKED, reinterpret_cast<void *>(static_cast<uintptr_t>(p)));

    lv_obj_t *nameLbl = lv_label_create(card);
    lv_obj_set_style_text_font(nameLbl, &lv_font_montserrat_12, LV_PART_MAIN);
    lv_obj_set_style_text_color(nameLbl, lv_color_hex(kColTextDark), LV_PART_MAIN);
    lv_obj_set_style_text_align(nameLbl, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_label_set_long_mode(nameLbl, LV_LABEL_LONG_CLIP);
    lv_label_set_text(nameLbl, "");

    lv_obj_t *valLbl = lv_label_create(card);
    lv_obj_set_style_text_font(valLbl, &lv_font_montserrat_16, LV_PART_MAIN);
    lv_obj_set_style_text_color(valLbl, lv_color_hex(kColTextMuted), LV_PART_MAIN);
    lv_label_set_text(valLbl, "?");

    lv_obj_t *bidLbl = lv_label_create(card);
    lv_obj_set_style_text_font(bidLbl, &lv_font_montserrat_12, LV_PART_MAIN);
    lv_obj_set_style_text_color(bidLbl, lv_color_hex(kColBlueText), LV_PART_MAIN);
    lv_label_set_text(bidLbl, "");
    lv_obj_add_flag(bidLbl, LV_OBJ_FLAG_HIDDEN);

    gEntryPlayerCards[p] = card;
    gEntryPlayerNameLbls[p] = nameLbl;
    gEntryPlayerValLbls[p] = valLbl;
    gEntryPlayerBidLbls[p] = bidLbl;
  }

  // Pre-create adaptive number buttons (0..20) once
  gEntryNumGrid = makePlainBox(gEntryScreen, 4, 83, 312, 114, kColPaperBg);
  for (uint8_t i = 0; i < kMaxEntryNums; i++) {
    char numBuf[6];
    snprintf(numBuf, sizeof(numBuf), "%u", i);
    lv_obj_t *btn = makeButton(gEntryNumGrid, 0, 0, 42, 35, kColWhite, numBuf,
                               &lv_font_montserrat_16, kColTextDark, 6, &gEntryNumLbls[i]);
    lv_obj_set_style_border_width(btn, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(btn, lv_color_hex(kColSubBorder), LV_PART_MAIN);
    lv_obj_add_event_cb(btn, onEntryNumberClicked, LV_EVENT_CLICKED, reinterpret_cast<void *>(static_cast<uintptr_t>(i)));
    gEntryNumBtns[i] = btn;
  }

  lv_obj_t *bottom = makePlainBox(gEntryScreen, 0, 201, kScreenWidth, 39, kColHeaderBg);
  gEntryStatusLabel = makeLabel(bottom, 6, 10, 164, 22, "Geber:", &lv_font_montserrat_14, kColTextDark, LV_TEXT_ALIGN_LEFT);
  gEntrySaveBtn = makeButton(bottom, 176, 4, 138, 31, kColGreen, LV_SYMBOL_OK " Speichern",
                             &lv_font_montserrat_14, kColWhite, 6, &gEntrySaveLabel);
  lv_obj_add_event_cb(gEntrySaveBtn, onEntrySaveClicked, LV_EVENT_CLICKED, nullptr);
}

// ---------- Name Editor (German QWERTZ, Zero In-Callback Deletion) ----------

void refreshNamePreview() {
  char buf[kMaxNameLen + 4];
  snprintf(buf, sizeof(buf), "%s_", gNameBuffer);
  lv_label_set_text(gNamePreviewLabel, buf);
}

void updateKeyboardLabels() {
  const char *row1 = gNameNumbers ? "1234567890" : (gNameShift ? "QWERTZUIOP" : "qwertzuiop");
  const char *row2 = gNameNumbers ? "-+_./:;()" : (gNameShift ? "ASDFGHJKL" : "asdfghjkl");
  const char *row3 = gNameNumbers ? "!@#&*?-" : (gNameShift ? "YXCVBNM" : "yxcvbnm");

  uint8_t idx = 0;
  for (uint8_t i = 0; i < 10; i++) {
    gKbChars[idx] = row1[i];
    char txt[2] = {row1[i], '\0'};
    lv_label_set_text(gKbCharLabels[idx], txt);
    idx++;
  }
  for (uint8_t i = 0; i < 9; i++) {
    gKbChars[idx] = row2[i];
    char txt[2] = {row2[i], '\0'};
    lv_label_set_text(gKbCharLabels[idx], txt);
    idx++;
  }
  for (uint8_t i = 0; i < 7; i++) {
    gKbChars[idx] = row3[i];
    char txt[2] = {row3[i], '\0'};
    lv_label_set_text(gKbCharLabels[idx], txt);
    idx++;
  }

  const bool shiftActive = gNameShift && !gNameNumbers;
  lv_obj_set_style_bg_color(gKbShiftBtn, lv_color_hex(shiftActive ? kColBlue : kColHeaderBg), LV_PART_MAIN);
  lv_obj_set_style_text_color(gKbShiftLabel, lv_color_hex(shiftActive ? kColWhite : kColTextDark), LV_PART_MAIN);
  lv_label_set_text(gKbModeLabel, gNameNumbers ? "ABC" : "123");
}

void appendCharToName(char ch) {
  if (gNameClearOnFirstKey) {
    gNameBuffer[0] = '\0';
    gNameClearOnFirstKey = false;
  }
  const size_t len = std::strlen(gNameBuffer);
  if (len >= kMaxNameLen) {
    return;
  }
  gNameBuffer[len] = ch;
  gNameBuffer[len + 1] = '\0';
  if (gNameShift && !gNameNumbers) {
    gNameShift = false;
    updateKeyboardLabels();
  }
  refreshNamePreview();
}

void onNameKeySlotClicked(lv_event_t *e) {
  const uint8_t idx = static_cast<uint8_t>(reinterpret_cast<uintptr_t>(lv_event_get_user_data(e)));
  if (idx >= kKbCharCount) {
    return;
  }
  appendCharToName(gKbChars[idx]);
}

void onNameSpaceClicked(lv_event_t *e) {
  static_cast<void>(e);
  appendCharToName(' ');
}

void onNameBackspaceClicked(lv_event_t *e) {
  static_cast<void>(e);
  if (gNameClearOnFirstKey) {
    gNameBuffer[0] = '\0';
    gNameClearOnFirstKey = false;
  } else {
    const size_t len = std::strlen(gNameBuffer);
    if (len > 0) {
      gNameBuffer[len - 1] = '\0';
    }
  }
  if (std::strlen(gNameBuffer) == 0 && !gNameNumbers) {
    gNameShift = true;
    updateKeyboardLabels();
  }
  refreshNamePreview();
}

void onNameClearClicked(lv_event_t *e) {
  static_cast<void>(e);
  gNameBuffer[0] = '\0';
  gNameClearOnFirstKey = false;
  if (!gNameNumbers) {
    gNameShift = true;
    updateKeyboardLabels();
  }
  refreshNamePreview();
}

void onNameShiftClicked(lv_event_t *e) {
  static_cast<void>(e);
  gNameShift = !gNameShift;
  updateKeyboardLabels();
}

void onNameModeToggleClicked(lv_event_t *e) {
  static_cast<void>(e);
  gNameNumbers = !gNameNumbers;
  updateKeyboardLabels();
}

void onNameCancelClicked(lv_event_t *e) {
  static_cast<void>(e);
  if (gNameReturnScreen == ScreenId::kScorepad) {
    refreshScorepad(false);
  } else {
    refreshSetupUi();
  }
  showScreen(gNameReturnScreen);
}

void onNameOkClicked(lv_event_t *e) {
  static_cast<void>(e);
  if (gState == nullptr) {
    return;
  }
  // Trim trailing spaces
  size_t len = std::strlen(gNameBuffer);
  while (len > 0 && gNameBuffer[len - 1] == ' ') {
    gNameBuffer[--len] = '\0';
  }
  if (len == 0) {
    snprintf(gState->playerNames[gEditingPlayerIdx], kMaxNameLen + 1, "Sp %u", gEditingPlayerIdx + 1);
  } else {
    std::strncpy(gState->playerNames[gEditingPlayerIdx], gNameBuffer, kMaxNameLen);
    gState->playerNames[gEditingPlayerIdx][kMaxNameLen] = '\0';
  }
  saveGameState(*gState);

  if (gNameReturnScreen == ScreenId::kScorepad) {
    refreshScorepad(false);
  } else {
    refreshSetupUi();
  }
  showScreen(gNameReturnScreen);
}

void createKbCharKey(uint8_t idx, lv_coord_t x, lv_coord_t y, lv_coord_t w, lv_coord_t h) {
  lv_obj_t *btn = makeButton(gNameKeyContainer, x, y, w, h, kColWhite, "?",
                             &lv_font_montserrat_16, kColTextDark, 4, &gKbCharLabels[idx]);
  lv_obj_set_style_border_width(btn, 1, LV_PART_MAIN);
  lv_obj_set_style_border_color(btn, lv_color_hex(kColSubBorder), LV_PART_MAIN);
  lv_obj_add_event_cb(btn, onNameKeySlotClicked, LV_EVENT_CLICKED, reinterpret_cast<void *>(static_cast<uintptr_t>(idx)));
  gKbCharBtns[idx] = btn;
}

void buildNameScreen() {
  gNameScreen = makePlainBox(lv_scr_act(), 0, 0, kScreenWidth, kScreenHeight, kColRowEven);

  lv_obj_t *cancelBtn = makeButton(gNameScreen, 4, 4, 40, 36, kColRedBg,
                                   LV_SYMBOL_CLOSE, &lv_font_montserrat_16, kColRedText, 5);
  lv_obj_set_style_border_width(cancelBtn, 1, LV_PART_MAIN);
  lv_obj_set_style_border_color(cancelBtn, lv_color_hex(kColRed), LV_PART_MAIN);
  lv_obj_add_event_cb(cancelBtn, onNameCancelClicked, LV_EVENT_CLICKED, nullptr);

  lv_obj_t *previewBox = makePlainBox(gNameScreen, 48, 4, 200, 36, kColWhite, 5);
  lv_obj_set_style_border_width(previewBox, 2, LV_PART_MAIN);
  lv_obj_set_style_border_color(previewBox, lv_color_hex(kColNavy), LV_PART_MAIN);

  gNamePreviewLabel = lv_label_create(previewBox);
  lv_obj_set_style_text_font(gNamePreviewLabel, &lv_font_montserrat_20, LV_PART_MAIN);
  lv_obj_set_style_text_color(gNamePreviewLabel, lv_color_hex(kColTextDark), LV_PART_MAIN);
  lv_label_set_text(gNamePreviewLabel, "_");
  lv_obj_align(gNamePreviewLabel, LV_ALIGN_LEFT_MID, 10, 0);

  lv_obj_t *okTopBtn = makeButton(gNameScreen, 252, 4, 64, 36, kColGreen,
                                  LV_SYMBOL_OK, &lv_font_montserrat_16, kColWhite, 5);
  lv_obj_add_event_cb(okTopBtn, onNameOkClicked, LV_EVENT_CLICKED, nullptr);

  gNameKeyContainer = makePlainBox(gNameScreen, 0, 46, kScreenWidth, 190, kColRowEven);

  // Create all 26 character keys once
  uint8_t idx = 0;
  for (uint8_t i = 0; i < 10; i++) {
    createKbCharKey(idx++, static_cast<lv_coord_t>(1 + i * 32), 0, 30, 44);
  }
  for (uint8_t i = 0; i < 9; i++) {
    createKbCharKey(idx++, static_cast<lv_coord_t>(4 + i * 35), 48, 33, 44);
  }

  gKbShiftBtn = makeButton(gNameKeyContainer, 2, 96, 42, 44, kColBlue,
                           LV_SYMBOL_UP, &lv_font_montserrat_16, kColWhite, 4, &gKbShiftLabel);
  lv_obj_set_style_border_width(gKbShiftBtn, 1, LV_PART_MAIN);
  lv_obj_set_style_border_color(gKbShiftBtn, lv_color_hex(kColSubBorder), LV_PART_MAIN);
  lv_obj_add_event_cb(gKbShiftBtn, onNameShiftClicked, LV_EVENT_CLICKED, nullptr);

  for (uint8_t i = 0; i < 7; i++) {
    createKbCharKey(idx++, static_cast<lv_coord_t>(46 + i * 33), 96, 31, 44);
  }

  lv_obj_t *bsBtn = makeButton(gNameKeyContainer, 277, 96, 41, 44, kColRedBg,
                               LV_SYMBOL_BACKSPACE, &lv_font_montserrat_16, kColRedText, 4);
  lv_obj_set_style_border_width(bsBtn, 1, LV_PART_MAIN);
  lv_obj_set_style_border_color(bsBtn, lv_color_hex(kColRed), LV_PART_MAIN);
  lv_obj_add_event_cb(bsBtn, onNameBackspaceClicked, LV_EVENT_CLICKED, nullptr);

  gKbModeBtn = makeButton(gNameKeyContainer, 4, 144, 58, 44, kColHeaderBg,
                          "123", &lv_font_montserrat_14, kColTextDark, 4, &gKbModeLabel);
  lv_obj_set_style_border_width(gKbModeBtn, 1, LV_PART_MAIN);
  lv_obj_set_style_border_color(gKbModeBtn, lv_color_hex(kColSubBorder), LV_PART_MAIN);
  lv_obj_add_event_cb(gKbModeBtn, onNameModeToggleClicked, LV_EVENT_CLICKED, nullptr);

  lv_obj_t *spaceBtn = makeButton(gNameKeyContainer, 66, 144, 116, 44, kColWhite,
                                  "Leer", &lv_font_montserrat_14, kColTextDark, 4);
  lv_obj_set_style_border_width(spaceBtn, 1, LV_PART_MAIN);
  lv_obj_set_style_border_color(spaceBtn, lv_color_hex(kColSubBorder), LV_PART_MAIN);
  lv_obj_add_event_cb(spaceBtn, onNameSpaceClicked, LV_EVENT_CLICKED, nullptr);

  lv_obj_t *clrBtn = makeButton(gNameKeyContainer, 186, 144, 62, 44, kColRowActive,
                                "Leeren", &lv_font_montserrat_12, kColTextDark, 4);
  lv_obj_set_style_border_width(clrBtn, 1, LV_PART_MAIN);
  lv_obj_set_style_border_color(clrBtn, lv_color_hex(kColGold), LV_PART_MAIN);
  lv_obj_add_event_cb(clrBtn, onNameClearClicked, LV_EVENT_CLICKED, nullptr);

  lv_obj_t *okBtn = makeButton(gNameKeyContainer, 252, 144, 64, 44, kColGreen,
                               "OK", &lv_font_montserrat_16, kColWhite, 5);
  lv_obj_add_event_cb(okBtn, onNameOkClicked, LV_EVENT_CLICKED, nullptr);

  updateKeyboardLabels();
}

// ---------- Setup Screen ----------

void onSetupResumeClicked(lv_event_t *e) {
  static_cast<void>(e);
  refreshScorepad(false);
  showScreen(ScreenId::kScorepad);
}

void onSetupCountClicked(lv_event_t *e) {
  gSetupPlayerCount = static_cast<uint8_t>(reinterpret_cast<uintptr_t>(lv_event_get_user_data(e)));
  refreshSetupUi();
}

void onSetupNameClicked(lv_event_t *e) {
  const uint8_t p = static_cast<uint8_t>(reinterpret_cast<uintptr_t>(lv_event_get_user_data(e)));
  openNameEditor(p, ScreenId::kSetup);
}

void onSetupRuleClicked(lv_event_t *e) {
  static_cast<void>(e);
  gSetupForbidExactSum = !gSetupForbidExactSum;
  refreshSetupUi();
}

void onSetupStartClicked(lv_event_t *e) {
  static_cast<void>(e);
  if (gState == nullptr) {
    return;
  }
  startNewGame(*gState, gSetupPlayerCount, gSetupForbidExactSum);
  saveGameState(*gState);
  refreshScorepad(true);
  showScreen(ScreenId::kScorepad);
}

void refreshSetupUi() {
  if (gState == nullptr) {
    return;
  }
  if (gState->gameActive) {
    lv_obj_clear_flag(gSetupResumeBtn, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_add_flag(gSetupResumeBtn, LV_OBJ_FLAG_HIDDEN);
  }

  for (uint8_t i = 0; i < 4; i++) {
    const uint8_t c = static_cast<uint8_t>(kMinPlayers + i);
    const bool active = (c == gSetupPlayerCount);
    lv_obj_set_style_bg_color(gSetupCountBtns[i], lv_color_hex(active ? kColBlue : kColWhite), LV_PART_MAIN);
    lv_obj_set_style_border_color(gSetupCountBtns[i], lv_color_hex(active ? kColBlueDark : kColSubBorder), LV_PART_MAIN);
    lv_obj_t *lbl = lv_obj_get_child(gSetupCountBtns[i], 0);
    if (lbl != nullptr) {
      lv_obj_set_style_text_color(lbl, lv_color_hex(active ? kColWhite : kColTextDark), LV_PART_MAIN);
    }
  }

  char hintBuf[20];
  snprintf(hintBuf, sizeof(hintBuf), "(%u Runden)", maxRoundsForPlayers(gSetupPlayerCount));
  lv_label_set_text(gSetupRoundsHintLabel, hintBuf);

  for (uint8_t p = 0; p < kMaxPlayers; p++) {
    if (p < gSetupPlayerCount) {
      lv_obj_clear_flag(gSetupNameBtns[p], LV_OBJ_FLAG_HIDDEN);
      char buf[24];
      snprintf(buf, sizeof(buf), "%u. %s  " LV_SYMBOL_EDIT, p + 1, gState->playerNames[p]);
      lv_label_set_text(gSetupNameLabels[p], buf);
    } else {
      lv_obj_add_flag(gSetupNameBtns[p], LV_OBJ_FLAG_HIDDEN);
    }
  }

  lv_label_set_text(gSetupRuleLabel, gSetupForbidExactSum ? "Summe!=R: AN" : "Summe!=R: AUS");
  lv_obj_set_style_bg_color(gSetupRuleBtn, lv_color_hex(gSetupForbidExactSum ? kColGoldDark : kColHeaderBg), LV_PART_MAIN);
  lv_obj_set_style_text_color(gSetupRuleLabel, lv_color_hex(gSetupForbidExactSum ? kColWhite : kColTextDark), LV_PART_MAIN);
}

void buildSetupScreen() {
  gSetupScreen = makePlainBox(lv_scr_act(), 0, 0, kScreenWidth, kScreenHeight, kColPaperBg);

  lv_obj_t *top = makePlainBox(gSetupScreen, 0, 0, kScreenWidth, 30, kColNavy);
  makeLabel(top, 8, 6, 200, 18, "WIZARD - Neues Spiel", &lv_font_montserrat_16, kColGold, LV_TEXT_ALIGN_LEFT);

  gSetupResumeBtn = makeButton(top, 218, 3, 98, 24, kColSlateHeader, "Fortsetzen " LV_SYMBOL_RIGHT,
                               &lv_font_montserrat_12, kColWhite, 4);
  lv_obj_add_event_cb(gSetupResumeBtn, onSetupResumeClicked, LV_EVENT_CLICKED, nullptr);

  makeLabel(gSetupScreen, 8, 42, 60, 18, "Spieler:", &lv_font_montserrat_14, kColTextDark, LV_TEXT_ALIGN_LEFT);

  for (uint8_t i = 0; i < 4; i++) {
    const uint8_t c = static_cast<uint8_t>(kMinPlayers + i);
    char cBuf[4];
    snprintf(cBuf, sizeof(cBuf), "%u", c);
    lv_obj_t *btn = makeButton(gSetupScreen, static_cast<lv_coord_t>(68 + i * 44), 35, 40, 32,
                               kColWhite, cBuf, &lv_font_montserrat_16, kColTextDark, 5);
    lv_obj_set_style_border_width(btn, 2, LV_PART_MAIN);
    lv_obj_set_style_border_color(btn, lv_color_hex(kColSubBorder), LV_PART_MAIN);
    lv_obj_add_event_cb(btn, onSetupCountClicked, LV_EVENT_CLICKED, reinterpret_cast<void *>(static_cast<uintptr_t>(c)));
    gSetupCountBtns[i] = btn;
  }

  gSetupRoundsHintLabel = makeLabel(gSetupScreen, 246, 43, 70, 18, "(15 Runden)", &lv_font_montserrat_12, kColTextMuted, LV_TEXT_ALIGN_RIGHT);

  // 2x3 player name buttons
  for (uint8_t p = 0; p < kMaxPlayers; p++) {
    const uint8_t col = static_cast<uint8_t>(p % 2);
    const uint8_t row = static_cast<uint8_t>(p / 2);
    const lv_coord_t x = static_cast<lv_coord_t>(6 + col * 158);
    const lv_coord_t y = static_cast<lv_coord_t>(76 + row * 38);

    lv_obj_t *btn = makeButton(gSetupScreen, x, y, 150, 34, kColWhite, "",
                               &lv_font_montserrat_14, kColTextDark, 5, &gSetupNameLabels[p]);
    lv_obj_set_style_border_width(btn, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(btn, lv_color_hex(kColGridBorder), LV_PART_MAIN);
    lv_obj_add_event_cb(btn, onSetupNameClicked, LV_EVENT_CLICKED, reinterpret_cast<void *>(static_cast<uintptr_t>(p)));
    gSetupNameBtns[p] = btn;
  }

  gSetupRuleBtn = makeButton(gSetupScreen, 6, 196, 144, 36, kColHeaderBg, "Summe!=R: AUS",
                             &lv_font_montserrat_14, kColTextDark, 6, &gSetupRuleLabel);
  lv_obj_set_style_border_width(gSetupRuleBtn, 1, LV_PART_MAIN);
  lv_obj_set_style_border_color(gSetupRuleBtn, lv_color_hex(kColSubBorder), LV_PART_MAIN);
  lv_obj_add_event_cb(gSetupRuleBtn, onSetupRuleClicked, LV_EVENT_CLICKED, nullptr);

  lv_obj_t *startBtn = makeButton(gSetupScreen, 156, 196, 158, 36, kColGreen,
                                  "STARTEN " LV_SYMBOL_RIGHT, &lv_font_montserrat_16, kColWhite, 6);
  lv_obj_add_event_cb(startBtn, onSetupStartClicked, LV_EVENT_CLICKED, nullptr);
}

// ---------- Rankings Screen (Pre-allocated once, updated in place) ----------

void onRankBackClicked(lv_event_t *e) {
  static_cast<void>(e);
  refreshScorepad(false);
  showScreen(ScreenId::kScorepad);
}

void onRankNewGameClicked(lv_event_t *e) {
  static_cast<void>(e);
  openSetupScreen();
}

void refreshRankingsUi() {
  if (gState == nullptr) {
    return;
  }
  lv_label_set_text(gRankTitleLabel, gState->phase == RoundPhase::kGameOver ? "ENDERGEBNIS" : "RANGLISTE");

  PlayerStanding standings[kMaxPlayers];
  const uint8_t count = computeStandings(*gState, standings);

  for (uint8_t i = 0; i < kMaxPlayers; i++) {
    if (i >= count) {
      lv_obj_add_flag(gRankRows[i], LV_OBJ_FLAG_HIDDEN);
      continue;
    }
    lv_obj_clear_flag(gRankRows[i], LV_OBJ_FLAG_HIDDEN);

    const PlayerStanding &st = standings[i];
    uint32_t rowBg = kColWhite;
    uint32_t borderCol = kColSubBorder;
    if (st.rank == 1) {
      rowBg = 0xFEF3C7;  // Gold tint
      borderCol = kColGold;
    } else if (st.rank == 2) {
      rowBg = 0xE2E8F0;  // Silver tint
      borderCol = 0x64748B;
    } else if (st.rank == 3) {
      rowBg = 0xFFEDD5;  // Bronze tint
      borderCol = 0xEA580C;
    }

    lv_obj_set_style_bg_color(gRankRows[i], lv_color_hex(rowBg), LV_PART_MAIN);
    lv_obj_set_style_border_color(gRankRows[i], lv_color_hex(borderCol), LV_PART_MAIN);

    char rankBuf[8];
    snprintf(rankBuf, sizeof(rankBuf), "%u.", st.rank);
    lv_label_set_text(gRankPosLbls[i], rankBuf);
    lv_label_set_text(gRankNameLbls[i], gState->playerNames[st.playerIdx]);

    char hitsBuf[18];
    snprintf(hitsBuf, sizeof(hitsBuf), "%u/%u Tr.", st.hits, st.roundsPlayed);
    lv_label_set_text(gRankHitsLbls[i], hitsBuf);

    char scoreBuf[16];
    if (st.score == 0) {
      snprintf(scoreBuf, sizeof(scoreBuf), "0");
    } else {
      snprintf(scoreBuf, sizeof(scoreBuf), "%+d", st.score);
    }
    lv_label_set_text(gRankScoreLbls[i], scoreBuf);
    lv_obj_set_style_text_color(gRankScoreLbls[i], lv_color_hex(st.score < 0 ? kColRedText : kColTextDark), LV_PART_MAIN);
  }
}

void buildRankingsScreen() {
  gRankingsScreen = makePlainBox(lv_scr_act(), 0, 0, kScreenWidth, kScreenHeight, kColPaperBg);

  lv_obj_t *top = makePlainBox(gRankingsScreen, 0, 0, kScreenWidth, 30, kColNavy);
  gRankTitleLabel = makeLabel(top, 0, 6, kScreenWidth, 18, "RANGLISTE", &lv_font_montserrat_16, kColGold, LV_TEXT_ALIGN_CENTER);

  lv_obj_t *listCont = makePlainBox(gRankingsScreen, 8, 36, 304, 162, kColPaperBg);
  for (uint8_t i = 0; i < kMaxPlayers; i++) {
    lv_obj_t *row = makePlainBox(listCont, 0, static_cast<lv_coord_t>(i * 27), 304, 24, kColWhite, 5);
    lv_obj_set_style_border_width(row, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(row, lv_color_hex(kColSubBorder), LV_PART_MAIN);

    gRankRows[i] = row;
    gRankPosLbls[i] = makeLabel(row, 8, 4, 28, 16, "", &lv_font_montserrat_14, kColTextDark, LV_TEXT_ALIGN_LEFT);
    gRankNameLbls[i] = makeLabel(row, 38, 4, 120, 16, "", &lv_font_montserrat_14, kColTextDark, LV_TEXT_ALIGN_LEFT);
    gRankHitsLbls[i] = makeLabel(row, 162, 5, 68, 16, "", &lv_font_montserrat_12, kColTextMuted, LV_TEXT_ALIGN_RIGHT);
    gRankScoreLbls[i] = makeLabel(row, 234, 4, 62, 16, "", &lv_font_montserrat_14, kColTextDark, LV_TEXT_ALIGN_RIGHT);
  }

  lv_obj_t *backBtn = makeButton(gRankingsScreen, 8, 202, 148, 32, kColBlue,
                                 LV_SYMBOL_LEFT " Block", &lv_font_montserrat_14, kColWhite, 6);
  lv_obj_add_event_cb(backBtn, onRankBackClicked, LV_EVENT_CLICKED, nullptr);

  lv_obj_t *newBtn = makeButton(gRankingsScreen, 164, 202, 148, 32, kColGoldDark,
                                "Neues Spiel", &lv_font_montserrat_14, kColWhite, 6);
  lv_obj_add_event_cb(newBtn, onRankNewGameClicked, LV_EVENT_CLICKED, nullptr);
}

// ---------- Options Overlay ----------

void onOptBrightnessMinus(lv_event_t *e) {
  static_cast<void>(e);
  if (gState == nullptr) {
    return;
  }
  gState->brightnessPercent = nextBacklightStep(gState->brightnessPercent, -1);
  setBacklightBrightness(gState->brightnessPercent);
  saveGameState(*gState);
  refreshOptionsUi();
}

void onOptBrightnessPlus(lv_event_t *e) {
  static_cast<void>(e);
  if (gState == nullptr) {
    return;
  }
  gState->brightnessPercent = nextBacklightStep(gState->brightnessPercent, 1);
  setBacklightBrightness(gState->brightnessPercent);
  saveGameState(*gState);
  refreshOptionsUi();
}

void onOptRuleToggle(lv_event_t *e) {
  static_cast<void>(e);
  if (gState == nullptr) {
    return;
  }
  gState->forbidExactBidSum = !gState->forbidExactBidSum;
  saveGameState(*gState);
  refreshOptionsUi();
}

void onOptDealerCycle(lv_event_t *e) {
  static_cast<void>(e);
  if (gState == nullptr) {
    return;
  }
  gState->firstDealer = static_cast<uint8_t>((gState->firstDealer + 1) % gState->playerCount);
  saveGameState(*gState);
  refreshScorepad(false);
  refreshOptionsUi();
}

void onOptResetClicked(lv_event_t *e) {
  static_cast<void>(e);
  if (!gOptionsResetArmed) {
    gOptionsResetArmed = true;
    refreshOptionsUi();
    return;
  }
  closeOptionsOverlay();
  openSetupScreen();
}

void onOptCloseClicked(lv_event_t *e) {
  static_cast<void>(e);
  closeOptionsOverlay();
}

void refreshOptionsUi() {
  if (gState == nullptr) {
    return;
  }
  char brBuf[12];
  snprintf(brBuf, sizeof(brBuf), "%u%%", gState->brightnessPercent);
  lv_label_set_text(gOptBrightnessLabel, brBuf);

  lv_label_set_text(gOptRuleLabel, gState->forbidExactBidSum ? "AN" : "AUS");
  lv_obj_set_style_bg_color(gOptRuleBtn, lv_color_hex(gState->forbidExactBidSum ? kColGoldDark : kColHeaderBg), LV_PART_MAIN);
  lv_obj_set_style_text_color(gOptRuleLabel, lv_color_hex(gState->forbidExactBidSum ? kColWhite : kColTextDark), LV_PART_MAIN);

  const uint8_t dealer = getDealerForRound(*gState, gState->currentRound);
  char dBuf[28];
  snprintf(dBuf, sizeof(dBuf), "Geber: %s " LV_SYMBOL_RIGHT, gState->playerNames[dealer]);
  lv_label_set_text(gOptDealerLabel, dBuf);

  lv_label_set_text(gOptResetLabel, gOptionsResetArmed ? "Bestaetigen?" : "Neues Spiel");
  lv_obj_set_style_bg_color(gOptResetBtn, lv_color_hex(gOptionsResetArmed ? kColRed : kColGoldDark), LV_PART_MAIN);
}

void buildOptionsOverlay() {
  gOptionsOverlay = lv_obj_create(lv_scr_act());
  lv_obj_remove_style_all(gOptionsOverlay);
  lv_obj_set_pos(gOptionsOverlay, 0, 0);
  lv_obj_set_size(gOptionsOverlay, kScreenWidth, kScreenHeight);
  lv_obj_set_style_bg_color(gOptionsOverlay, lv_color_hex(0x000000), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(gOptionsOverlay, LV_OPA_60, LV_PART_MAIN);
  lv_obj_clear_flag(gOptionsOverlay, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_t *card = makePlainBox(gOptionsOverlay, 20, 20, 280, 200, kColWhite, 8);
  lv_obj_set_style_border_width(card, 2, LV_PART_MAIN);
  lv_obj_set_style_border_color(card, lv_color_hex(kColNavy), LV_PART_MAIN);

  lv_obj_t *hdr = makePlainBox(card, 0, 0, 280, 28, kColNavy, 0);
  makeLabel(hdr, 0, 6, 280, 18, "OPTIONEN", &lv_font_montserrat_14, kColGold, LV_TEXT_ALIGN_CENTER);

  // Brightness row
  makeLabel(card, 12, 42, 92, 18, "Helligkeit", &lv_font_montserrat_14, kColTextDark, LV_TEXT_ALIGN_LEFT);
  lv_obj_t *brMinus = makeButton(card, 134, 36, 36, 28, kColHeaderBg, LV_SYMBOL_MINUS, &lv_font_montserrat_14, kColTextDark, 4);
  lv_obj_add_event_cb(brMinus, onOptBrightnessMinus, LV_EVENT_CLICKED, nullptr);
  gOptBrightnessLabel = makeLabel(card, 174, 42, 54, 18, "75%", &lv_font_montserrat_14, kColTextDark, LV_TEXT_ALIGN_CENTER);
  lv_obj_t *brPlus = makeButton(card, 232, 36, 36, 28, kColHeaderBg, LV_SYMBOL_PLUS, &lv_font_montserrat_14, kColTextDark, 4);
  lv_obj_add_event_cb(brPlus, onOptBrightnessPlus, LV_EVENT_CLICKED, nullptr);

  // Rule row
  makeLabel(card, 12, 80, 148, 18, "Regel Summe != R", &lv_font_montserrat_14, kColTextDark, LV_TEXT_ALIGN_LEFT);
  gOptRuleBtn = makeButton(card, 188, 74, 80, 28, kColHeaderBg, "AUS", &lv_font_montserrat_14, kColTextDark, 4, &gOptRuleLabel);
  lv_obj_add_event_cb(gOptRuleBtn, onOptRuleToggle, LV_EVENT_CLICKED, nullptr);

  // Dealer rotation row
  lv_obj_t *dealerBtn = makeButton(card, 12, 112, 256, 30, kColRowActive, "Geber: -",
                                   &lv_font_montserrat_14, kColTextDark, 5, &gOptDealerLabel);
  lv_obj_set_style_border_width(dealerBtn, 1, LV_PART_MAIN);
  lv_obj_set_style_border_color(dealerBtn, lv_color_hex(kColGold), LV_PART_MAIN);
  lv_obj_add_event_cb(dealerBtn, onOptDealerCycle, LV_EVENT_CLICKED, nullptr);

  // Reset + Close buttons
  gOptResetBtn = makeButton(card, 12, 154, 124, 34, kColGoldDark, "Neues Spiel",
                            &lv_font_montserrat_14, kColWhite, 5, &gOptResetLabel);
  lv_obj_add_event_cb(gOptResetBtn, onOptResetClicked, LV_EVENT_CLICKED, nullptr);

  lv_obj_t *closeBtn = makeButton(card, 144, 154, 124, 34, kColNavy, "Schliessen",
                                  &lv_font_montserrat_14, kColWhite, 5);
  lv_obj_add_event_cb(closeBtn, onOptCloseClicked, LV_EVENT_CLICKED, nullptr);

  lv_obj_add_flag(gOptionsOverlay, LV_OBJ_FLAG_HIDDEN);
}

void showScreen(ScreenId id) {
  gCurrentScreen = id;
  lv_obj_t *screens[] = {gScorepadScreen, gEntryScreen, gNameScreen, gSetupScreen, gRankingsScreen};
  for (uint8_t i = 0; i < 5; i++) {
    if (screens[i] == nullptr) {
      continue;
    }
    if (i == static_cast<uint8_t>(id)) {
      lv_obj_clear_flag(screens[i], LV_OBJ_FLAG_HIDDEN);
    } else {
      lv_obj_add_flag(screens[i], LV_OBJ_FLAG_HIDDEN);
    }
  }
}

}  // namespace

void initWizardUi(WizardGameState &state) {
  gState = &state;
  initStyles();

  buildScorepadScreen();
  buildEntryScreen();
  buildNameScreen();
  buildSetupScreen();
  buildRankingsScreen();
  buildOptionsOverlay();

  if (state.gameActive) {
    refreshScorepad(true);
    showScreen(ScreenId::kScorepad);
  } else {
    gSetupPlayerCount = state.playerCount;
    gSetupForbidExactSum = state.forbidExactBidSum;
    refreshSetupUi();
    showScreen(ScreenId::kSetup);
  }
}
