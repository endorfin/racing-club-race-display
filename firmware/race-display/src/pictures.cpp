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
    if (file.isDirectory() || name.startsWith(".") || !lower.endsWith(".png")) continue;
    if (name.length() >= sizeof names[0]) continue;
    strlcpy(names[count++], name.c_str(), sizeof names[0]);
  }
  qsort(names, count, sizeof names[0], [](const void *a, const void *b) { return strcmp((const char *)a, (const char *)b); });
}

// A card may come later or be swapped; with pictures at hand there is nothing to look for.
void picturesLook(uint32_t now) {
  if (count || (looked && now - lookedAt < LOOK_MS)) return;
  looked = true;
  lookedAt = now;
  SD.end();
  wires.begin(18, 19, 23, 5);
  card = SD.begin(5, wires, 20000000, "/sd", 3) && SD.cardType() != CARD_NONE;
  if (card) find();
  printf("sd card: %s, %d pictures\r\n", card ? "yes" : "none", count);
}

int picturesCount() { return count; }
bool picturesCard() { return card; }

bool picturesPath(int index, char *into, size_t size) {
  if (index >= count) return false;
  snprintf(into, size, FOLDER "/%s", names[index]);
  return true;
}

void picturesDrop(int index) {
  if (index >= count) return;
  count--;
  memmove(names[index], names[index + 1], (count - index) * sizeof names[0]);
}

bool pictureSize(const char *path, int &width, int &height) {
  File file = SD.open(path);
  uint8_t head[24];
  if (!file || file.read(head, sizeof head) != sizeof head || memcmp(head, "\x89PNG\r\n\x1a\n", 8) != 0) return false;
  width = head[16] << 24 | head[17] << 16 | head[18] << 8 | head[19];
  height = head[20] << 24 | head[21] << 16 | head[22] << 8 | head[23];
  return width > 0 && height > 0 && width <= 2000 && height <= 2000;
}
