#include "websocket_handler.h"
#include "config.h"
#include "motor_control.h"
#include "led_status.h"
#include <Arduino.h>

static AsyncWebSocket ws("/ws");
static unsigned long lastWsCleanup = 0;
static bool otaInProgress = false;

void setOTAInProgress(bool v) {
  otaInProgress = v;
  if (v) stopMotors();
}

static void sendSpeed(AsyncWebSocketClient* client) {
  if (otaInProgress) return;
  int left, right;
  getMotorSpeed(left, right);
  char buf[32];
  snprintf(buf, sizeof(buf), "spd:%d,%d", left, right);
  client->text(buf);
}

static void onWsEvent(AsyncWebSocket* server,
                      AsyncWebSocketClient* client,
                      AwsEventType type,
                      void* arg,
                      uint8_t* data,
                      size_t len) {

  if (type == WS_EVT_CONNECT) {
    setClientConnected(true);
    Serial.printf("WS Client connected: %u\n", client->id());
    sendSpeed(client);
    return;
  }
  if (type == WS_EVT_DISCONNECT) {
    setClientConnected(false);
    stopMotors();  // Safety: หยุดมอเตอร์ทันทีเมื่อขาด connection
    Serial.printf("WS Client disconnected: %u\n", client->id());
    return;
  }
  if (type != WS_EVT_DATA) return;
  if (otaInProgress) return;

  char msg[64] = "";
  size_t copyLen = len < sizeof(msg)-1 ? len : sizeof(msg)-1;
  memcpy(msg, data, copyLen);
  msg[copyLen] = '\0';

  if (strcmp(msg, "stop") == 0) {
    stopMotors();
    ws.textAll("spd:0,0");
  } else if (strncmp(msg, "ping:", 5) == 0) {
    char pong[32];
    snprintf(pong, sizeof(pong), "pong:%s", msg + 5);
    client->text(pong);
  } else {
    float x, y;
    if (sscanf(msg, "%f,%f", &x, &y) == 2) {
      setMotorTarget(x, y);
      int left, right;
      getMotorSpeed(left, right);
      char buf[32];
      snprintf(buf, sizeof(buf), "spd:%d,%d", left, right);
      ws.textAll(buf);
    }
  }
}

void initWebSocket(AsyncWebServer& server) {
  ws.onEvent(onWsEvent);
  server.addHandler(&ws);
}

void wsCleanup() {
  unsigned long now = millis();
  if (now - lastWsCleanup >= WS_CLEANUP_INTERVAL) {
    lastWsCleanup = now;
    ws.cleanupClients();
  }
}
