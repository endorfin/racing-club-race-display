#pragma once
#include <LovyanGFX.hpp>

#include "race.h"

#define BAND 20

struct View {
  int width;
  int height;
  uint32_t now;
  bool linked;
  bool picture;
  int captionTop;
  int update;
  bool best;
  const char *offer;
  bool missed;
};

void screensBegin();
// The best time below the picture, 0 without one.
int captionHeight(const Race &race, const View &view);
// Draws the part of the screen that starts at `top` into the band.
void screensDraw(lgfx::LGFX_Sprite &band, int top, const Feed &feed, const View &view);
void screensLogo(lgfx::LGFX_Sprite &band, int top, const View &view, int from, int height);
