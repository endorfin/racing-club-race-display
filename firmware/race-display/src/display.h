#pragma once
#include "race.h"
#include "settings.h"

struct Menu;

void displayBegin(const Settings &settings);
void displayApply(const Settings &settings);
void displayBrightness(const Settings &settings);
const char *displayPanel();
// `update` is the progress of a running update, or -1.
void displayRender(const Feed &feed, const Settings &settings, bool linked, int update, const char *offer, bool missed,
                   const Menu *menu, bool start);
// Dims the light between two pictures; belongs into every turn of the loop.
void displayFade();
// Whether the screen shows that an update can be installed.
bool displayOffers();
bool displayIdle();
bool displayPicture();
int displayWidth();
int displayHeight();
