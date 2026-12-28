#pragma once
#include <Arduino.h>

typedef void (*NetworkSaved)(const String &ssid, const String &password);

void networkBegin(const String &ssid, const String &password, const char *hostname, NetworkSaved onSaved);
void networkLoop(bool racing);
bool networkCommand(const char *line);
bool networkConnected();
bool networkSetupOpen();
const char *networkIp();
String networkScan();
