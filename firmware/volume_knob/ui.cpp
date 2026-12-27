// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui.h"
#include "hw.h"
#include "soundboard.h"
#include <U8g2lib.h>     // only for its fonts

namespace ui {

// This panel takes its colours blue-first (red and blue showed swapped), so pack them that way.
static constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return ((b & 0xF8) << 8) | ((g & 0xFC) << 3) | (r >> 3);
}
static constexpr uint16_t BG = rgb(0x0B, 0x0F, 0x14), BG_MUTED = rgb(0x2A, 0x0E, 0x10);
static constexpr uint16_t TRACK = rgb(0x1E, 0x26, 0x32), TRACK_MUTED = rgb(0x3A, 0x1A, 0x1D);
// Ring colour by level: green below +1 dB, yellow +1 to +5, orange +6 to +10; red when muted.
static constexpr uint16_t GREEN = rgb(0x22, 0xC5, 0x5E), YELLOW = rgb(0xFA, 0xCC, 0x15), ORANGE = rgb(0xF9, 0x73, 0x16);
static constexpr uint16_t RED_ARC = rgb(0xEF, 0x44, 0x44);
static uint16_t ringColour(int16_t t) { return t < 10 ? GREEN : t < 60 ? YELLOW : ORANGE; }
static constexpr uint16_t TEXT = rgb(0xF2, 0xF5, 0xF8), DIM = rgb(0x9A, 0xA4, 0xB2), HINT = rgb(0x7C, 0x86, 0x94);
static constexpr uint16_t RED = rgb(0xFF, 0x6B, 0x6B), PINK = rgb(0xE8, 0xB4, 0xB4), AMBER = rgb(0xF5, 0xB7, 0x40);

static constexpr int CX = 240, CY = 240, R_OUT = 212, R_IN = 192;   // arc ring
static constexpr float A0 = 135, SWEEP = 270;                         // from bottom-left, clockwise

static View s_last;
static bool s_drawn = false;

// Fader-style position for a level (tenths of a dB): +10 at the end, 0 at three quarters.
float levelToFraction(int16_t t) {
  if (t == soundboard::LEVEL_INF || t == soundboard::LEVEL_UNKNOWN) return 0;
  static const int16_t L[] = {-800, -600, -400, -300, -200, -100, 0, 100};
  static const float F[] = {0.02f, 0.08f, 0.20f, 0.29f, 0.40f, 0.55f, 0.75f, 1.0f};
  if (t <= L[0]) return F[0];
  for (int i = 1; i < 8; i++)
    if (t <= L[i]) return F[i - 1] + (F[i] - F[i - 1]) * (t - L[i - 1]) / float(L[i] - L[i - 1]);
  return 1;
}

static void arc(Arduino_GFX *g, float from, float to, uint16_t c) {   // fractions 0..1 of the sweep
  if (to <= from) return;
  float a = A0 + SWEEP * from, b = A0 + SWEEP * to;
  if (b > 360 && a < 360) { g->fillArc(CX, CY, R_OUT, R_IN, a, 360, c); a = 360; }
  g->fillArc(CX, CY, R_OUT, R_IN, fmodf(a, 360), b > 360 ? b - 360 : b, c);
  // round ends
  const float rm = (R_OUT + R_IN) / 2.0f, rr = (R_OUT - R_IN) / 2.0f;
  for (float ang : {A0 + SWEEP * from, A0 + SWEEP * to}) {
    const float rad = ang * PI / 180;
    g->fillCircle(CX + rm * cosf(rad), CY + rm * sinf(rad), rr, c);
  }
}

static void tick(Arduino_GFX *g, float f, uint16_t c) {
  const float rad = (A0 + SWEEP * f) * PI / 180;
  for (int w = -3; w <= 3; w++) {
    const float dx = -sinf(rad) * w * 0.5f, dy = cosf(rad) * w * 0.5f;
    g->drawLine(CX + (R_IN - 14) * cosf(rad) + dx, CY + (R_IN - 14) * sinf(rad) + dy,
                CX + (R_OUT + 12) * cosf(rad) + dx, CY + (R_OUT + 12) * sinf(rad) + dy, c);
  }
}

// Text centred on x = CX with its baseline at y.
static void center(Arduino_GFX *g, const char *s, int y, const uint8_t *font, uint16_t c) {
  if (!s || !*s) return;
  g->setFont(font);
  g->setTextColor(c);
  int16_t x1, y1; uint16_t w, h;
  g->getTextBounds(s, 0, y, &x1, &y1, &w, &h);
  g->setCursor(CX - (int)w / 2 - x1, y);
  g->print(s);
}

static void fmtLevel(int16_t t, char *out, size_t n) {
  if (t == soundboard::LEVEL_UNKNOWN) { strlcpy(out, "--", n); return; }
  if (t == soundboard::LEVEL_INF) { strlcpy(out, "OFF", n); return; }
  if (t % 10 == 0) snprintf(out, n, "%d", t / 10);
  else snprintf(out, n, "%s%d.%d", t < 0 ? "-" : "", abs(t) / 10, abs(t) % 10);
}

// The mix at the top: its name, with the aux number in small type above it; just
// "AUX 13" (or "MAIN") when the M-400 has no name for it.
static void mixName(Arduino_GFX *g, const View &v) {
  if (v.tag[0]) center(g, v.tag, 118, u8g2_font_fub11_tr, HINT);
  center(g, v.label, 152, u8g2_font_fub17_tr, DIM);
}

static void drawLevel(Arduino_GFX *g, const View &v) {
  const bool muted = v.muted == 1;
  g->fillScreen(muted ? BG_MUTED : BG);
  const float f = levelToFraction(v.level);
  arc(g, 0, 1, muted ? TRACK_MUTED : TRACK);
  if (f > 0) arc(g, 0, f, muted ? RED_ARC : ringColour(v.level));
  if (v.maxLevel < 100) tick(g, levelToFraction(v.maxLevel), AMBER);

  mixName(g, v);
  char num[12];
  fmtLevel(v.level, num, sizeof(num));
  if (muted) {
    center(g, "MUTED", 268, u8g2_font_fub42_tr, RED);
    char when[40];
    if (v.level == soundboard::LEVEL_UNKNOWN) when[0] = 0;
    else if (v.level == soundboard::LEVEL_INF) strlcpy(when, "Off when on", sizeof(when));
    else snprintf(when, sizeof(when), "%s dB when on", num);
    center(g, when, 312, u8g2_font_fub17_tr, PINK);
    center(g, "Push or turn to unmute", 360, u8g2_font_fub14_tr, PINK);
  } else {
    if (v.level == soundboard::LEVEL_INF) center(g, num, 276, u8g2_font_fub42_tr, TEXT);
    else center(g, num, 290, u8g2_font_logisoso92_tn, TEXT);
    if (v.level != soundboard::LEVEL_INF && v.level != soundboard::LEVEL_UNKNOWN) center(g, "dB", 326, u8g2_font_fub20_tr, DIM);
    const bool atMax = v.maxLevel < 100 && v.level != soundboard::LEVEL_UNKNOWN && v.level != soundboard::LEVEL_INF && v.level >= v.maxLevel;
    if (atMax) center(g, "MAX LEVEL", 372, u8g2_font_fub14_tr, AMBER);
    else center(g, "Push to mute", 372, u8g2_font_fub14_tr, HINT);
  }
  if (v.sim) center(g, "SIMULATED MIXER", 420, u8g2_font_fub11_tr, AMBER);
}

static void drawMessage(Arduino_GFX *g, const View &v) {
  g->fillScreen(BG);
  arc(g, 0, 1, TRACK);
  mixName(g, v);
  center(g, v.title, 240, u8g2_font_fub25_tr, TEXT);
  center(g, v.line1, 290, u8g2_font_fub14_tr, HINT);
  center(g, v.line2, 322, u8g2_font_fub14_tr, HINT);
}

// Mostly one plain colour: while flash is written the panel repeats stale lines, which
// on a plain background look the same, so this screen stays readable during an upload.
static void drawUpdating(Arduino_GFX *g, const View &) {
  g->fillScreen(BG);
  center(g, "Updating", 240, u8g2_font_fub25_tr, TEXT);
  center(g, "Restarts when done", 290, u8g2_font_fub14_tr, HINT);
}

static void drawSetup(Arduino_GFX *g, const View &v) {
  g->fillScreen(BG);
  center(g, "SETUP", 140, u8g2_font_fub17_tr, DIM);
  center(g, "Join the Wi-Fi", 190, u8g2_font_fub17_tr, DIM);
  center(g, v.title, 236, u8g2_font_fub25_tr, TEXT);
  center(g, "then open", 284, u8g2_font_fub17_tr, DIM);
  center(g, v.line1, 330, u8g2_font_fub25_tr, TEXT);
  center(g, v.line2, 380, u8g2_font_fub11_tr, HINT);
}

static void drawBrightness(Arduino_GFX *g, const View &v) {
  g->fillScreen(BG);
  arc(g, 0, 1, TRACK);
  arc(g, 0, v.brightness / 100.0f, AMBER);
  center(g, "BRIGHTNESS", 150, u8g2_font_fub17_tr, DIM);
  char n[8]; snprintf(n, sizeof(n), "%u", v.brightness);
  center(g, n, 290, u8g2_font_logisoso92_tn, TEXT);
  center(g, "%", 326, u8g2_font_fub20_tr, DIM);
  center(g, "Turn to change, push to save", 368, u8g2_font_fub14_tr, HINT);
  center(g, v.line1, 404, u8g2_font_fub11_tr, HINT);   // the knob's own address
}

// Network details: labels right-aligned left of centre, values left-aligned right of it.
static void drawInfo(Arduino_GFX *g, const View &v) {
  g->fillScreen(BG);
  center(g, "NETWORK", 112, u8g2_font_fub17_tr, DIM);
  for (int i = 0; i < 6; i++) {
    const int y = 160 + i * 42;
    const char *label = v.rows[i][0], *value = v.rows[i][1];
    if (!label[0]) continue;
    g->setFont(u8g2_font_fub14_tr);
    int16_t x1, y1; uint16_t w, h;
    g->getTextBounds(label, 0, y, &x1, &y1, &w, &h);
    g->setTextColor(HINT);
    g->setCursor(CX - 10 - (int)w - x1, y);
    g->print(label);
    g->setTextColor(TEXT);
    g->setCursor(CX + 10, y);
    g->print(value);
  }
  center(g, "Swipe to go back", 420, u8g2_font_fub11_tr, HINT);
}

void begin() { s_drawn = false; }

void draw(const View &v) {
  if (s_drawn && !memcmp(&v, &s_last, sizeof(View))) return;
  Arduino_GFX *g = hw::gfx();
  switch (v.screen) {
    case Screen::Level:      drawLevel(g, v); break;
    case Screen::Message:    drawMessage(g, v); break;
    case Screen::Setup:      drawSetup(g, v); break;
    case Screen::Brightness: drawBrightness(g, v); break;
    case Screen::Info:       drawInfo(g, v); break;
    case Screen::Updating:   drawUpdating(g, v); break;
  }
  hw::show();
  s_last = v;
  s_drawn = true;
}

}  // namespace ui
