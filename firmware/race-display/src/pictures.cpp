#include "pictures.h"

#include <SD.h>
#include <SPI.h>

#define FOLDER "/sponsor"
#define LOOK_MS 60000

static SPIClass wires(VSPI);
static char names[PICTURES_MAX][40];
static int count;
static bool card;
static uint32_t lookedAt;
static bool looked;
static bool resting;

static bool isPng(String name) {
  name.toLowerCase();
  return name.endsWith(".png");
}

static void find() {
  File folder = SD.open(FOLDER);
  if (!folder || !folder.isDirectory()) return;
  while (count < PICTURES_MAX) {
    File file = folder.openNextFile();
    if (!file) break;
    String name = file.name();
    String lower = name;
    lower.toLowerCase();
    // macOS leaves a "._" file next to every copied one.
    if (file.isDirectory() || name.startsWith(".") || !(isPng(lower) || lower.endsWith(".jpg") || lower.endsWith(".jpeg"))) continue;
    if (name.length() >= sizeof names[0]) continue;
    strlcpy(names[count++], name.c_str(), sizeof names[0]);
  }
  qsort(names, count, sizeof names[0], [](const void *a, const void *b) { return strcmp((const char *)a, (const char *)b); });
}

// A card may come later or be swapped; with pictures at hand there is nothing to look for.
void picturesLook(uint32_t now) {
  if (resting || count || (looked && now - lookedAt < LOOK_MS)) return;
  looked = true;
  lookedAt = now;
  SD.end();
  wires.begin(18, 19, 23, 5);
  card = SD.begin(5, wires, 20000000, "/sd", 2) && SD.cardType() != CARD_NONE;
  if (card) find();
  printf("sd card: %s, %d pictures\r\n", card ? "yes" : "none", count);
}

void picturesPause(bool paused) {
  resting = paused;
  looked = false;
  if (!paused) return;
  count = 0;
  SD.end();
}

int picturesCount() { return count; }
bool picturesCard() { return card; }

bool picturesPng(int index) { return isPng(names[index]); }

bool picturesPath(int index, char *into, size_t size) {
  if (index >= count) return false;
  snprintf(into, size, FOLDER "/%s", names[index]);
  return true;
}

void picturesDrop(int index) {
  if (index >= count) return;
  // With the card pulled out every picture fails, so start over once it is back.
  if (!SD.exists(FOLDER)) {
    count = 0;
    return;
  }
  count--;
  memmove(names[index], names[index + 1], (count - index) * sizeof names[0]);
}

static bool readAt(void *file, uint32_t position, uint8_t *into, size_t length) {
  File &from = *(File *)file;
  return from.seek(position) && from.read(into, length) == length;
}

bool pictureRead(const char *path, Image &image) {
  File file = SD.open(path);
  return file && imageRead(readAt, &file, image);
}
