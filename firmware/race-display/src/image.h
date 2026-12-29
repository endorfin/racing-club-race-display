#pragma once
#include <stddef.h>
#include <stdint.h>

struct Image {
  int width;
  int height;
  bool jpeg;
};

// Reads bytes from a place in the file; false if there are not that many.
typedef bool (*ReadAt)(void *file, uint32_t position, uint8_t *into, size_t length);

// Only what the display can decode: PNG and JPEG that is not progressive.
bool imageRead(ReadAt read, void *file, Image &image);
