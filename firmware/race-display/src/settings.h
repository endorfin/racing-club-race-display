#pragma once
#include <Arduino.h>

enum class PanelChoice : uint8_t { Detect, ST7789, ILI9341 };

struct Settings {
  String ssid;
  String password;
  uint8_t orientation;
  uint8_t brightness;
  PanelChoice panel;
  bool mirrored;
  bool inverted;
  bool best;
};

void settingsLoad(Settings &settings);
void settingsSave(const Settings &settings);
