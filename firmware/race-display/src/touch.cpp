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
static bool pressed() {
  if (digitalRead(TOUCHED) != LOW) return false;
  digitalWrite(SELECT, LOW);
  int first = measure(PRESSURE_1), second = measure(PRESSURE_2);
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

bool touchTapped() {
  static uint32_t polledAt, downAt;
  static bool down;
  uint32_t now = millis();
  if (now - polledAt < POLL_MS) return false;
  polledAt = now;
  bool held = pressed();
  if (held == down) return false;
  down = held;
  if (down) {
    downAt = now;
    return false;
  }
  uint32_t lasted = now - downAt;
  return lasted >= TAP_MS && lasted <= TAP_MAX_MS;
}
