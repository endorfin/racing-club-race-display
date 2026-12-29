#pragma once
#include <Arduino.h>

#include "image.h"

#define PICTURES_MAX 64

void picturesLook(uint32_t now);
int picturesCount();
bool picturesCard();
bool picturesPng(int index);
bool picturesPath(int index, char *into, size_t size);
void picturesDrop(int index);
bool pictureRead(const char *path, Image &image);
