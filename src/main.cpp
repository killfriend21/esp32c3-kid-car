#include <Arduino.h>
#include <LittleFS.h>
#include <WiFi.h>
#include <ESPAsyncWebServer.h>
#include <AsyncTCP.h>
#include <DNSServer.h>
#include <esp_task_wdt.h>

#include "config.h"
#include "config_manager.h"
#include "motor_control.h"
#include "led_status.h"
#include "websocket_handler.h"
#include "ota_update.h"
#include "config_page.h"
#include "https_server.h"

AsyncWebServer server(80);
DNSServer dnsServer;

void setup() {
  Serial.begin(115200);

  pinMode(9, INPUT_PULLUP);  // BOOT button

  esp_task_wdt_init(10, false);
  esp_task_wdt_add(NULL);

  configLoad();

  initLED();
  initMotors();

  if (!LittleFS.begin()) {
    Serial.println("LittleFS mount failed!");
  }

  WiFi.softAP(cfg.wifiSSID, cfg.wifiPassword);
  dnsServer.start(53, "*", WiFi.softAPIP());
  Serial.printf("AP IP: %s  SSID: %s\n",
    WiFi.softAPIP().toString().c_str(), cfg.wifiSSID);

  initWebSocket(server);
  initOTA(server);
  initConfigPage(server);
  server.serveStatic("/", LittleFS, "/").setDefaultFile("index.html");
  server.begin();

  initHttpsServer();  // HTTPS on port 443 (for iOS gyro permission)
}

// ── factory reset via BOOT button ──────────────────────────────────────────
static unsigned long bootHeldSince = 0;
static bool bootTriggered = false;

void loop() {
  esp_task_wdt_reset();
  dnsServer.processNextRequest();
  wsCleanup();
  updateLED();

  if (pendingRestart && millis() - restartTime > 800) {
    ESP.restart();
  }

  // กด BOOT ค้าง 5 วิ → factory reset
  if (!bootTriggered) {
    if (digitalRead(9) == LOW) {
      if (bootHeldSince == 0) bootHeldSince = millis();
      else if (millis() - bootHeldSince >= 5000) {
        bootTriggered = true;
        stopMotors();
        configReset();
        for (int i = 0; i < 10; i++) {
          digitalWrite(LED_PIN, HIGH); delay(100);
          digitalWrite(LED_PIN, LOW);  delay(100);
        }
        ESP.restart();
      }
    } else {
      bootHeldSince = 0;
    }
  }
}
