#pragma once
#include "race.h"
#include "settings.h"

void displayBegin(const Settings &settings);
void displayApply(const Settings &settings);
void displayBrightness(const Settings &settings);
const char *displayPanel();
// `update` is the progress of a running update, or -1.
void displayRender(const Feed &feed, const Settings &settings, bool linked, int update, const char *offer, bool missed);
// Whether the screen shows that an update can be installed.
bool displayOffers();
