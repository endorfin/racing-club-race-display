#include "demo.h"

#include <stdio.h>
#include <string.h>

static bool running;
static uint32_t startedAt;
static int step;

struct Step {
  uint32_t due;
  const char *state;
  const char *more;
};

static const Step STEPS[] = {
    {0, "CMD_STATE:phase=lobby\trounds=10\trows=6\tbest=8,388\tbestTrack=Nürburgring Süd",
     "CMD_ROWS:1\tMika\tLeader\t\x1e" "2\tJürgen\t+0,842\tf\x1e" "3\tTom\t+1,317\to\x1e" "4\tAyşe\t+2,905\t\x1e" "5\tBjörn\t+4,118\t\x1e" "6\tLea\t+1 Rd.\t"},
    {4000, "CMD_STATE:phase=start\twait=4000", "CMD_COUNTDOWN_SET:0000000"},
    {8000, "", "CMD_COUNTDOWN_SET:1000000"},
    {9000, "", "CMD_COUNTDOWN_SET:1100000"},
    {10000, "", "CMD_COUNTDOWN_SET:1110000"},
    {11000, "", "CMD_COUNTDOWN_SET:1111000"},
    {12000, "", "CMD_COUNTDOWN_SET:1111100"},
    {13000, "CMD_STATE:phase=race\tround=1", "CMD_COUNTDOWN_SET:0000010"},
    {17000, "CMD_STATE:round=2", "CMD_ROWS:1\tJürgen\tLeader\tf\x1e" "2\tMika\t+0,311\t"},
    {20000, "CMD_STATE:phase=ended", "CMD_ROWS:1\tJürgen\t1:26,4\tf"},
    {24000, "CMD_STATE:phase=start\tlamps=4", "CMD_COUNTDOWN_SET:1000000"},
    {25000, "", "CMD_COUNTDOWN_SET:1100000"},
    {26000, "", "CMD_COUNTDOWN_SET:1111110"},
    {27000, "", "CMD_COUNTDOWN_SET:0000010"},
    {29000, "CMD_STATE:phase=training\tlap=8\ttime=8,402\tnote=+0,014\tplace=4", ""},
    {34000, "CMD_STATE:lap=9\ttime=8,388\tnote=Bestzeit\ttop=1\tplace=3\tplaceTrend=up", ""},
    {39000, "CMD_STATE:phase=idle", "CMD_SET_IDLE"},
};
#define END_MS 49000

static void put(Feed &feed, const char *command, uint32_t now) {
  char line[256];
  strncpy(line, command, sizeof line - 1);
  line[sizeof line - 1] = 0;
  if (line[0]) feedCommand(feed, line, now);
}

void demoStart(uint32_t now) {
  running = true;
  startedAt = now;
  step = 0;
}

void demoStop() { running = false; }

bool demoRun(Feed &feed, uint32_t now) {
  if (!running) return false;
  uint32_t passed = now - startedAt;
  if (passed > END_MS) {
    running = false;
    feedReset(feed, now);
    return false;
  }
  if (step == 0) feedReset(feed, now);
  while (step < (int)(sizeof STEPS / sizeof STEPS[0])) {
    if (passed < STEPS[step].due) break;
    put(feed, STEPS[step].state, now);
    put(feed, STEPS[step].more, now);
    char commit[24];
    snprintf(commit, sizeof commit, "CMD_COMMIT:%u", feed.packets);
    put(feed, commit, now);
    step++;
  }
  return true;
}
