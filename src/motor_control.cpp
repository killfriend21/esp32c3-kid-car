#include "motor_control.h"
#include "config.h"
#include "config_manager.h"
#include <Arduino.h>

static int currentLeft  = 0;  // -100 to 100
static int currentRight = 0;

static void setMotorA(int pwm) {  // pwm: -255 to 255 (negative = backward)
  int abs_pwm = abs(pwm);
  if (pwm > 0) {
    digitalWrite(AIN1_PIN, HIGH);
    digitalWrite(AIN2_PIN, LOW);
  } else if (pwm < 0) {
    digitalWrite(AIN1_PIN, LOW);
    digitalWrite(AIN2_PIN, HIGH);
  } else {
    digitalWrite(AIN1_PIN, LOW);
    digitalWrite(AIN2_PIN, LOW);
  }
  analogWrite(PWMA_PIN, abs_pwm);
}

static void setMotorB(int pwm) {  // pwm: -255 to 255 (negative = backward)
  int abs_pwm = abs(pwm);
  if (pwm > 0) {
    digitalWrite(BIN1_PIN, HIGH);
    digitalWrite(BIN2_PIN, LOW);
  } else if (pwm < 0) {
    digitalWrite(BIN1_PIN, LOW);
    digitalWrite(BIN2_PIN, HIGH);
  } else {
    digitalWrite(BIN1_PIN, LOW);
    digitalWrite(BIN2_PIN, LOW);
  }
  analogWrite(PWMB_PIN, abs_pwm);
}

void initMotors() {
  pinMode(STBY_PIN, OUTPUT);
  pinMode(AIN1_PIN, OUTPUT);
  pinMode(AIN2_PIN, OUTPUT);
  pinMode(BIN1_PIN, OUTPUT);
  pinMode(BIN2_PIN, OUTPUT);
  pinMode(PWMA_PIN, OUTPUT);
  pinMode(PWMB_PIN, OUTPUT);

  digitalWrite(STBY_PIN, HIGH);  // Enable driver
  stopMotors();
}

void setMotorTarget(float steer, float throttle) {
  // steer   x: -1=left, +1=right  (right joystick)
  // throttle y: -1=forward, +1=backward  (left joystick, screen-up = negative)
  if (fabsf(steer)    < cfg.deadzone) steer    = 0.0f;
  if (fabsf(throttle) < cfg.deadzone) throttle = 0.0f;

  // Steer 2× boost: steer แค่ครึ่งทางก็หยุดล้อหนึ่งได้, เกิน 0.5 ล้อถอยหลังเลย
  float leftF  = throttle - steer * 2.0f;
  float rightF = throttle + steer * 2.0f;

  if (leftF  >  1.0f) leftF  =  1.0f;
  if (leftF  < -1.0f) leftF  = -1.0f;
  if (rightF >  1.0f) rightF =  1.0f;
  if (rightF < -1.0f) rightF = -1.0f;

  currentLeft  = (int)(leftF  * 100.0f);
  currentRight = (int)(rightF * 100.0f);

  setMotorA((int)(leftF  * cfg.maxSpeed));
  setMotorB((int)(rightF * cfg.maxSpeed));
}

void stopMotors() {
  currentLeft  = 0;
  currentRight = 0;
  setMotorA(0);
  setMotorB(0);
}

void getMotorSpeed(int& left, int& right) {
  left  = currentLeft;
  right = currentRight;
}
