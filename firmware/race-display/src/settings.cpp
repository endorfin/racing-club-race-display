#include "settings.h"

#include <Preferences.h>

#define NAMESPACE "race_display"

void settingsLoad(Settings &settings) {
  Preferences store;
  store.begin(NAMESPACE, false);
  settings.ssid = store.getString("wifi_ssid", "");
  settings.password = store.getString("wifi_password", "");
  settings.orientation = store.getUChar("orientation", 0) & 3;
  settings.brightness = constrain(store.getUChar("brightness", 80), 10, 100);
  uint8_t panel = store.getUChar("panel", 0);
  settings.panel = panel <= 2 ? (PanelChoice)panel : PanelChoice::Detect;
  settings.mirrored = store.getBool("mirrored", false);
  settings.inverted = store.getBool("inverted", false);
  settings.best = store.getBool("best", true);
  settings.interval = constrain(store.getUShort("interval", 10), INTERVAL_MIN, INTERVAL_MAX);
  store.end();
}

void settingsSave(const Settings &settings) {
  Preferences store;
  store.begin(NAMESPACE, false);
  store.putString("wifi_ssid", settings.ssid);
  store.putString("wifi_password", settings.password);
  store.putUChar("orientation", settings.orientation);
  store.putUChar("brightness", settings.brightness);
  store.putUChar("panel", (uint8_t)settings.panel);
  store.putBool("mirrored", settings.mirrored);
  store.putBool("inverted", settings.inverted);
  store.putBool("best", settings.best);
  store.putUShort("interval", settings.interval);
  store.end();
}
