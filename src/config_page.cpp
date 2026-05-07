#include "config_page.h"
#include "config_manager.h"
#include <LittleFS.h>
#include <Arduino.h>
#include "config.h"

bool pendingRestart = false;
unsigned long restartTime = 0;

static char sessionToken[24] = "";

static void generateToken() {
  snprintf(sessionToken, sizeof(sessionToken), "%08lx%04x",
    (unsigned long)millis(), (unsigned)random(0xFFFF));
}

static bool isAuthorized(AsyncWebServerRequest* request) {
  if (!request->hasHeader("Cookie")) return false;
  String cookie = request->getHeader("Cookie")->value();
  char needle[36];
  snprintf(needle, sizeof(needle), "cfg_token=%s", sessionToken);
  return cookie.indexOf(needle) >= 0;
}

void initConfigPage(AsyncWebServer& server) {
  generateToken();

  server.on("/api/version", HTTP_GET, [](AsyncWebServerRequest* request) {
    char buf[32];
    snprintf(buf, sizeof(buf), "{\"version\":\"%s\"}", FIRMWARE_VERSION);
    request->send(200, "application/json", buf);
  });

  server.on("/config/login", HTTP_GET, [](AsyncWebServerRequest* request) {
    request->send(LittleFS, "/login.html", "text/html");
  });

  server.on("/config/login", HTTP_POST, [](AsyncWebServerRequest* request) {
    if (!request->hasParam("pass", true)) {
      request->send(401, "text/plain", "Unauthorized");
      return;
    }
    String pass = request->getParam("pass", true)->value();
    if (pass != String(cfg.configPassword)) {
      request->send(401, "text/plain", "Unauthorized");
      return;
    }
    char cookieVal[64];
    snprintf(cookieVal, sizeof(cookieVal),
      "cfg_token=%s; Path=/; HttpOnly; SameSite=Strict", sessionToken);
    AsyncWebServerResponse* res = request->beginResponse(200, "text/plain", "OK");
    res->addHeader("Set-Cookie", cookieVal);
    request->send(res);
  });

  server.on("/api/config", HTTP_GET, [](AsyncWebServerRequest* request) {
    if (!isAuthorized(request)) {
      request->send(401, "application/json", "{\"err\":\"Unauthorized\"}");
      return;
    }
    char buf[256];
    snprintf(buf, sizeof(buf),
      "{\"ssid\":\"%s\",\"wpass\":\"%s\",\"cfgpass\":\"%s\","
      "\"maxspeed\":%d,\"deadzone\":%.2f}",
      cfg.wifiSSID, cfg.wifiPassword, cfg.configPassword,
      cfg.maxSpeed, cfg.deadzone
    );
    request->send(200, "application/json", buf);
  });

  server.on("/api/config/save", HTTP_POST, [](AsyncWebServerRequest* request) {
    if (!isAuthorized(request)) {
      request->send(401, "text/plain", "Unauthorized");
      return;
    }
    auto getStr = [&](const char* key, char* dst, size_t sz) {
      if (request->hasParam(key, true))
        strlcpy(dst, request->getParam(key, true)->value().c_str(), sz);
    };
    auto getInt = [&](const char* key, int& dst) {
      if (request->hasParam(key, true))
        dst = request->getParam(key, true)->value().toInt();
    };
    auto getFloat = [&](const char* key, float& dst) {
      if (request->hasParam(key, true))
        dst = request->getParam(key, true)->value().toFloat();
    };

    getStr("ssid",    cfg.wifiSSID,       sizeof(cfg.wifiSSID));
    getStr("wpass",   cfg.wifiPassword,   sizeof(cfg.wifiPassword));
    getStr("cfgpass", cfg.configPassword, sizeof(cfg.configPassword));
    getInt("maxspeed", cfg.maxSpeed);
    getFloat("deadzone", cfg.deadzone);

    // Clamp values
    if (cfg.maxSpeed < 0)   cfg.maxSpeed = 0;
    if (cfg.maxSpeed > 255) cfg.maxSpeed = 255;
    if (cfg.deadzone < 0.0f) cfg.deadzone = 0.0f;
    if (cfg.deadzone > 0.5f) cfg.deadzone = 0.5f;

    configSave();
    request->send(200, "text/plain", "OK");
    pendingRestart = true;
    restartTime = millis();
  });

  server.on("/api/config/reset", HTTP_POST, [](AsyncWebServerRequest* request) {
    if (!isAuthorized(request)) {
      request->send(401, "text/plain", "Unauthorized");
      return;
    }
    configReset();
    request->send(200, "text/plain", "OK");
    pendingRestart = true;
    restartTime = millis();
  });

  server.on("/config/logout", HTTP_POST, [](AsyncWebServerRequest* request) {
    generateToken();
    AsyncWebServerResponse* res = request->beginResponse(200, "text/plain", "OK");
    res->addHeader("Set-Cookie", "cfg_token=; Path=/; Max-Age=0");
    request->send(res);
  });

  // Captive portal
  server.on("/hotspot-detect.html", HTTP_GET, [](AsyncWebServerRequest* r) {
    r->send(200, "text/html", "<HTML><HEAD><TITLE>Success</TITLE></HEAD><BODY>Success</BODY></HTML>");
  });
  server.on("/generate_204", HTTP_GET, [](AsyncWebServerRequest* r) { r->send(204); });
  server.on("/connectivity-check.html", HTTP_GET, [](AsyncWebServerRequest* r) { r->send(204); });
}
