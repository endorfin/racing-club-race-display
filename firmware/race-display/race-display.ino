#include <Arduino.h>
#include <esp_mac.h>

#include "src/bluetooth.h"
#include "src/demo.h"
#include "src/device.h"
#include "src/display.h"
#include "src/network.h"
#include "src/pictures.h"
#include "src/race.h"
#include "src/screens.h"
#include "src/settings.h"
#include "src/touch.h"
#include "src/update.h"
#include "src/web.h"

// build.sh sets the version from version.txt.
#ifndef VERSION
#define VERSION "0.0.0"
#endif

#define HOSTNAME "Race-Display"
#define BOOT_BUTTON 0
#define SERIAL_MAX 400
#define FRAME_MS 100
#define LOGO_MS 2000
#define MENU_MS (20 * 1000UL)
#define FORGET_MS (10 * 60 * 1000UL)

static Settings settings;
static Feed feed;
static bool updating;
static bool bluetoothPaused;
static bool menuOpen;
static bool startOpen;
static uint32_t menuAt;
static uint32_t lostAt;
static uint32_t frameAt;

static void restart() {
  delay(200);
  ESP.restart();
}

static void answer(const char *text, bool bluetooth) {
  if (!text[0]) return;
  printf("%s\r\n", text);
  if (bluetooth) bluetoothSend(text);
}

static void answerWifi(bool bluetooth) {
  // The password goes to the paired app only, not into the log.
  String text = "MSG_GET_WIFI:" + settings.ssid + "," + settings.password;
  if (bluetooth) bluetoothSend(text.c_str());
  else printf("MSG_GET_WIFI:%s\r\n", settings.ssid.c_str());
}

static void answerMac(bool bluetooth) {
  uint8_t mac[6];
  esp_read_mac(mac, ESP_MAC_BT);
  char text[32];
  snprintf(text, sizeof text, "MSG_GET_MAC:%02X%02X%02X%02X%02X%02X", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
  answer(text, bluetooth);
}

static void answerConfig(bool bluetooth) {
  char rotation[24];
  snprintf(rotation, sizeof rotation, "MSG_GET_ROTATION:%u", settings.orientation);
  char brightness[28];
  snprintf(brightness, sizeof brightness, "MSG_GET_BRIGHTNESS:%u", settings.brightness);
  char best[20];
  snprintf(best, sizeof best, "MSG_GET_BEST:%u", settings.best);
  char interval[24];
  snprintf(interval, sizeof interval, "MSG_GET_INTERVAL:%u", settings.interval);
  answerWifi(bluetooth);
  answer("MSG_GET_VERSION:" VERSION, bluetooth);
  answer("MSG_GET_PROTOCOL:" PROTOCOL, bluetooth);
  answerMac(bluetooth);
  answer(rotation, bluetooth);
  answer(brightness, bluetooth);
  answer(best, bluetooth);
  answer(interval, bluetooth);
  answer("MSG_GET_CONFIG:OK", bluetooth);
}

static void setWifi(const char *value) {
  const char *comma = strchr(value, ',');
  settings.ssid = comma ? String(value).substring(0, comma - value) : "";
  settings.password = comma ? comma + 1 : "";
  settings.ssid.trim();
  settings.password.trim();
}

static bool setRotation(const char *value) {
  if (value[0] < '0' || value[0] > '3' || value[1]) return false;
  settings.orientation = value[0] - '0';
  displayApply(settings);
  return true;
}

static bool setBrightness(const char *value) {
  int percent = atoi(value);
  if (percent < 10 || percent > 100) return false;
  settings.brightness = percent;
  displayBrightness(settings);
  return true;
}

static bool setBest(const char *value) {
  if ((value[0] != '0' && value[0] != '1') || value[1]) return false;
  settings.best = value[0] == '1';
  return true;
}

static bool setInterval(const char *value) {
  int seconds = atoi(value);
  if (seconds < INTERVAL_MIN || seconds > INTERVAL_MAX) return false;
  settings.interval = seconds;
  return true;
}

static void answerMemory() {
  printf("MSG_MEMORY:free=%u,min=%u,block=%u,stack=%u\r\n", ESP.getFreeHeap(), ESP.getMinFreeHeap(),
         ESP.getMaxAllocHeap(), uxTaskGetStackHighWaterMark(nullptr));
}

static const char *after(const char *line, const char *command) {
  size_t length = strlen(command);
  return strncmp(line, command, length) == 0 ? line + length : nullptr;
}

static void carryOut(char *line, bool bluetooth) {
  if (strncmp(line, "CMD_STATE:", 10) == 0 || strncmp(line, "CMD_COUNTDOWN_SET:", 18) == 0 ||
      strcmp(line, "CMD_CLEAR") == 0) {
    if (demoRun(feed, millis())) {
      demoStop();
      feedReset(feed, millis());
    }
  }
  if (const char *text = feedCommand(feed, line, millis())) return answer(text, bluetooth);
  if (strcmp(line, "CMD_GET_CONFIG") == 0) return answerConfig(bluetooth);
  if (strcmp(line, "CMD_GET_VERSION") == 0) return answer("MSG_GET_VERSION:" VERSION, bluetooth);
  if (strcmp(line, "CMD_GET_MAC") == 0) return answerMac(bluetooth);
  if (strcmp(line, "CMD_GET_WIFI") == 0) return answerWifi(bluetooth);
  if (const char *value = after(line, "CMD_SET_WIFI:")) {
    setWifi(value);
    return answer("MSG_SET_WIFI:OK", bluetooth);
  }
  if (const char *value = after(line, "CMD_SET_ROTATION:")) {
    return answer(setRotation(value) ? "MSG_SET_ROTATION:OK" : "MSG_SET_ROTATION:INVALID", bluetooth);
  }
  if (const char *value = after(line, "CMD_SET_BRIGHTNESS:")) {
    return answer(setBrightness(value) ? "MSG_SET_BRIGHTNESS:OK" : "MSG_SET_BRIGHTNESS:INVALID", bluetooth);
  }
  if (const char *value = after(line, "CMD_SET_BEST:")) {
    return answer(setBest(value) ? "MSG_SET_BEST:OK" : "MSG_SET_BEST:INVALID", bluetooth);
  }
  if (const char *value = after(line, "CMD_SET_INTERVAL:")) {
    return answer(setInterval(value) ? "MSG_SET_INTERVAL:OK" : "MSG_SET_INTERVAL:INVALID", bluetooth);
  }
  if (strcmp(line, "CMD_SAVE_SETTINGS") == 0) {
    settingsSave(settings);
    return answer("MSG_SAVE_SETTINGS:OK", bluetooth);
  }
  if (strcmp(line, "CMD_DEMO") == 0) {
    demoStart(millis());
    return answer("MSG_DEMO:OK", bluetooth);
  }
  if (strcmp(line, "CMD_REBOOT") == 0) {
    answer("MSG_REBOOT:OK", bluetooth);
    restart();
  }
  if (!bluetooth && strcmp(line, "CMD_MEMORY") == 0) return answerMemory();
  printf("unknown command\r\n");
}

static void takeSerial() {
  static char line[SERIAL_MAX];
  static size_t length = 0;
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\r') continue;
    if (c != '\n') {
      if (length < sizeof line) line[length++] = c;
      continue;
    }
    bool whole = length < sizeof line;
    line[whole ? length : 0] = 0;
    length = 0;
    if (line[0] && !networkCommand(line)) carryOut(line, false);
  }
}

static void saveNetwork(const String &ssid, const String &password) {
  settings.ssid = ssid;
  settings.password = password;
  settingsSave(settings);
  restart();
}

static void changeDisplay(const DeviceAction &action) {
  if (action.orientation >= 0) settings.orientation = action.orientation;
  if (action.brightness >= 0) settings.brightness = action.brightness;
  if (action.mirrored >= 0) settings.mirrored = action.mirrored;
  if (action.inverted >= 0) settings.inverted = action.inverted;
  if (action.best >= 0) settings.best = action.best;
  if (action.interval >= 0) settings.interval = action.interval;
  bool otherPanel = action.panel >= 0 && action.panel != (int)settings.panel;
  if (otherPanel) settings.panel = (PanelChoice)action.panel;
  settingsSave(settings);
  if (otherPanel) restart();
  displayApply(settings);
}

static void takeActions() {
  DeviceAction action;
  while (deviceTake(action)) {
    switch (action.kind) {
      case ActionKind::Config:
        if (action.ssid[0] && settings.ssid != action.ssid) settings.password = "";
        if (action.ssid[0]) settings.ssid = action.ssid;
        if (action.password[0]) settings.password = action.password;
        settingsSave(settings);
        restart();
        break;
      case ActionKind::Display:
        changeDisplay(action);
        break;
      case ActionKind::Test:
        demoStart(millis());
        break;
      case ActionKind::Scan:
        deviceScanned(networkScan());
        break;
    }
  }
}

static void nextBrightness() {
  settings.brightness = settings.brightness >= 100 ? 10 : settings.brightness + 10;
  displayBrightness(settings);
}

static void followButton() {
  static bool wasDown = false;
  static uint32_t changedAt = 0;
  bool down = digitalRead(BOOT_BUTTON) == LOW;
  if (down == wasDown || millis() - changedAt < 50) return;
  changedAt = millis();
  wasDown = down;
  if (!down) return;
  nextBrightness();
  settingsSave(settings);
}

static void useMenu(Tile tile) {
  if (tile == Tile::None) return;
  if (tile == Tile::Close) {
    menuOpen = false;
    return;
  }
  if (tile == Tile::Brightness) nextBrightness();
  if (tile == Tile::Best) settings.best = !settings.best;
  if (tile == Tile::Turn) {
    settings.orientation = (settings.orientation + 1) & 3;
    displayApply(settings);
  }
  settingsSave(settings);
}

static void followTouch() {
  if (!displayIdle() || millis() - menuAt > MENU_MS) menuOpen = startOpen = false;
  int x, y;
  if (!touchTapped(settings.orientation, displayWidth(), displayHeight(), x, y)) return;
  menuAt = millis();
  if (menuOpen) return useMenu(menuTile(displayWidth(), displayHeight(), x, y));
  if (displayPicture()) {
    startOpen = true;
  } else if (displayOffers()) {
    updateInstall();
  } else if (displayIdle() && !updateOffer()[0]) {
    menuOpen = true;
    startOpen = false;
  }
}

// The last standings stay when the app is gone for a moment, but not for good.
static void followConnection(bool demo) {
  if (bluetoothConnected() || demo) {
    lostAt = 0;
  } else if (!lostAt) {
    lostAt = millis() | 1;
  } else if (millis() - lostAt > FORGET_MS && (feed.live.phase != Phase::Idle || feed.lights.on)) {
    feedReset(feed, millis());
  }
}

static void followUpdate() {
  updating = updateBusy();
  if (updating) demoStop();
  if (updateNeedsMemory() == bluetoothPaused) return;
  bluetoothPaused = !bluetoothPaused;
  if (bluetoothPaused) {
    bluetoothStop();
    picturesPause(true);
    updateReady();
  } else {
    picturesPause(false);
    bluetoothStart();
  }
}

static void publish() {
  DeviceSnapshot snapshot = {};
  settings.ssid.toCharArray(snapshot.ssid, sizeof snapshot.ssid);
  strlcpy(snapshot.ip, networkIp(), sizeof snapshot.ip);
  strlcpy(snapshot.panel, displayPanel(), sizeof snapshot.panel);
  snapshot.wifi = networkConnected();
  snapshot.setup = networkSetupOpen();
  snapshot.bluetooth = bluetoothConnected();
  snapshot.sdCard = picturesCard();
  snapshot.pictures = picturesCount();
  snapshot.orientation = settings.orientation;
  snapshot.brightness = settings.brightness;
  snapshot.choice = settings.panel;
  snapshot.mirrored = settings.mirrored;
  snapshot.inverted = settings.inverted;
  snapshot.best = settings.best;
  snapshot.interval = settings.interval;
  deviceWrite(snapshot);
}

void setup() {
  Serial.begin(115200);
  pinMode(BOOT_BUTTON, INPUT_PULLUP);
  printf("\r\nrace display %s\r\n", VERSION);
  settingsLoad(settings);
  displayBegin(settings);
  touchBegin();
  feedReset(feed, millis());
  deviceBegin();
  bluetoothStart();
  networkBegin(settings.ssid, settings.password, HOSTNAME, saveNetwork);
  webBegin(VERSION);
  updateBegin(VERSION);
  publish();
}

void loop() {
  char command[COMMAND_MAX + 1];
  takeSerial();
  while (!updating && bluetoothTake(command)) carryOut(command, true);
  takeActions();
  followButton();
  followTouch();
  displayFade();
  bool demo = demoRun(feed, millis());
  followConnection(demo);
  networkLoop(bluetoothConnected());
  updateLoop(feed.live.phase == Phase::Idle && !demo && !bluetoothConnected());
  followUpdate();
  if (millis() > LOGO_MS && millis() - frameAt >= FRAME_MS) {
    frameAt = millis();
    Menu menu = {settings.brightness, settings.best, "Version " VERSION, networkConnected() ? networkIp() : "kein WLAN"};
    displayRender(feed, settings, bluetoothConnected() || demo, updating ? updateProgress() : -1, updateOffer(),
                  updateMissed(), menuOpen ? &menu : nullptr, startOpen);
  }
  publish();
  delay(5);
}
