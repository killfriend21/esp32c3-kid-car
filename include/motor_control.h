#pragma once
#include <Arduino.h>

void initMotors();
void setMotorTarget(float x, float y);  // x: steer, y: throttle  (-1 to 1)
void stopMotors();
void getMotorSpeed(int& left, int& right);  // -100 to 100 percent
