#include <LovyanGFX.hpp>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

#include "../firmware/race-display/src/demo.h"
#include "../firmware/race-display/src/image.h"
#include "../firmware/race-display/src/race.h"
#include "../firmware/race-display/src/screens.h"

static int failures = 0;
#define CHECK(what)                                     \
  if (!(what)) {                                        \
    printf("FAILED line %d: %s\n", __LINE__, #what);    \
    failures++;                                         \
  }

// The main loop of the board has 8 KB of stack, and drawing a screen starts 1 KB down.
#define STACK_MAX 6000

static std::string send(Feed &feed, std::string line, uint32_t now = 0) {
  std::vector<char> buffer(line.begin(), line.end());
  buffer.push_back(0);
  const char *answer = feedCommand(feed, buffer.data(), now);
  return answer ? answer : std::string("other:") + buffer.data();
}

static const char *NAMES[] = {"Mika", "Jürgen", "Tom", "Bahnmeister77", "Ayşe", "Slotti",
                              "Kurvenkönig mit langem Namen", "Lea", "Björn", "Racer_X", "Nils", "Opa Heinz"};
static const char *GAPS[] = {"Leader", "+0,842", "+1,317", "+2,905", "+4,118", "+6,730",
                             "+9,204", "+1 Rd.", "+1 Rd.", "+2 Rd.", "+3 Rd.", "DNF"};

static void sendRows(Feed &feed, int count) {
  std::string line = "CMD_ROWS:";
  for (int i = 0; i < count; i++) {
    if (i) line += ROW_SEPARATOR;
    line += std::to_string(i + 1) + "\t" + NAMES[i] + "\t" + GAPS[i] + "\t" + (i == 2 ? "o" : i == 1 ? "f" : "");
  }
  send(feed, line);
}

static void protocol() {
  static Feed feed;
  feedReset(feed, 0);
  CHECK(feedScreen(feed, 0) == Screen::Idle);

  send(feed, "CMD_CLEAR");
  send(feed, "CMD_STATE:phase=race\tround=3\trounds=10\trows=12\tnovelty=7\tbroken");
  sendRows(feed, 12);
  CHECK(feedScreen(feed, 0) == Screen::Idle);
  CHECK(send(feed, "CMD_COMMIT:2") == "MSG_COMMIT:OK");
  CHECK(feedScreen(feed, 0) == Screen::Table);
  CHECK(feed.live.rowCount == 12 && feed.live.round == 3 && feed.live.rows[2].own && feed.live.rows[1].fastest);
  CHECK(std::string(feed.live.rows[1].name) == "Jürgen");

  send(feed, "CMD_ROWS:1\tLea\tLeader\t");
  CHECK(send(feed, "CMD_COMMIT:2") == "MSG_COMMIT:RESEND");
  CHECK(std::string(feed.live.rows[0].name) == "Mika");
  CHECK(send(feed, "CMD_COMMIT:0") == "MSG_COMMIT:OK");

  send(feed, "CMD_ROWS:0\tx\ty\t\x1e" "25\tx\ty\t\x1e\x1e" "4\x1e" "1\tEmoji 🏎️ Ștefan’s\t+1\t");
  CHECK(send(feed, "CMD_COMMIT:1") == "MSG_COMMIT:OK");
  CHECK(std::string(feed.live.rows[0].name) == "Emoji ? Stefan's");
  CHECK(std::string(feed.live.rows[3].name) == "Bahnmeister77");

  char text[6];
  copyText(text, sizeof text, "abcdüü");
  CHECK(std::string(text) == "abcd");
  copyText(text, sizeof text, "\xC3");
  CHECK(std::string(text) == "?");
  copyText(text, sizeof text, "\xF0\x9F");
  CHECK(std::string(text) == "?");

  send(feed, "CMD_STATE:left=60000\tclock=run", 1000);
  CHECK(send(feed, "CMD_COMMIT:1", 1500) == "MSG_COMMIT:OK");
  CHECK(raceLeft(feed.live, 11000) == 50000);
  CHECK(raceLeft(feed.live, 90000) == 0);
  send(feed, "CMD_STATE:clock=hold", 21000);
  send(feed, "CMD_COMMIT:1", 21000);
  CHECK(raceLeft(feed.live, 99000) == 40000);
  send(feed, "CMD_STATE:left=5000\tclock=run", 0xFFFFFF00u);
  send(feed, "CMD_COMMIT:1", 0xFFFFFF00u);
  CHECK(raceLeft(feed.live, 744) == 4000);

  send(feed, "CMD_STATE:wait=15000", 1000);
  send(feed, "CMD_COMMIT:1", 1000);
  CHECK(raceWait(feed.live, 1000) == 15000);
  CHECK(raceWait(feed.live, 11500) == 4500);
  CHECK(raceWait(feed.live, 16000) == 0 && raceWait(feed.live, 90000) == 0);
  send(feed, "CMD_STATE:wait=0", 2000);
  send(feed, "CMD_COMMIT:1", 2000);
  CHECK(raceWait(feed.live, 2000) == 0);

  send(feed, "CMD_STATE:best=8,388\tbestTrack=Große Acht mit Schikane und Überfahrt 2027");
  send(feed, "CMD_COMMIT:1");
  CHECK(std::string(feed.live.bestTrack) == "Große Acht mit Schikane und Überfahrt 2027");
  View wide = {320, 240, 0, true, false, 0, -1, true}, tall = {240, 320, 0, true, false, 0, -1, true};
  CHECK(captionHeight(feed.live, wide) == 60 && captionHeight(feed.live, tall) == 124);
  wide.best = false;
  CHECK(captionHeight(feed.live, wide) == 0);
  send(feed, "CMD_STATE:best=");
  send(feed, "CMD_COMMIT:1");
  CHECK(captionHeight(feed.live, tall) == 0);

  send(feed, "CMD_STATE:flag=yellow");
  send(feed, "CMD_COMMIT:1");
  CHECK(feedScreen(feed, 0) == Screen::Flag);
  send(feed, "CMD_STATE:flag=none\tphase=lobby");
  send(feed, "CMD_COMMIT:1");
  CHECK(feedScreen(feed, 0) == Screen::Table);

  CHECK(send(feed, "CMD_COUNTDOWN_SET:1110000", 100) == "MSG_COUNTDOWN_SET:OK");
  CHECK(feedScreen(feed, 100) == Screen::Lights && feed.lights.red == 3);
  CHECK(send(feed, "CMD_COUNTDOWN_SET:11100", 100) == "MSG_COUNTDOWN_SET:INVALID");
  send(feed, "CMD_COUNTDOWN_SET:0000010", 5000);
  send(feed, "CMD_STATE:phase=race");
  send(feed, "CMD_COMMIT:1", 5000);
  CHECK(feedScreen(feed, 6000) == Screen::Lights);
  CHECK(feedScreen(feed, 7100) == Screen::Table);
  CHECK(send(feed, "CMD_SET_IDLE") == "MSG_STATUS_SET:OK");
  CHECK(feedScreen(feed, 7100) == Screen::Table);
  CHECK(send(feed, "CMD_SET_WIFI:my:net,pw") == "other:CMD_SET_WIFI:my:net,pw");

  // An older web app only knows the lights.
  feedReset(feed, 0);
  send(feed, "CMD_COUNTDOWN_SET:1000000", 0);
  CHECK(feedScreen(feed, 0) == Screen::Lights);
  send(feed, "CMD_SET_IDLE");
  CHECK(feedScreen(feed, 0) == Screen::Idle);
}

static void place() {
  static Feed feed;
  feedReset(feed, 0);
  auto commit = [&](const char *state, uint32_t now) {
    send(feed, std::string("CMD_STATE:") + state, now);
    CHECK(send(feed, "CMD_COMMIT:1", now) == "MSG_COMMIT:OK");
  };
  commit("phase=training\tlap=5\ttime=8,402\tplace=4", 10000);
  CHECK(feedScreen(feed, 10000) == Screen::Training && feedScreen(feed, 11999) == Screen::Training);
  CHECK(feedScreen(feed, 12000) == Screen::Place && feedScreen(feed, 90000) == Screen::Place);
  CHECK(feed.live.place == 4 && !feed.live.placeFinal && feed.live.placeTrend == 0);

  commit("best=8,388", 20000);
  CHECK(feedScreen(feed, 20000) == Screen::Place);
  commit("flag=yellow", 20500);
  CHECK(feedScreen(feed, 20500) == Screen::Flag);
  commit("flag=none", 21000);
  CHECK(feedScreen(feed, 21000) == Screen::Place);

  commit("lap=6\ttime=1:25,0\tplace=3\tplaceTrend=up\tplaceFinal=1", 22000);
  CHECK(feed.live.placeTrend == 1);
  CHECK(feedScreen(feed, 22000) == Screen::Training && feedScreen(feed, 24000) == Screen::Place && feed.live.placeFinal);
  commit("time=1:30,0\tplace=5\tplaceTrend=down", 30000);
  CHECK(feedScreen(feed, 30000) == Screen::Place && feed.live.place == 5 && feed.live.placeTrend == -1);
  commit("time=1:28,0\tplace=4\tplaceTrend=", 31000);
  CHECK(feedScreen(feed, 31000) == Screen::Place && feed.live.placeTrend == 0);

  // The whole state once more, as after a lost packet, is no new lap.
  send(feed, "CMD_CLEAR", 40000);
  commit("phase=training\tlap=6\ttime=1:30,0\tplace=4\tplaceFinal=1", 40000);
  CHECK(feedScreen(feed, 40000) == Screen::Place);

  commit("lap=7\tplace=0", 50000);
  CHECK(feedScreen(feed, 90000) == Screen::Training);
  commit("lap=8\tplace=2", 0xFFFFFF00u);
  CHECK(feedScreen(feed, 0xFFFFFFFFu) == Screen::Training && feedScreen(feed, 1744) == Screen::Place);
  commit("phase=idle", 60000);
  CHECK(feedScreen(feed, 90000) == Screen::Idle);
}

struct Part {
  lgfx::LGFX_Sprite &band;
  int top;
  const Feed &feed;
  const View &view;
};

// Draws on a stack of its own and returns how much of it that took.
static size_t stackOf(Part part) {
  const size_t size = 1 << 18;
  uint8_t *stack = (uint8_t *)aligned_alloc(1 << 14, size);
  memset(stack, 0xA5, size);
  pthread_attr_t attributes;
  pthread_attr_init(&attributes);
  pthread_attr_setstack(&attributes, stack, size);
  auto draw = [](void *from) -> void * {
    Part &part = *(Part *)from;
    screensDraw(part.band, part.top, part.feed, part.view);
    return nullptr;
  };
  pthread_t thread;
  pthread_create(&thread, &attributes, draw, &part);
  pthread_join(thread, nullptr);
  size_t untouched = 0;
  while (stack[untouched] == 0xA5) untouched++;
  free(stack);
  return size - untouched;
}

static void shoot(const char *out, const char *name, const Feed &feed, uint32_t now, bool linked = true, int update = -1,
                  bool best = true, bool picture = false,
                  const char *offer = "", bool missed = false, const Menu *menu = nullptr, bool start = false) {
  for (int portrait = 0; portrait < 2; portrait++) {
    View view = {portrait ? 240 : 320, portrait ? 320 : 240, now, linked, picture, portrait ? 129 : 172, update, best, offer, missed, menu, start};
    lgfx::LGFX_Sprite band;
    band.setColorDepth(16);
    band.createSprite(view.width, BAND);
    char path[300];
    snprintf(path, sizeof path, "%s/%s-%s.ppm", out, portrait ? "p" : "l", name);
    FILE *file = fopen(path, "wb");
    fprintf(file, "P6 %d %d 255\n", view.width, view.height);
    size_t deepest = 0;
    for (int top = 0; top < view.height; top += BAND) {
      deepest = std::max(deepest, stackOf({band, top, feed, view}));
      for (int y = 0; y < BAND; y++) {
        for (int x = 0; x < view.width; x++) {
          lgfx::rgb565_t pixel(band.readPixel(x, y));
          uint8_t rgb[] = {pixel.R8(), pixel.G8(), pixel.B8()};
          fwrite(rgb, 1, 3, file);
        }
      }
    }
    fclose(file);
    if (deepest > STACK_MAX) printf("%s takes %zu bytes of the stack\n", name, deepest);
    CHECK(deepest <= STACK_MAX);
  }
}

// The lamps of both rows from the left, a dot for one that is off.
static std::string lampsOf(const Feed &feed, uint32_t now = 0) {
  static const struct { char letter; uint8_t r, g, b; } KNOWN[] = {
      {'R', 0xFB, 0x2C, 0x36}, {'Y', 0xFD, 0xC7, 0}, {'G', 0, 0xC9, 0x51}, {'B', 0x2B, 0x7F, 0xFF}, {'.', 0x20, 0x20, 0x20}};
  std::string found;
  View view = {320, 240, now, true, false, 172, -1, true, "", false, nullptr, false};
  lgfx::LGFX_Sprite band;
  band.setColorDepth(16);
  band.createSprite(view.width, BAND);
  for (int y : {100, 170}) {
    screensDraw(band, y / BAND * BAND, feed, view);
    if (y > 100) found += ' ';
    bool inside = false;
    for (int x = 0; x < view.width; x++) {
      uint16_t pixel = band.readPixel(x, y % BAND);
      if (!pixel) inside = false;
      for (auto &color : KNOWN) {
        if (inside || pixel != lgfx::color565(color.r, color.g, color.b)) continue;
        found += color.letter;
        inside = true;
      }
    }
  }
  return found;
}

static void lights() {
  static Feed feed;
  feedReset(feed, 0);
  auto show = [&](const char *state, const char *pattern) {
    send(feed, std::string("CMD_STATE:") + state);
    CHECK(send(feed, "CMD_COMMIT:1") == "MSG_COMMIT:OK");
    if (*pattern) CHECK(send(feed, std::string("CMD_COUNTDOWN_SET:") + pattern) == "MSG_COUNTDOWN_SET:OK");
    return lampsOf(feed);
  };
  CHECK(show("phase=start", "") == "..... .....");
  CHECK(show("phase=start", "1110000") == "RRR.. RRR..");
  CHECK(show("phase=start", "1111110") == "YYYYY YYYYY");
  CHECK(show("phase=start", "0000001") == "BBBBB BBBBB");
  CHECK(show("phase=start", "0000010") == "GGGGG GGGGG");
  CHECK(show("false=1", "") == "RRRRR RRRRR");
  CHECK(show("false=0\tflag=yellow", "") == "YYYYY YYYYY");

  // The CHOST has two red lamps, a yellow and a green one, and each stays lit.
  send(feed, "CMD_SET_IDLE");
  CHECK(show("flag=none\tlamps=4", "") == ".... ....");
  CHECK(show("phase=start", "0000000") == ".... ....");
  CHECK(show("phase=start", "1000000") == "R... R...");
  CHECK(show("phase=start", "1100000") == "RR.. RR..");
  CHECK(show("phase=start", "1111100") == "RR.. RR..");
  CHECK(show("phase=start", "1111110") == "RRY. RRY.");
  CHECK(show("phase=start", "0000010") == "RRYG RRYG");
  CHECK(show("false=1", "") == "RRRR RRRR");
  CHECK(show("false=0\tflag=red", "") == "RRRR RRRR");
  CHECK(show("flag=none\tlamps=5", "1000000") == "R.... R....");
}

static void demo() {
  static Feed feed;
  feedReset(feed, 0);
  demoStart(0);
  bool seen[6] = {};
  Screen last = Screen::Flag;
  for (uint32_t now = 0; demoRun(feed, now); now += 100) seen[(int)(last = feedScreen(feed, now))] = true;
  for (Screen screen : {Screen::Table, Screen::Lights, Screen::Training, Screen::Place}) CHECK(seen[(int)screen]);
  CHECK(last == Screen::Idle);
}

static void screens(const char *out) {
  static Feed feed;
  auto start = [&](std::string state, int rows) {
    feedReset(feed, 0);
    send(feed, "CMD_STATE:" + state + "\trows=" + std::to_string(rows));
    if (rows) sendRows(feed, rows);
    send(feed, std::string("CMD_COMMIT:") + (rows ? "2" : "1"));
  };
  start("phase=lobby\ttrack=Nürburgring Süd\trounds=10", 5);
  shoot(out, "01-lobby", feed, 0);
  start("phase=lobby\ttrack=Nordkurve", 12);
  shoot(out, "02-lobby-page2", feed, 5500);
  start("phase=start\trounds=10\twait=15000", 0);
  send(feed, "CMD_SET_IDLE");
  shoot(out, "02b-wait", feed, 0);
  shoot(out, "02c-wait-end", feed, 14500);
  shoot(out, "02d-wait-over", feed, 15000);
  start("phase=start\trounds=10", 0);
  send(feed, "CMD_COUNTDOWN_SET:1110000");
  shoot(out, "03-start", feed, 0);
  send(feed, "CMD_COUNTDOWN_SET:0000010");
  shoot(out, "04-go", feed, 0);
  start("phase=start\trounds=5\tlamps=4", 0);
  send(feed, "CMD_COUNTDOWN_SET:1100000");
  shoot(out, "04b-chost-red", feed, 0);
  send(feed, "CMD_COUNTDOWN_SET:1111110");
  shoot(out, "04c-chost-yellow", feed, 0);
  send(feed, "CMD_COUNTDOWN_SET:0000010");
  shoot(out, "04d-chost-go", feed, 0);
  start("phase=start\tfalse=1\tleft=300000", 0);
  shoot(out, "05-false", feed, 0);
  start("phase=race\tround=3\trounds=10", 12);
  shoot(out, "06-race", feed, 0);
  shoot(out, "07-race-disconnected", feed, 0, false);
  start("phase=race\tleft=754000\tclock=run", 4);
  shoot(out, "08-race-time", feed, 4000);
  start("phase=race\tflag=yellow", 4);
  shoot(out, "09-yellow", feed, 0);
  shoot(out, "09b-yellow-disconnected", feed, 0, false);
  start("phase=ended", 8);
  shoot(out, "10-ended", feed, 0);
  start("phase=training\tlap=12\ttime=8,402\tnote=+0,014", 0);
  shoot(out, "11-training", feed, 0);
  start("phase=training\tlap=11\ttime=8,388\tnote=Bestzeit\ttop=1", 0);
  shoot(out, "12-training-best", feed, 0);
  shoot(out, "12b-training-best-disconnected", feed, 0, false);
  start("phase=training\tlap=113\ttime=1:12,388\tnote=+10,014", 0);
  shoot(out, "13-training-long", feed, 0);
  start("phase=training\tlap=10\trounds=12\ttime=8,402\tnote=+0,014", 0);
  shoot(out, "13b-run-rounds", feed, 0);
  start("phase=training\tlap=12\trounds=0\tleft=252000\tclock=hold\ttime=8,402\tnote=+0,014", 0);
  shoot(out, "13c-run-time", feed, 0);
  start("phase=training\tlap=5\ttime=8,402\tplace=4", 0);
  shoot(out, "13d-place", feed, 2000);
  shoot(out, "13e-place-disconnected", feed, 2000, false);
  start("phase=training\tlap=5\ttime=8,402\tplace=1\tplaceTrend=up", 0);
  shoot(out, "13f-place-gained", feed, 2000);
  start("phase=training\tlap=5\ttime=8,402\tplace=12\tplaceTrend=down", 0);
  shoot(out, "13g-place-lost-two-digits", feed, 2000);
  start("phase=training\tlap=5\ttime=8,402\tplace=128\tplaceTrend=down", 0);
  shoot(out, "13h-place-far", feed, 2000);
  start("phase=training\tlap=10\ttime=1:25,0\tplace=2\tplaceTrend=up\tplaceFinal=1", 0);
  shoot(out, "13i-place-final", feed, 2000);
  feedReset(feed, 0);
  start("phase=training", 0);
  shoot(out, "14-training-empty", feed, 0);
  start("phase=idle", 0);
  shoot(out, "15-idle-logo", feed, 0);
  start("phase=idle\tbest=8,388", 0);
  shoot(out, "16-idle-logo-best", feed, 0);
  start("phase=idle\tbest=8,388\tbestTrack=Nürburgring Süd", 0);
  shoot(out, "16b-idle-track", feed, 0);
  shoot(out, "16c-idle-picture", feed, 0, true, -1, true, true);
  shoot(out, "16d-idle-off", feed, 0, true, -1, false);
  shoot(out, "16g-idle-offer", feed, 0, true, -1, true, false, "0.2.4");
  shoot(out, "16i-idle-missed", feed, 0, true, -1, true, false, "0.2.4", true);
  shoot(out, "16h-idle-off-offer", feed, 0, true, -1, false, false, "0.2.4");
  start("phase=idle\tbest=8,388\tbestTrack=Große Acht mit Kurve", 0);
  shoot(out, "16e-idle-longer", feed, 0);
  start("phase=idle\tbest=1:12,388\tbestTrack=Große Acht mit Schikane und Überfahrt 2027", 0);
  shoot(out, "16f-idle-longest", feed, 0);
  Menu menu = {100, true, "Version 0.2.4", "192.168.178.120"}, off = {80, false, "Version 0.2.4", "kein WLAN"};
  shoot(out, "18c-start", feed, 0, true, -1, true, false, "", false, nullptr, true);
  shoot(out, "18d-start-off", feed, 0, true, -1, false, false, "", false, nullptr, true);
  shoot(out, "18-menu", feed, 0, true, -1, true, false, "", false, &menu);
  shoot(out, "18b-menu-off", feed, 0, true, -1, true, false, "", false, &off);
  shoot(out, "17-update", feed, 0, true, 42);
}

typedef std::vector<uint8_t> Bytes;

static bool readAt(void *file, uint32_t position, uint8_t *into, size_t length) {
  Bytes &from = *(Bytes *)file;
  if (position + length > from.size()) return false;
  memcpy(into, from.data() + position, length);
  return true;
}

static void menuTiles() {
  CHECK(menuTile(320, 240, 80, 50) == Tile::Brightness);
  CHECK(menuTile(320, 240, 240, 50) == Tile::Turn);
  CHECK(menuTile(240, 320, 60, 220) == Tile::Best);
  CHECK(menuTile(240, 320, 180, 220) == Tile::Close);
  CHECK(menuTile(240, 320, 180, 310) == Tile::None);
}

static void pictures() {
  Image image;
  Bytes frame = {0xFF, 0xD8, 0xFF, 0xE0, 0, 4, 1, 2, 0xFF, 0xC0, 0, 17, 8, 0, 172, 1, 64};
  CHECK(imageRead(readAt, &frame, image) && image.jpeg && image.width == 320 && image.height == 172);
  Bytes progressive = frame, cut(frame.begin(), frame.end() - 1), none;
  progressive[9] = 0xC2;
  CHECK(!imageRead(readAt, &progressive, image));
  CHECK(!imageRead(readAt, &cut, image));
  CHECK(!imageRead(readAt, &none, image));
  Bytes png = {0x89, 'P', 'N', 'G', 13, 10, 26, 10, 0, 0, 0, 13, 'I', 'H', 'D', 'R', 0, 0, 1, 64, 0, 0, 0, 172};
  CHECK(imageRead(readAt, &png, image) && !image.jpeg && image.width == 320 && image.height == 172);

  int found = 0;
  lgfx::LGFX_Sprite canvas;
  canvas.setColorDepth(16);
  canvas.createSprite(320, 172);
  lgfx::LGFX_Sprite whole;
  whole.setColorDepth(16);
  whole.createSprite(320, 240);
  for (auto &entry : std::filesystem::directory_iterator("sdcard/sponsor")) {
    std::ifstream file(entry.path(), std::ios::binary);
    Bytes data((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    std::string name = entry.path().filename().string();
    if (name[0] == '.') continue;
    found++;
    bool known = imageRead(readAt, &data, image) && image.jpeg && image.width == 320 && image.height == 240;
    bool drawn = known && canvas.drawJpg(data.data(), data.size(), 0, 0, 320, 172, 0, 34);
    // Next to the best time only the middle shows.
    bool middle = drawn && whole.drawJpg(data.data(), data.size(), 0, 0);
    for (int y = 0; middle && y < 172; y += 9) {
      for (int x = 0; x < 320; x += 7) middle = middle && canvas.readPixel(x, y) == whole.readPixel(x, y + 34);
    }
    if (!middle) printf("%s\n", name.c_str());
    CHECK(middle);
  }
  CHECK(found > 0);
}

int main(int count, char **arguments) {
  protocol();
  place();
  pictures();
  menuTiles();
  demo();
  screensBegin();
  lights();
  if (count > 1) screens(arguments[1]);
  printf(failures ? "%d checks failed\n" : "all checks passed\n", failures);
  return failures ? 1 : 0;
}
