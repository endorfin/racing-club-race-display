#pragma once
#include <stdint.h>

void touchBegin();
// True once per tap, when the finger leaves the screen; x and y are pixels of the screen as it is turned.
bool touchTapped(uint8_t orientation, int width, int height, int &x, int &y);
