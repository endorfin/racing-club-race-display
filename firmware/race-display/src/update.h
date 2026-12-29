#pragma once
#include <ArduinoJson.h>

void updateBegin(const char *version);
void updateLoop(bool idle);
bool updateInstall();
bool updateBusy();
bool updateNeedsMemory();
void updateReady();
// The newer version that can be installed, empty without one.
const char *updateOffer();
// The last attempt to install it since the start did not work.
bool updateMissed();
int updateProgress();
void updateDescribe(JsonObject status);
