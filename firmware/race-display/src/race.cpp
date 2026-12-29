#include "race.h"

#include <stdlib.h>
#include <string.h>

#define GREEN_MS 2000
#define LAP_MS 2000

static uint32_t decode(const char *&c) {
  uint8_t first = *c++;
  int more = first >= 0xF0 ? 3 : first >= 0xE0 ? 2 : first >= 0xC0 ? 1 : 0;
  uint32_t code = more == 3 ? first & 0x07 : more == 2 ? first & 0x0F : more == 1 ? first & 0x1F : first;
  if (first >= 0x80 && first < 0xC0) return 0xFFFD;
  while (more--) {
    if ((*c & 0xC0) != 0x80) return 0xFFFD;
    code = code << 6 | (*c++ & 0x3F);
  }
  return code;
}

// Returns what the fonts can draw instead, 0 for nothing at all.
static uint32_t drawable(uint32_t code) {
  if (code == 0x200D || (code >= 0xFE00 && code <= 0xFE0F) || (code >= 0x0300 && code <= 0x036F)) return 0;
  if (code >= 0x1F3FB && code <= 0x1F3FF) return 0;
  if (code == 0xA0) return ' ';
  if (code == 0xAD || code < 0x20 || (code >= 0x7F && code < 0xA0)) return 0;
  if (code < 0x180) return code;
  switch (code) {
    case 0x0218: return 'S';
    case 0x0219: return 's';
    case 0x021A: return 'T';
    case 0x021B: return 't';
    case 0x2018: case 0x2019: case 0x201A: return '\'';
    case 0x201C: case 0x201D: case 0x201E: return '"';
    case 0x2010: case 0x2011: case 0x2013: case 0x2014: case 0x2212: return '-';
  }
  return '?';
}

void copyText(char *into, int size, const char *from) {
  int length = 0;
  while (*from) {
    uint32_t code = drawable(decode(from));
    if (!code) continue;
    if (length + (code < 0x80 ? 1 : 2) >= size) break;
    if (code < 0x80) {
      into[length++] = code;
    } else {
      into[length++] = 0xC0 | code >> 6;
      into[length++] = 0x80 | (code & 0x3F);
    }
  }
  into[length] = 0;
}

static char *cut(char *&rest, char separator) {
  char *part = rest;
  if (!part) return nullptr;
  char *end = strchr(part, separator);
  if (end) *end++ = 0;
  rest = end;
  return part;
}

static bool is(const char *a, const char *b) { return strcmp(a, b) == 0; }

static int number(const char *text, int most) {
  long value = strtol(text, nullptr, 10);
  return value < 0 ? 0 : value > most ? most : value;
}

static void setPhase(Race &race, const char *value) {
  static const char *const names[] = {"idle", "lobby", "start", "race", "ended", "training"};
  for (int i = 0; i < 6; i++) {
    if (is(value, names[i])) race.phase = (Phase)i;
  }
}

static void setField(Race &race, const char *key, const char *value, uint32_t now) {
  if (is(key, "phase")) setPhase(race, value);
  else if (is(key, "flag")) race.flag = is(value, "yellow") ? Flag::Yellow : is(value, "red") ? Flag::Red : Flag::None;
  else if (is(key, "false")) race.falseStart = is(value, "1");
  else if (is(key, "round")) race.round = number(value, 9999);
  else if (is(key, "rounds")) race.rounds = number(value, 9999);
  else if (is(key, "left")) {
    race.left = number(value, 24 * 3600 * 1000);
    race.leftAt = now;
  } else if (is(key, "clock")) {
    race.left = raceLeft(race, now);
    race.leftAt = now;
    race.counting = is(value, "run");
  } else if (is(key, "wait")) {
    race.wait = number(value, 3600 * 1000);
    race.waitAt = now;
  } else if (is(key, "track")) copyText(race.track, sizeof race.track, value);
  else if (is(key, "best")) copyText(race.best, sizeof race.best, value);
  else if (is(key, "bestTrack")) copyText(race.bestTrack, sizeof race.bestTrack, value);
  else if (is(key, "lap")) race.lap = number(value, 9999);
  else if (is(key, "time")) copyText(race.lapTime, sizeof race.lapTime, value);
  else if (is(key, "note")) copyText(race.lapNote, sizeof race.lapNote, value);
  else if (is(key, "top")) race.lapBest = is(value, "1");
  else if (is(key, "place")) race.place = number(value, 9999);
  else if (is(key, "placeTime")) copyText(race.placeTime, sizeof race.placeTime, value);
  else if (is(key, "placeNote")) copyText(race.placeNote, sizeof race.placeNote, value);
  else if (is(key, "placeFinal")) race.placeFinal = is(value, "1");
  else if (is(key, "rows")) race.rowCount = number(value, ROWS_MAX);
}

static void setRow(Race &race, char *text) {
  char *position = cut(text, '\t'), *name = cut(text, '\t'), *gap = cut(text, '\t'), *flags = cut(text, '\t');
  int index = position ? atoi(position) : 0;
  if (!name || index < 1 || index > ROWS_MAX) return;
  Row &row = race.rows[index - 1];
  copyText(row.name, sizeof row.name, name);
  copyText(row.gap, sizeof row.gap, gap ? gap : "");
  row.own = flags && strchr(flags, 'o');
  row.fastest = flags && strchr(flags, 'f');
}

static void clear(Race &race) {
  memset(&race, 0, sizeof race);
  race.left = -1;
}

void feedReset(Feed &feed, uint32_t now) {
  memset(&feed, 0, sizeof feed);
  clear(feed.live);
  clear(feed.staged);
  feed.phaseSince = now;
}

static const char *commit(Feed &feed, const char *packets, uint32_t now) {
  bool whole = atoi(packets) == feed.packets;
  feed.packets = 0;
  if (!whole) return "MSG_COMMIT:RESEND";
  if (feed.live.phase != feed.staged.phase) feed.phaseSince = now;
  if (feed.live.lap != feed.staged.lap) feed.lapSince = now;
  feed.live = feed.staged;
  return "MSG_COMMIT:OK";
}

static const char *setLights(Feed &feed, const char *pattern, uint32_t now) {
  if (strlen(pattern) != 7 || strspn(pattern, "01") != 7) return "MSG_COUNTDOWN_SET:INVALID";
  Lights &lights = feed.lights;
  lights.red = 0;
  for (int i = 0; i < 5; i++) lights.red += pattern[i] == '1';
  lights.green = pattern[5] == '1';
  lights.blue = pattern[6] == '1';
  lights.on = true;
  lights.since = now;
  return "MSG_COUNTDOWN_SET:OK";
}

const char *feedCommand(Feed &feed, char *line, uint32_t now) {
  char *value = strchr(line, ':');
  if (value) *value++ = 0;
  char none[1] = "";
  if (!value) value = none;

  if (is(line, "CMD_STATE")) {
    feed.packets++;
    while (char *field = cut(value, '\t')) {
      char *content = strchr(field, '=');
      if (!content) continue;
      *content++ = 0;
      setField(feed.staged, field, content, now);
    }
    return "";
  }
  if (is(line, "CMD_ROWS")) {
    feed.packets++;
    while (char *row = cut(value, ROW_SEPARATOR)) setRow(feed.staged, row);
    return "";
  }
  if (is(line, "CMD_COMMIT")) return commit(feed, value, now);
  if (is(line, "CMD_CLEAR")) {
    clear(feed.staged);
    feed.packets = 0;
    return "";
  }
  if (is(line, "CMD_COUNTDOWN_SET")) return setLights(feed, value, now);
  // What the starting light knows; the display takes its phase from the race instead.
  if (is(line, "CMD_STATUS_SET")) {
    if (is(value, "idle") || is(value, "ended")) feed.lights.on = false;
    return "MSG_STATUS_SET:OK";
  }
  if (is(line, "CMD_SET_IDLE") || is(line, "CMD_FINISH_RACE")) {
    feed.lights.on = false;
    return "MSG_STATUS_SET:OK";
  }
  if (value != none) value[-1] = ':';
  return nullptr;
}

static int32_t remaining(int32_t from, uint32_t since, uint32_t now) {
  uint32_t passed = now - since;
  return passed >= (uint32_t)from ? 0 : from - (int32_t)passed;
}

int32_t raceLeft(const Race &race, uint32_t now) {
  if (race.left < 0 || !race.counting) return race.left;
  return remaining(race.left, race.leftAt, now);
}

int32_t raceWait(const Race &race, uint32_t now) { return remaining(race.wait, race.waitAt, now); }

Screen feedScreen(const Feed &feed, uint32_t now) {
  const Race &race = feed.live;
  const Lights &lights = feed.lights;
  if (race.falseStart) return Screen::Lights;
  if (race.flag != Flag::None) return Screen::Flag;
  bool green = lights.on && lights.green && lights.red == 0;
  if (green && now - lights.since < GREEN_MS) return Screen::Lights;
  switch (race.phase) {
    case Phase::Race:
    case Phase::Ended:
      return Screen::Table;
    case Phase::Training:
      return race.place && now - feed.lapSince >= LAP_MS ? Screen::Place : Screen::Training;
    case Phase::Start:
      return Screen::Lights;
    case Phase::Lobby:
      return lights.on && !green ? Screen::Lights : Screen::Table;
    default:
      return lights.on ? Screen::Lights : Screen::Idle;
  }
}
