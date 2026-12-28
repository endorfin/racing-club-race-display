#pragma once
#include <ArduinoJson.h>

void updateBegin(const char *version);
void updateLoop(bool idle);
bool updateInstall();
bool updateBusy();
bool updateNeedsMemory();
void updateReady();
int updateProgress();
void updateDescribe(JsonObject status);
