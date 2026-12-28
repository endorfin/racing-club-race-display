#pragma once
#include <Arduino.h>

#define COMMAND_MAX 244

void bluetoothStart();
void bluetoothStop();
bool bluetoothConnected();
bool bluetoothTake(char *command);
void bluetoothSend(const char *answer);
