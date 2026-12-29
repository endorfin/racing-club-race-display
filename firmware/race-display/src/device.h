#pragma once
#include <Arduino.h>

#include "settings.h"

// What the page shows; the loop writes it, the web server reads a copy.
struct DeviceSnapshot {
  char ssid[33];
  char ip[16];
  char panel[8];
  bool wifi;
  bool setup;
  bool bluetooth;
  bool sdCard;
  uint8_t pictures;
  uint8_t orientation;
  uint8_t brightness;
  PanelChoice choice;
  bool mirrored;
  bool inverted;
  bool best;
  uint16_t interval;
};

enum class ActionKind : uint8_t { Config, Display, Test, Scan };

// Requests from the web server; the loop carries them out, since only it may touch display and WLAN.
struct DeviceAction {
  ActionKind kind;
  char ssid[33];
  char password[65];
  int8_t orientation;
  int8_t brightness;
  int8_t panel;
  int8_t mirrored;
  int8_t inverted;
  int8_t best;
  int16_t interval;
};

void deviceBegin();
void deviceWrite(const DeviceSnapshot &snapshot);
void deviceRead(DeviceSnapshot &snapshot);
bool devicePost(const DeviceAction &action);
bool deviceTake(DeviceAction &action);
String deviceScan();
void deviceScanned(const String &networks);
bool memoryTake(uint32_t wait);
void memoryGive();
