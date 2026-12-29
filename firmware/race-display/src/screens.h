#pragma once
#include <LovyanGFX.hpp>

#include "race.h"

#define BAND 20

struct Menu {
  int brightness;
  bool best;
  const char *version;
  const char *address;
};

enum class Tile { None, Brightness, Turn, Best, Close };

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
  const Menu *menu;
  // The logo was called up from the pictures by a tap.
  bool start;
};

void screensBegin();
// The best time below the picture, 0 without one.
int captionHeight(const Race &race, const View &view);
// Draws the part of the screen that starts at `top` into the band.
void screensDraw(lgfx::LGFX_Sprite &band, int top, const Feed &feed, const View &view);
// The tile of the menu at this place.
Tile menuTile(int width, int height, int x, int y);
void screensLogo(lgfx::LGFX_Sprite &band, int top, const View &view, int from, int height);
