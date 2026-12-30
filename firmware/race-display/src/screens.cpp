#include "screens.h"

#include <stdio.h>
#include <string.h>

#include "fonts.h"
#include "logo.h"

// VLW holds eight bits per pixel, fonts.h four: the glyphs are unpacked as the font reads them.
struct FontData : lgfx::DataWrapper {
  const uint8_t *bytes = nullptr;
  uint32_t head = 0;
  uint32_t at = 0;

  void set(const uint8_t *from) {
    bytes = from;
    head = 24 + 28 * (from[0] << 24 | from[1] << 16 | from[2] << 8 | from[3]);
  }
  int read(uint8_t *into, uint32_t length) override {
    for (uint32_t i = 0; i < length; i++, at++) {
      if (at < head) {
        into[i] = bytes[at];
      } else {
        uint32_t pixel = at - head;
        uint8_t pair = bytes[head + pixel / 2];
        into[i] = (pixel & 1 ? pair & 15 : pair >> 4) * 17;
      }
    }
    return length;
  }
  void skip(int32_t offset) override { at += offset; }
  bool seek(uint32_t offset) override {
    at = offset;
    return true;
  }
  void close() override {}
  int32_t tell() override { return at; }
};

struct Font {
  FontData data;
  lgfx::VLWfont font;
  void load(const uint8_t *bytes) {
    data.set(bytes);
    font.loadFont(&data);
  }
};

static Font title18, info18, pos20, name20, gap17, label22, label15, time34, time50, time60, time72, time92;
static lgfx::LGFX_Sprite *band;
static int top;
static int width;
static int height;

constexpr uint32_t WHITE = 0xFFFFFF, BLACK = 0, INK = 0x171717, TEXT = 0xE5E5E5, MUTED = 0xA1A1A1, LINE = 0x292929,
                   OWN = 0x404040, PINK = 0xE12AFB, RED = 0xFB2C36, GREEN = 0x00C951, YELLOW = 0xFDC700,
                   BLUE = 0x2B7FFF, OFF = 0x202020, TILE = 0x2C2C2C;

#define TILE_GAP 6
#define MENU_FOOT 24
#define ARROW_GAP 10
#define ARROW_W 54
#define ARROW_H 46
#define UNLINKED_W 28
#define UNLINKED_H 35

#define LOAD(name) name.load(font_##name)

void screensBegin() {
  LOAD(title18);
  LOAD(info18);
  LOAD(pos20);
  LOAD(name20);
  LOAD(gap17);
  LOAD(label22);
  LOAD(label15);
  LOAD(time34);
  LOAD(time50);
  LOAD(time60);
  LOAD(time72);
  LOAD(time92);
}

static bool visible(int y, int h) { return y < top + BAND && y + h > top; }

static void text(Font &font, const char *content, int x, int y, uint32_t color,
                 lgfx::textdatum_t datum = lgfx::middle_left) {
  band->setFont(&font.font);
  band->setTextColor(color);
  band->setTextDatum(datum);
  band->drawString(content, x, y - top);
}

static int widthOf(Font &font, const char *content) {
  band->setFont(&font.font);
  return band->textWidth(content);
}

static void box(int x, int y, int w, int h, uint32_t color) { band->fillRect(x, y - top, w, h, color); }

static void fitted(Font &font, const char *content, int x, int y, int space, uint32_t color,
                   lgfx::textdatum_t datum = lgfx::middle_left, const char *tail = "") {
  char part[72];
  strlcpy(part, content, sizeof part - 3);
  int length = strlen(part);
  while (length > 0 && widthOf(font, part) > space) {
    do length--;
    while (length > 0 && ((part[length] & 0xC0) == 0x80 || (*tail && part[length - 1] == ' ')));
    strcpy(part + length, tail);
  }
  text(font, part, x, y, color, datum);
}

static void spaced(Font &font, const char *content, int y, int spacing, uint32_t color) {
  char glyph[2] = "";
  int total = -spacing;
  for (const char *c = content; *c; c++) {
    glyph[0] = *c;
    total += widthOf(font, glyph) + spacing;
  }
  int x = (width - total) / 2;
  for (const char *c = content; *c; c++) {
    glyph[0] = *c;
    text(font, glyph, x, y, color);
    x += widthOf(font, glyph) + spacing;
  }
}

static void header(const char *title, const char *info) {
  if (!visible(0, 30)) return;
  box(0, 29, width, 1, WHITE);
  text(title18, title, 8, 15, WHITE);
  int space = width - 24 - widthOf(title18, title);
  fitted(info18, info, width - 8, 15, space, WHITE, lgfx::middle_right);
}

// Bluetooth in red, on black in the corner so that it shows on a green screen as well.
static void unlinkedIcon() {
  static const int8_t points[][2] = {{-6, -6}, {6, 6}, {0, 12}, {0, -12}, {6, -6}, {-6, 6}};
  int x = width - UNLINKED_W / 2, y = height - UNLINKED_H / 2 - top;
  band->fillRoundRect(width - UNLINKED_W, height - UNLINKED_H - top, UNLINKED_W * 2, UNLINKED_H * 2, 8, BLACK);
  for (int i = 0; i < 5; i++) {
    const int8_t *a = points[i], *b = points[i + 1];
    band->drawWideLine(x + a[0], y + a[1], x + b[0], y + b[1], 1.5f, RED);
  }
}

static void clockText(char *into, size_t size, int32_t left) {
  int seconds = (left + 999) / 1000;
  if (seconds >= 3600) snprintf(into, size, "%d:%02d:%02d", seconds / 3600, seconds / 60 % 60, seconds % 60);
  else snprintf(into, size, "%d:%02d", seconds / 60, seconds % 60);
}

static void raceInfo(char *into, size_t size, const Race &race, uint32_t now) {
  int32_t left = raceLeft(race, now);
  into[0] = 0;
  if (race.rounds) snprintf(into, size, "%u/%u", race.round, race.rounds);
  else if (left >= 0) clockText(into, size, left);
  else if (race.round) snprintf(into, size, "%u Rd.", race.round);
}

static void lengthInfo(char *into, size_t size, const Race &race) {
  into[0] = 0;
  if (race.rounds) snprintf(into, size, "%u Rd.", race.rounds);
  else if (race.left > 0) snprintf(into, size, "%d min", (int)((race.left + 59999) / 60000));
}

static void drawTable(const Race &race, uint32_t shown, const View &view) {
  bool portrait = height > width, lobby = race.phase == Phase::Lobby;
  int perPage = portrait ? 8 : 6, rest = perPage - 1;
  int pages = race.rowCount <= perPage ? 1 : (race.rowCount - 1 + rest - 1) / rest;
  int page = shown / 5000 % pages;
  char info[40] = "";
  if (race.phase == Phase::Race) raceInfo(info, sizeof info, race, view.now);
  else if (pages > 1) snprintf(info, sizeof info, "%d/%d", page + 1, pages);
  else if (lobby && !portrait) strcpy(info, race.track);
  const char *title = race.phase == Phase::Race    ? "RENNEN"
                      : race.phase == Phase::Ended ? "ERGEBNIS"
                      : portrait                   ? "AUFSTELLUNG"
                                                   : "STARTAUFSTELLUNG";
  header(title, info);
  for (int line = 0; line < perPage; line++) {
    // The leader stays in the first line on every page.
    int i = line == 0 ? 0 : page * rest + line;
    if (i >= race.rowCount) break;
    int y = 30 + line * 35, middle = y + 17;
    if (!visible(y, 35)) continue;
    const Row &row = race.rows[i];
    char position[4];
    snprintf(position, sizeof position, "%d", i + 1);
    if (row.own) box(0, y, width, 34, OWN);
    box(0, y + 34, width, 1, LINE);
    bool first = !lobby && i == 0;
    if (first) box(4, y + 4, 30, 27, WHITE);
    text(pos20, position, 19, middle, first ? INK : WHITE, lgfx::middle_center);
    int right = width - (view.linked || line < rest ? 8 : UNLINKED_W);
    if (!lobby && row.gap[0]) {
      text(gap17, row.gap, right, middle, TEXT, lgfx::middle_right);
      right -= widthOf(gap17, row.gap) + 8;
    }
    fitted(name20, row.name, 42, middle, right - 42, !lobby && row.fastest ? PINK : WHITE);
  }
}

// The first `lit` of the colors, in two rows.
static void lampRows(const uint32_t *colors, int count, int lit) {
  bool portrait = height > width, four = count == 4;
  int r = four ? (portrait ? 24 : 32) : portrait ? 19 : 26;
  int step = 2 * r + (four ? (portrait ? 9 : 12) : portrait ? 7 : 8);
  int left = (width - (count - 1) * step) / 2, y = 30 + (height - 30 - step) / 2;
  for (int row = 0; row < 2; row++, y += step) {
    if (!visible(y - r - 1, 2 * r + 2)) continue;
    for (int i = 0; i < count; i++) band->fillSmoothCircle(left + i * step, y - top, r, i < lit ? colors[i] : OFF);
  }
}

static void lamps(const Race &race, int lit, uint32_t color) {
  uint32_t colors[] = {color, color, color, color, color};
  lampRows(colors, race.lamps == 4 ? 4 : 5, lit);
}

static void drawWait(const Race &race, uint32_t now) {
  int32_t wait = raceWait(race, now);
  if (!wait) return;
  char seconds[8];
  snprintf(seconds, sizeof seconds, "%d", (int)((wait + 999) / 1000));
  text(time92, seconds, width / 2, 30 + (height - 30) / 2, WHITE, lgfx::middle_center);
}

static void drawLights(const Feed &feed, const View &view) {
  static const uint32_t CHOST[] = {RED, RED, YELLOW, GREEN};
  const Race &race = feed.live;
  const Lights &lights = feed.lights;
  char info[16];
  lengthInfo(info, sizeof info, race);
  if (race.falseStart) {
    header("FRÜHSTART", info);
    return lamps(race, 5, RED);
  }
  bool green = lights.on && lights.green && lights.red == 0;
  header(green ? "LOS!" : "START", info);
  if (!lights.on || (!lights.red && !lights.green && !lights.blue)) {
    lamps(race, 0, OFF);
    return drawWait(race, view.now);
  }
  if (race.lamps == 4 && !lights.blue) {
    int red = lights.red > 2 ? 2 : lights.red;
    return lampRows(CHOST, 4, green ? 4 : lights.green ? 3 : red);
  }
  if (green) return lamps(race, 5, GREEN);
  if (lights.blue) return lamps(race, 5, BLUE);
  lamps(race, lights.red, lights.green ? YELLOW : RED);
}

static void drawFlag(const Race &race, const View &view) {
  bool yellow = race.flag == Flag::Yellow;
  header(yellow ? "GELBE FLAGGE" : "ROTE FLAGGE", "");
  bool lit = view.now / 500 % 2 == 0;
  lamps(race, lit ? 5 : 0, yellow ? YELLOW : RED);
}

static void drawTraining(const Race &race, const View &view) {
  bool portrait = height > width, best = race.lapBest && race.lap;
  int middle = height / 2;
  uint32_t ink = best ? INK : TEXT;
  if (best) box(0, 0, width, height, GREEN);
  char label[32] = "Training";
  int32_t left = raceLeft(race, view.now);
  if (race.lap && race.rounds) {
    snprintf(label, sizeof label, "Runde %u/%u", race.lap, race.rounds);
  } else if (race.lap && left >= 0) {
    char clock[12];
    clockText(clock, sizeof clock, left);
    snprintf(label, sizeof label, "Runde %u · %s", race.lap, clock);
  } else if (race.lap) {
    snprintf(label, sizeof label, "Runde %u", race.lap);
  }
  text(label22, label, width / 2, middle - (portrait ? 72 : 82), ink, lgfx::middle_center);
  const char *time = race.lapTime[0] ? race.lapTime : "-,---";
  // Four figures and a colon only fit in the smaller size.
  bool wide = strlen(time) > (portrait ? 5 : 6);
  spaced(portrait ? (wide ? time50 : time72) : (wide ? time72 : time92), time, middle - 6, wide ? -6 : -4, ink);
  text(time34, race.lapNote, width / 2, middle + (portrait ? 62 : 72), ink, lgfx::middle_center);
}

// Four bits per pixel, white on black, straight out of the flash.
static void bitmap(lgfx::LGFX_Sprite &into, int from, const uint8_t *bits, int x, int y, int w, int h) {
  for (int row = 0; row < h; row++) {
    if (y + row < from || y + row >= from + BAND) continue;
    const uint8_t *line = bits + row * ((w + 1) / 2);
    for (int column = 0; column < w; column++) {
      int level = column & 1 ? line[column / 2] & 15 : line[column / 2] >> 4;
      if (level) into.drawPixel(x + column, y + row - from, lgfx::color888(level * 17, level * 17, level * 17));
    }
  }
}

// Not as a font: the library unpacks a whole glyph onto the stack, and one of these digits overflows it.
static void placeDigits(const char *digits, int x, int y) {
  for (const char *c = digits; *c; c++, x += PLACE_W) {
    bitmap(*band, top, digits_place + (*c - '0') * PLACE_W * PLACE_H / 2, x, y - PLACE_H / 2, PLACE_W, PLACE_H);
  }
}

static void drawPlace(const Race &race) {
  int middle = height / 2, center = middle + 14;
  const char *label = race.placeFinal ? "Im Ziel auf Platz" : "Platz";
  text(label22, label, width / 2, middle - 66, TEXT, lgfx::middle_center);
  char number[6];
  snprintf(number, sizeof number, "%u", race.place);
  bool small = strlen(number) > 2;
  int wide = small ? widthOf(time92, number) : strlen(number) * PLACE_W;
  int x = (width - wide - (race.placeTrend ? ARROW_GAP + ARROW_W : 0)) / 2;
  if (small) text(time92, number, x, center, WHITE);
  else placeDigits(number, x, center);
  if (race.placeTrend) {
    int left = x + wide + ARROW_GAP, y = center - top, half = race.placeTrend * ARROW_H / 2;
    band->fillTriangle(left, y + half, left + ARROW_W, y + half, left + ARROW_W / 2, y - half,
                       race.placeTrend > 0 ? GREEN : RED);
  }
}

int captionHeight(const Race &race, const View &view) {
  if (!view.best || !race.best[0]) return 0;
  return view.height > view.width ? 124 : 60;
}

void screensLogo(lgfx::LGFX_Sprite &into, int from, const View &view, int areaTop, int areaHeight) {
  bool portrait = view.height > view.width;
  const uint8_t *bits = portrait ? logo_portrait : logo_landscape;
  int w = portrait ? LOGO_PORTRAIT_W : LOGO_LANDSCAPE_W, h = portrait ? LOGO_PORTRAIT_H : LOGO_LANDSCAPE_H;
  bitmap(into, from, bits, (view.width - w) / 2, areaTop + (areaHeight - h) / 2, w, h);
}

static void trackName(const char *name, int x, int y, int space, lgfx::textdatum_t datum) {
  Font &font = widthOf(name20, name) > space ? label15 : name20;
  fitted(font, name, x, y, space, WHITE, datum, "...");
}

static void drawIdle(const Race &race, const View &view) {
  int space = captionHeight(race, view);
  int captionTop = view.picture ? view.captionTop : height - space;
  if (!view.picture) {
    screensLogo(*band, top, view, 0, height - space);
    if (view.offer && view.offer[0]) {
      char notice[40];
      snprintf(notice, sizeof notice, view.missed ? "Update %s fehlgeschlagen" : "Update %s verfügbar", view.offer);
      int below = (height - space) / 2 + 48;
      text(label15, notice, width / 2, below, YELLOW, lgfx::middle_center);
      const char *hint = view.missed ? "Tippen für neuen Versuch" : "Tippen zum Aktualisieren";
      text(label15, hint, width / 2, below + 20, TEXT, lgfx::middle_center);
    } else if (view.start) {
      text(label15, "Tippen für Einstellungen", width / 2, (height - space) / 2 + 52, TEXT, lgfx::middle_center);
    }
  }
  if (!space || captionTop + space > height) return;
  box(0, captionTop, width, 1, WHITE);
  int middle = captionTop + (height - captionTop) / 2;
  bool named = race.bestTrack[0];
  if (height > width) {
    if (named) trackName(race.bestTrack, width / 2, middle - 44, width - 16, lgfx::middle_center);
    text(label15, "Deine Bestzeit", width / 2, middle - (named ? 21 : 34), MUTED, lgfx::middle_center);
    Font &font = strlen(race.best) > 6 ? time34 : time60;
    text(font, race.best, width / 2, middle + (named ? 24 : 11), WHITE, lgfx::middle_center);
  } else {
    int room = width - 36 - widthOf(time34, race.best);
    if (named) trackName(race.bestTrack, 12, middle - 10, room, lgfx::middle_left);
    text(label15, "Deine Bestzeit", 12, middle + (named ? 13 : 0), MUTED);
    text(time34, race.best, width - 12, middle, WHITE, lgfx::middle_right);
  }
}

static int tileWidth(int all) { return (all - 3 * TILE_GAP) / 2; }
static int tileHeight(int all) { return (all - MENU_FOOT - 3 * TILE_GAP) / 2; }

Tile menuTile(int width, int height, int x, int y) {
  if (y >= height - MENU_FOOT) return Tile::None;
  bool right = x >= width / 2, below = y >= (height - MENU_FOOT) / 2;
  if (below) return right ? Tile::Close : Tile::Best;
  return right ? Tile::Turn : Tile::Brightness;
}

static void turnIcon(int x, int y) {
  y -= top;
  band->fillArc(x, y, 18, 13, -45, 225, WHITE);
  band->fillTriangle(x + 2, y - 19, x + 18, y - 17, x + 12, y - 3, WHITE);
}

static void closeIcon(int x, int y) {
  y -= top;
  band->drawWideLine(x - 11, y - 11, x + 11, y + 11, 2.5f, INK);
  band->drawWideLine(x + 11, y - 11, x - 11, y + 11, 2.5f, INK);
}

static void drawMenu(const Menu &menu) {
  int w = tileWidth(width), h = tileHeight(height);
  char brightness[8];
  snprintf(brightness, sizeof brightness, "%d %%", menu.brightness);
  static const char *const labels[] = {"Helligkeit", "Ausrichtung", "Bestzeit", "Fertig"};
  for (int i = 0; i < 4; i++) {
    int x = TILE_GAP + i % 2 * (w + TILE_GAP), y = TILE_GAP + i / 2 * (h + TILE_GAP);
    if (!visible(y, h)) continue;
    bool close = i == 3;
    int middle = x + w / 2, sign = y + h / 2 - 10;
    band->fillRoundRect(x, y - top, w, h, 6, close ? WHITE : TILE);
    text(label15, labels[i], middle, y + h - 18, close ? INK : MUTED, lgfx::middle_center);
    if (i == 0) text(time34, brightness, middle, sign, WHITE, lgfx::middle_center);
    if (i == 1) turnIcon(middle, sign);
    if (i == 2) text(time34, menu.best ? "An" : "Aus", middle, sign, menu.best ? WHITE : MUTED, lgfx::middle_center);
    if (close) closeIcon(middle, sign);
  }
  int foot = height - MENU_FOOT / 2 - 1;
  text(label15, menu.version, TILE_GAP + 2, foot, MUTED);
  text(label15, menu.address, width - TILE_GAP - 2, foot, MUTED, lgfx::middle_right);
}

static void drawUpdate(const View &view) {
  char progress[8];
  snprintf(progress, sizeof progress, "%d %%", view.update);
  text(label22, "Update", width / 2, height / 2 - 24, TEXT, lgfx::middle_center);
  text(time34, progress, width / 2, height / 2 + 16, WHITE, lgfx::middle_center);
}

void screensDraw(lgfx::LGFX_Sprite &into, int from, const Feed &feed, const View &view) {
  band = &into;
  top = from;
  width = view.width;
  height = view.height;
  into.fillScreen(0);
  if (view.update >= 0) return drawUpdate(view);
  if (view.menu) return drawMenu(*view.menu);
  switch (feedScreen(feed, view.now)) {
    case Screen::Table:
      drawTable(feed.live, view.now - feed.phaseSince, view);
      break;
    case Screen::Lights:
      drawLights(feed, view);
      break;
    case Screen::Flag:
      drawFlag(feed.live, view);
      break;
    case Screen::Training:
      drawTraining(feed.live, view);
      break;
    case Screen::Place:
      drawPlace(feed.live);
      break;
    default:
      return drawIdle(feed.live, view);
  }
  if (!view.linked) unlinkedIcon();
}
