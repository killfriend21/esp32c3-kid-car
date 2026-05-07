#pragma once
#include <Arduino.h>

struct DeviceConfig {
  char wifiSSID[32];
  char wifiPassword[64];
  char otaPassword[32];
  char configPassword[32];
  int   maxSpeed;   // PWM duty 0-255
  float deadzone;   // joystick deadzone 0.0-0.5
};

extern DeviceConfig cfg;

void configLoad();
void configSave();
void configReset();
