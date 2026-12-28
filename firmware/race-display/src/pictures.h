#pragma once
#include <Arduino.h>

#define PICTURES_MAX 64

void picturesLook(uint32_t now);
int picturesCount();
bool picturesCard();
bool picturesPath(int index, char *into, size_t size);
void picturesDrop(int index);
bool pictureSize(const char *path, int &width, int &height);
