#include "led_status.h"
#include "config.h"
#include <Arduino.h>

static int  connectedClients = 0;
static bool ledState         = false;
static unsigned long lastBlinkTime = 0;

void initLED() {
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);
}

void setClientConnected(bool connected) {
  if (connected) {
    connectedClients++;
  } else {
    connectedClients--;
    if (connectedClients < 0) connectedClients = 0;
  }
}

void updateLED() {
  if (connectedClients > 0) {
    digitalWrite(LED_PIN, HIGH);
    return;
  }

  unsigned long now = millis();
  if (now - lastBlinkTime >= LED_BLINK_INTERVAL) {
    lastBlinkTime = now;
    ledState      = !ledState;
    digitalWrite(LED_PIN, ledState);
  }
}
