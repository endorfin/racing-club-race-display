#pragma once
#include <Arduino.h>

enum class PanelChoice : uint8_t { Detect, ST7789, ILI9341 };

// Seconds a picture stays.
#define INTERVAL_MIN 3
#define INTERVAL_MAX 300

struct Settings {
  String ssid;
  String password;
  uint8_t orientation;
  uint8_t brightness;
  PanelChoice panel;
  bool mirrored;
  bool inverted;
  bool best;
  uint16_t interval;
};

void settingsLoad(Settings &settings);
void settingsSave(const Settings &settings);
