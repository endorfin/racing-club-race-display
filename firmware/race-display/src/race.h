#pragma once
#include <stdint.h>

#define PROTOCOL "1"
#define ROWS_MAX 24
#define ROW_SEPARATOR '\x1e'

enum class Phase : uint8_t { Idle, Lobby, Start, Race, Ended, Training };
enum class Flag : uint8_t { None, Yellow, Red };
enum class Screen : uint8_t { Idle, Table, Lights, Flag, Training, Place };

struct Row {
  char name[33];
  char gap[13];
  bool own;
  bool fastest;
};

struct Race {
  Phase phase;
  Flag flag;
  uint16_t round;
  uint16_t rounds;
  int32_t left;
  uint32_t leftAt;
  bool counting;
  int32_t wait;
  uint32_t waitAt;
  bool falseStart;
  // 4 for the lights of a CHOST (red, red, yellow, green), otherwise five.
  uint8_t lamps;
  char track[33];
  char best[13];
  char bestTrack[65];
  uint16_t lap;
  char lapTime[13];
  char lapNote[17];
  bool lapBest;
  uint16_t place;
  // 1 after a place gained with this lap, -1 after one lost.
  int8_t placeTrend;
  bool placeFinal;
  uint8_t rowCount;
  Row rows[ROWS_MAX];
};

struct Lights {
  bool on;
  uint8_t red;
  bool green;
  bool blue;
  uint32_t since;
};

struct Feed {
  Race live;
  Race staged;
  Lights lights;
  uint16_t packets;
  uint32_t phaseSince;
  uint32_t lapSince;
};

void feedReset(Feed &feed, uint32_t now);
// Changes `line`. Returns the answer, or nullptr for a command that is none of the race's.
const char *feedCommand(Feed &feed, char *line, uint32_t now);
Screen feedScreen(const Feed &feed, uint32_t now);
int32_t raceLeft(const Race &race, uint32_t now);
int32_t raceWait(const Race &race, uint32_t now);
void copyText(char *into, int size, const char *from);
