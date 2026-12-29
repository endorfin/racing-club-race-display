#include "touch.h"

#include <Arduino.h>

// The XPT2046 has wires of its own, apart from the display and the SD card.
#define CLOCK 25
#define TO_CHIP 32
#define FROM_CHIP 39
#define SELECT 33
#define TOUCHED 36

#define PRESSURE_1 0xB0
#define PRESSURE_2 0xC0
#define ACROSS 0x90
#define DOWN 0xD0
#define EDGE_LOW 240
#define EDGE_HIGH 3800
#define PRESSED_MIN 200
#define POLL_MS 20
#define TAP_MS 60
#define TAP_MAX_MS 2000

static void tick() {
  digitalWrite(CLOCK, HIGH);
  delayMicroseconds(1);
  digitalWrite(CLOCK, LOW);
  delayMicroseconds(1);
}

static int measure(uint8_t command) {
  for (int bit = 7; bit >= 0; bit--) {
    digitalWrite(TO_CHIP, command >> bit & 1);
    tick();
  }
  digitalWrite(TO_CHIP, LOW);
  tick();
  int value = 0;
  for (int bit = 0; bit < 12; bit++) {
    value = value << 1 | digitalRead(FROM_CHIP);
    tick();
  }
  for (int bit = 0; bit < 3; bit++) tick();
  return value;
}

// Without a touch chip the pins float, so the line for "touched" alone proves nothing.
static bool pressed(int &across, int &along) {
  if (digitalRead(TOUCHED) != LOW) return false;
  digitalWrite(SELECT, LOW);
  int first = measure(PRESSURE_1), second = measure(PRESSURE_2);
  // The first value after the pressure is still settling.
  measure(ACROSS);
  across = measure(ACROSS);
  measure(DOWN);
  along = measure(DOWN);
  digitalWrite(SELECT, HIGH);
  return first > PRESSED_MIN && first < 4000 && second > first && second < 4095;
}

void touchBegin() {
  pinMode(CLOCK, OUTPUT);
  pinMode(TO_CHIP, OUTPUT);
  pinMode(SELECT, OUTPUT);
  pinMode(FROM_CHIP, INPUT);
  pinMode(TOUCHED, INPUT);
  digitalWrite(CLOCK, LOW);
  digitalWrite(SELECT, LOW);
  measure(PRESSURE_2);
  digitalWrite(SELECT, HIGH);
}

static int scaled(int value, int size, bool flipped) {
  int at = constrain((value - EDGE_LOW) * size / (EDGE_HIGH - EDGE_LOW), 0, size - 1);
  return flipped ? size - 1 - at : at;
}

bool touchTapped(uint8_t orientation, int width, int height, int &x, int &y) {
  static int32_t acrossSum, alongSum;
  static int samples;
  static uint32_t polledAt, downAt;
  static bool down;
  uint32_t now = millis();
  if (now - polledAt < POLL_MS) return false;
  polledAt = now;
  int across, along;
  bool held = pressed(across, along);
  if (held && !down) acrossSum = alongSum = samples = 0;
  if (held) {
    acrossSum += across;
    alongSum += along;
    samples++;
  }
  if (held == down) return false;
  down = held;
  if (down) {
    downAt = now;
    return false;
  }
  uint32_t lasted = now - downAt;
  if (lasted < TAP_MS || lasted > TAP_MAX_MS) return false;
  across = acrossSum / samples;
  along = alongSum / samples;
  bool upright = orientation & 1;
  x = scaled(upright ? along : across, width, orientation < 2);
  y = scaled(upright ? across : along, height, orientation == 0 || orientation == 3);
  printf("touch: %d,%d raw %d,%d\r\n", x, y, across, along);
  return true;
}
