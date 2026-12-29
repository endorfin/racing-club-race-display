#include "image.h"

#include <string.h>

#define SIDE_MAX 2000
#define SEGMENTS_MAX 64

static bool fits(const Image &image) {
  return image.width > 0 && image.height > 0 && image.width <= SIDE_MAX && image.height <= SIDE_MAX;
}

static bool readPng(ReadAt read, void *file, Image &image) {
  uint8_t head[24];
  if (!read(file, 0, head, sizeof head) || memcmp(head, "\x89PNG\r\n\x1a\n", 8) != 0) return false;
  image.width = head[16] << 24 | head[17] << 16 | head[18] << 8 | head[19];
  image.height = head[20] << 24 | head[21] << 16 | head[22] << 8 | head[23];
  image.jpeg = false;
  return fits(image);
}

static bool readJpeg(ReadAt read, void *file, Image &image) {
  uint8_t part[9];
  if (!read(file, 0, part, 2) || part[0] != 0xFF || part[1] != 0xD8) return false;
  uint32_t position = 2;
  for (int i = 0; i < SEGMENTS_MAX; i++) {
    if (!read(file, position, part, 4) || part[0] != 0xFF) return false;
    uint8_t marker = part[1];
    if (marker == 0xFF) {
      position++;
      continue;
    }
    if (marker == 0xC0) {
      if (!read(file, position, part, sizeof part)) return false;
      image.height = part[5] << 8 | part[6];
      image.width = part[7] << 8 | part[8];
      image.jpeg = true;
      return fits(image);
    }
    bool otherFrame = marker > 0xC0 && marker <= 0xCF && marker != 0xC4 && marker != 0xC8 && marker != 0xCC;
    if (otherFrame || marker == 0xDA || marker == 0xD9) return false;
    position += 2 + (part[2] << 8 | part[3]);
  }
  return false;
}

bool imageRead(ReadAt read, void *file, Image &image) { return readPng(read, file, image) || readJpeg(read, file, image); }
