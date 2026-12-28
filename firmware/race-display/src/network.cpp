#include "network.h"

#include <ArduinoJson.h>
#include <Preferences.h>
#include <WiFi.h>
#include <algorithm>
#include <vector>

#include "esp_mac.h"
#include "esp_random.h"
#include "esp_wifi.h"

#define SETUP_AFTER_MS 30000
#define TRIAL_MS 30000
#define RETRY_MS 15000
#define TRIAL_FAILURES 3

static String ssid;
static String password;
static NetworkSaved saved;
static uint32_t startedAt;
static volatile bool connected;
static volatile bool gotIp;
static volatile uint32_t triedAt;
static char ip[16] = "";
static bool setupOpen;
static bool setupOver;

// A WLAN sent over USB is only kept once it let the display in.
static struct {
  volatile bool running;
  volatile bool joined;
  volatile int failures;
  volatile int reason;
  uint32_t since;
  String ssid;
  String password;
} trial;

static const char *why(int reason) {
  switch (reason) {
    case WIFI_REASON_NO_AP_FOUND:
    case WIFI_REASON_NO_AP_FOUND_W_COMPATIBLE_SECURITY:
    case WIFI_REASON_NO_AP_FOUND_IN_AUTHMODE_THRESHOLD:
    case WIFI_REASON_NO_AP_FOUND_IN_RSSI_THRESHOLD:
      return "network";
    case WIFI_REASON_AUTH_EXPIRE:
    case WIFI_REASON_AUTH_FAIL:
    case WIFI_REASON_MIC_FAILURE:
    case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_HANDSHAKE_TIMEOUT:
      return "password";
    default:
      return "other";
  }
}

static void onEvent(arduino_event_id_t event, arduino_event_info_t info) {
  if (event == ARDUINO_EVENT_WIFI_STA_GOT_IP) {
    IPAddress(info.got_ip.ip_info.ip.addr).toString().toCharArray(ip, sizeof ip);
    connected = true;
    gotIp = true;
    if (trial.running) trial.joined = true;
  } else if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
    connected = false;
    triedAt = millis();
    int reason = info.wifi_sta_disconnected.reason;
    printf("WLAN lost: reason %d rssi %d\r\n", reason, info.wifi_sta_disconnected.rssi);
    // Leaving the old WLAN for the trial is no failure of the new one.
    bool left = reason == WIFI_REASON_AUTH_LEAVE || reason == WIFI_REASON_ASSOC_LEAVE ||
                reason == WIFI_REASON_STA_LEAVING;
    if (trial.running && !left) {
      trial.reason = reason;
      trial.failures = trial.failures + 1;
    }
  }
}

static String setupPassword() {
  Preferences store;
  store.begin("network", false);
  String password = store.getString("setup", "");
  if (password.length() != 8) {
    char digits[9];
    snprintf(digits, sizeof digits, "%08lu", (unsigned long)(esp_random() % 100000000));
    password = digits;
    store.putString("setup", password);
  }
  store.end();
  return password;
}

static void openSetup() {
  setupOpen = true;
  uint8_t mac[6];
  esp_read_mac(mac, ESP_MAC_WIFI_STA);
  char name[24];
  snprintf(name, sizeof name, "Renndisplay-%02X%02X", mac[4], mac[5]);
  String password = setupPassword();
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(name, password.c_str(), 1, 0, 2);
  printf("SETUP: join \"%s\" with password %s, open http://192.168.4.1\r\n", name, password.c_str());
}

static void closeSetup() {
  setupOpen = false;
  WiFi.softAPdisconnect(true);
  // Without a WLAN to join it only takes memory from the pictures.
  WiFi.mode(ssid.isEmpty() ? WIFI_OFF : WIFI_STA);
}

static void tryNetwork(const String &wantedSsid, const String &wantedPassword) {
  if (trial.running || wantedSsid.isEmpty()) return;
  trial.ssid = wantedSsid;
  trial.password = wantedPassword;
  trial.failures = 0;
  trial.reason = 0;
  trial.joined = false;
  trial.since = millis();
  trial.running = true;
  printf("CONFIG: trying\r\n");
  if (WiFi.getMode() == WIFI_OFF) WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  WiFi.begin(trial.ssid.c_str(), trial.password.c_str());
}

static void failTrial() {
  trial.running = false;
  WiFi.disconnect();
  if (!ssid.isEmpty()) WiFi.begin(ssid.c_str(), password.c_str());
  printf("CONFIG: failed %s\r\n", why(trial.reason));
}

// The page that flashed the display sends `CONFIG {"ssid":…,"password":…}` or `SCAN` in one line.
bool networkCommand(const char *line) {
  if (strcmp(line, "SCAN") == 0) {
    String networks = networkScan();
    printf("NETWORKS %s\r\n", networks.isEmpty() ? "[]" : networks.c_str());
    return true;
  }
  if (strncmp(line, "CONFIG ", 7) != 0) return false;
  JsonDocument message;
  if (!deserializeJson(message, line + 7)) tryNetwork(message["ssid"] | "", message["password"] | "");
  return true;
}

void networkBegin(const String &wantedSsid, const String &wantedPassword, const char *hostname, NetworkSaved onSaved) {
  ssid = wantedSsid;
  password = wantedPassword;
  saved = onSaved;
  WiFi.onEvent(onEvent);
  WiFi.persistent(false);
  WiFi.setHostname(hostname);
  WiFi.mode(WIFI_STA);
  esp_wifi_set_country_code("DE", true);
  if (!ssid.isEmpty()) WiFi.begin(ssid.c_str(), password.c_str());
  startedAt = triedAt = millis();
}

void networkLoop(bool racing) {
  if (gotIp) {
    gotIp = false;
    if (!trial.running) printf("ONLINE http://%s\r\n", ip);
    if (setupOpen) closeSetup();
  }
  if (trial.running) {
    if (trial.joined) {
      trial.running = false;
      printf("CONFIG: saved\r\n");
      saved(trial.ssid, trial.password);
    } else if (trial.failures >= TRIAL_FAILURES || millis() - trial.since > TRIAL_MS) {
      failTrial();
    }
  }
  // The core gives up for good after some reasons, 119 for one.
  bool settingUp = setupOpen && WiFi.softAPgetStationNum() > 0;
  if (!connected && !trial.running && !settingUp && !ssid.isEmpty() && millis() - triedAt > RETRY_MS) {
    triedAt = millis();
    WiFi.begin(ssid.c_str(), password.c_str());
  }
  // Bluetooth shares the antenna, so an open setup gives way once the app is there.
  if (racing) {
    setupOver = true;
    if (setupOpen) closeSetup();
  }
  bool waitedLongEnough = ssid.isEmpty() || millis() - startedAt > SETUP_AFTER_MS;
  if (!connected && !setupOpen && !setupOver && !trial.running && waitedLongEnough) openSetup();
}

bool networkConnected() { return connected; }
bool networkSetupOpen() { return setupOpen; }
const char *networkIp() { return connected ? ip : ""; }

String networkScan() {
  if (trial.running) return "";
  if (WiFi.getMode() == WIFI_OFF) WiFi.mode(WIFI_STA);
  // The WLAN refuses to scan while it is still trying to connect.
  bool retrying = !connected && !ssid.isEmpty();
  if (retrying) {
    WiFi.setAutoReconnect(false);
    WiFi.disconnect();
  }
  int16_t count = WIFI_SCAN_FAILED;
  for (int attempt = 0; attempt < 10 && count == WIFI_SCAN_FAILED; attempt++) {
    count = WiFi.scanNetworks();
    if (count == WIFI_SCAN_FAILED) delay(300);
  }

  JsonDocument found;
  JsonArray list = found.to<JsonArray>();
  std::vector<int> order;
  for (int i = 0; i < count; i++) order.push_back(i);
  std::sort(order.begin(), order.end(), [](int a, int b) { return WiFi.RSSI(a) > WiFi.RSSI(b); });
  std::vector<String> seen;
  for (int i : order) {
    String name = WiFi.SSID(i);
    if (name.isEmpty() || std::find(seen.begin(), seen.end(), name) != seen.end()) continue;
    seen.push_back(name);
    JsonObject network = list.add<JsonObject>();
    network["ssid"] = name;
    network["rssi"] = WiFi.RSSI(i);
    network["secure"] = WiFi.encryptionType(i) != WIFI_AUTH_OPEN && WiFi.encryptionType(i) != WIFI_AUTH_OWE;
  }
  WiFi.scanDelete();
  if (retrying) {
    WiFi.setAutoReconnect(true);
    WiFi.begin(ssid.c_str(), password.c_str());
  }
  if (count < 0) return "";
  String text;
  serializeJson(found, text);
  return text;
}
