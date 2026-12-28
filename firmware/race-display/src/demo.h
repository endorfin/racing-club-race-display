#pragma once
#include "race.h"

void demoStart(uint32_t now);
void demoStop();
// Fills the feed while the demo runs and returns whether it does.
bool demoRun(Feed &feed, uint32_t now);
