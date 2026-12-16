// Elecrow CrowPanel 2.1" rotary display (ESP32-S3R8, ST7701S 480x480 RGB panel).
// Pins, power-up order and panel set-up follow Elecrow's own examples (Board21.h):
//   I2C SDA 38 / SCL 39; PCF8574 I/O expander at 0x21 (P0, P2, P3, P4 power and resets,
//   P5 = knob push, active low); backlight PWM on GPIO6; knob A/B on GPIO42 / GPIO4.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "hw.h"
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
}
bool buttonDown() { return s_down; }
uint32_t buttonHeldMs() { return s_down ? millis() - s_downAt : 0; }

// ---- screen ----
void backlight(uint8_t percent) {
  ledcWrite(BACKLIGHT_PIN, (uint32_t)min<uint8_t>(percent, 100) * 255 / 100);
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
