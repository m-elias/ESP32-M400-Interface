// Elecrow CrowPanel 2.1" rotary display (ESP32-S3R8, ST7701S 480x480 RGB panel).
// Pins, power-up order and panel set-up follow Elecrow's own examples (Board21.h):
//   I2C SDA 38 / SCL 39; PCF8574 I/O expander at 0x21 (P0, P2, P3, P4 power and resets,
//   P5 = knob push, active low); backlight PWM on GPIO6; knob A/B on GPIO42 / GPIO4;
//   touch controller at 0x15 on the same I2C bus (reset P0, interrupt P2).
// SPDX-License-Identifier: GPL-3.0-or-later
#include "hw.h"
#include <esp_lcd_panel_rgb.h>
#include <Wire.h>
#include <PCF8574.h>

namespace hw {

static constexpr int SDA_PIN = 38, SCL_PIN = 39;
static constexpr int BACKLIGHT_PIN = 6;
static constexpr int LED_PIN = 43;
static constexpr int ENC_A = 42, ENC_B = 4;

static PCF8574 pcf(0x21);
static Arduino_DataBus *bus = new Arduino_SWSPI(GFX_NOT_DEFINED, 16, 2, 1, GFX_NOT_DEFINED);
static Arduino_ESP32RGBPanel *rgb = new Arduino_ESP32RGBPanel(
  40, 7, 15, 41, 46, 3, 8, 18, 17, 14, 13, 12, 11, 10, 9,
  5, 45, 48, 47, 21, 1, 10, 4, 20, 1, 10, 4, 20, 0, 12000000,
  false, 0, 0, 480 * 20);
static Arduino_RGB_Display *panel = new Arduino_RGB_Display(
  W, H, rgb, 0, true, bus, GFX_NOT_DEFINED, st7701_type5_init_operations, sizeof(st7701_type5_init_operations));
static Arduino_Canvas *canvas = new Arduino_Canvas(W, H, panel);

// ---- knob (quadrature, 2 transitions per click on this board's encoder) ----
static volatile int s_steps = 0;
static volatile uint8_t s_last = 0;
static const int8_t TRANS[16] = {0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0};

static void IRAM_ATTR onEdge() {
  const uint8_t s = (digitalRead(ENC_A) << 1) | digitalRead(ENC_B);
  s_steps += TRANS[(s_last << 2) | s];
  s_last = s;
}

int takeTurns() {
  noInterrupts();
  const int detents = s_steps / 2;     // keep the remainder for the next call
  s_steps -= detents * 2;
  interrupts();
  return detents;
}

static void pollTouch(uint32_t now);

// ---- push button (on the I/O expander, polled) ----
static bool     s_raw = false, s_down = false;
static uint32_t s_rawAt = 0, s_downAt = 0, s_lastPoll = 0;

void loop() {
  const uint32_t now = millis();
  if (now - s_lastPoll < 8) return;
  s_lastPoll = now;
  const bool raw = pcf.digitalRead(P5, true) == LOW;
  if (raw != s_raw) { s_raw = raw; s_rawAt = now; }
  if (s_raw != s_down && now - s_rawAt >= 30) { s_down = s_raw; if (s_down) s_downAt = now; }
  pollTouch(now);
}
bool buttonDown() { return s_down; }
uint32_t buttonHeldMs() { return s_down ? millis() - s_downAt : 0; }

// ---- touch screen: CST816-type controller at 0x15, polled (its interrupt is on the expander) ----
// Registers from 0x01: gesture, finger count, X high/low, Y high/low (the same layout on the
// FT3267-compatible CST826). Swipes are worked out here from where the finger went down and up.
static constexpr uint8_t TOUCH_ADDR = 0x15;
static constexpr int SWIPE_PX = 70;           // this far (mostly one way) is a swipe
static constexpr int TAP_PX = 25;             // within this, a tap
static bool s_touch = false, s_touchOk = true;
static int s_tx0 = 0, s_ty0 = 0, s_tx = 0, s_ty = 0;
static uint32_t s_lastTouchPoll = 0, s_touchErrAt = 0;
static Gesture s_gesture = Gesture::None;

static void pollTouch(uint32_t now) {
  if (now - s_lastTouchPoll < 20) return;
  s_lastTouchPoll = now;
  if (!s_touchOk && now - s_touchErrAt < 5000) return;   // not answering: try again later
  Wire.beginTransmission(TOUCH_ADDR);
  Wire.write(0x01);
  if (Wire.endTransmission(false) != 0 || Wire.requestFrom(TOUCH_ADDR, (uint8_t)6) != 6) {
    if (s_touchOk) Serial.println("hw: touch controller not answering");
    s_touchOk = false; s_touchErrAt = now;
    return;
  }
  if (!s_touchOk) Serial.println("hw: touch controller answering");
  s_touchOk = true;
  uint8_t d[6];
  for (int i = 0; i < 6; i++) d[i] = Wire.read();
  const bool down = (d[1] & 0x0F) > 0;
  const int x = ((d[2] & 0x0F) << 8) | d[3], y = ((d[4] & 0x0F) << 8) | d[5];
  if (down) {
    if (!s_touch) { s_tx0 = x; s_ty0 = y; }
    s_tx = x; s_ty = y;
    s_touch = true;
  } else if (s_touch) {                        // finger lifted: what was it?
    s_touch = false;
    const int dx = s_tx - s_tx0, dy = s_ty - s_ty0;
    if (abs(dx) >= SWIPE_PX && abs(dx) > 2 * abs(dy)) s_gesture = dx < 0 ? Gesture::SwipeLeft : Gesture::SwipeRight;
    else if (abs(dy) >= SWIPE_PX && abs(dy) > 2 * abs(dx)) s_gesture = dy < 0 ? Gesture::SwipeUp : Gesture::SwipeDown;
    else if (abs(dx) <= TAP_PX && abs(dy) <= TAP_PX) s_gesture = Gesture::Tap;
  }
}

Gesture takeGesture() { const Gesture g = s_gesture; s_gesture = Gesture::None; return g; }
bool touching() { return s_touch; }

// ---- screen ----
void backlight(uint8_t percent) {
  ledcWrite(BACKLIGHT_PIN, (uint32_t)min<uint8_t>(percent, 100) * 255 / 100);
}

// Writing flash (a firmware upload) stalls PSRAM, where the screen picture lives; the
// panel then loses its place and the picture scrambles or drifts. Restarting the
// panel's refresh puts it back. Arduino_GFX keeps the panel handle private; this reads it
// through the standard explicit-instantiation access rule.
struct PanelTag { using type = esp_lcd_panel_handle_t Arduino_ESP32RGBPanel::*; friend type grab(PanelTag); };
template <typename Tag, typename Tag::type M> struct Grab { friend typename Tag::type grab(Tag) { return M; } };
template struct Grab<PanelTag, &Arduino_ESP32RGBPanel::_panel_handle>;

void resyncScreen() {
  if (esp_lcd_panel_handle_t h = rgb->*grab(PanelTag{})) esp_lcd_rgb_panel_restart(h);
  canvas->flush();
}

// Just before a restart: backlight off and the panel's refresh stopped, so the chip can
// reset cleanly (with the refresh still reading PSRAM it sometimes ends in a watchdog
// reset instead).
void stopScreen() {
  backlight(0);
  esp_lcd_panel_handle_t &h = rgb->*grab(PanelTag{});
  if (h) { esp_lcd_panel_del(h); h = nullptr; }
}

Arduino_GFX *gfx() { return canvas; }
void show() { canvas->flush(); }

void begin() {
  Wire.begin(SDA_PIN, SCL_PIN);
  pcf.pinMode(P0, OUTPUT); pcf.pinMode(P2, OUTPUT); pcf.pinMode(P3, OUTPUT); pcf.pinMode(P4, OUTPUT);
  pcf.pinMode(P5, INPUT_PULLUP);
  pcf.begin();
  // Elecrow's power and reset order for the panel.
  pcf.digitalWrite(P3, HIGH); delay(50);
  pcf.digitalWrite(P4, LOW);  delay(100);
  pcf.digitalWrite(P4, HIGH); delay(100);
  pcf.digitalWrite(P0, LOW);  delay(100);
  pcf.digitalWrite(P0, HIGH); delay(100);
  pcf.digitalWrite(P2, HIGH);

  pinMode(BACKLIGHT_PIN, OUTPUT);
  ledcAttach(BACKLIGHT_PIN, 5000, 8);
  backlight(0);                                   // on once the first picture is drawn
  pinMode(LED_PIN, OUTPUT); digitalWrite(LED_PIN, LOW);

  if (!canvas->begin()) Serial.println("hw: screen buffer could not be allocated (PSRAM?)");
  bus->beginWrite(); bus->writeCommand(0x36); bus->write(0x08); bus->endWrite();   // panel orientation
  canvas->fillScreen(0x0000);
  canvas->flush();

  pinMode(ENC_A, INPUT); pinMode(ENC_B, INPUT);
  s_last = (digitalRead(ENC_A) << 1) | digitalRead(ENC_B);
  attachInterrupt(ENC_A, onEdge, CHANGE);
  attachInterrupt(ENC_B, onEdge, CHANGE);
}

}  // namespace hw
