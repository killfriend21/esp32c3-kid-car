#include "config_manager.h"
#include "config.h"
#include <Preferences.h>

DeviceConfig cfg;

static Preferences prefs;
static const char* NVS_NS = "kidcar";

static void applyDefaults() {
  strlcpy(cfg.wifiSSID,       WIFI_SSID,       sizeof(cfg.wifiSSID));
  strlcpy(cfg.wifiPassword,   WIFI_PASSWORD,   sizeof(cfg.wifiPassword));
  strlcpy(cfg.configPassword, CONFIG_PASSWORD, sizeof(cfg.configPassword));
  cfg.otaPassword[0] = '\0';
  cfg.maxSpeed = DEFAULT_MAX_SPEED;
  cfg.deadzone = DEFAULT_DEADZONE;
}

void configLoad() {
  applyDefaults();

  prefs.begin(NVS_NS, true);
  bool hasData = prefs.getBool("saved", false);
  prefs.end();

  if (!hasData) {
    Serial.println("Config: No saved config, using defaults");
    return;
  }

  prefs.begin(NVS_NS, true);
  prefs.getString("ssid",    cfg.wifiSSID,       sizeof(cfg.wifiSSID));
  prefs.getString("wpass",   cfg.wifiPassword,   sizeof(cfg.wifiPassword));
  prefs.getString("otapass", cfg.otaPassword,    sizeof(cfg.otaPassword));
  prefs.getString("cfgpass", cfg.configPassword, sizeof(cfg.configPassword));
  cfg.maxSpeed = prefs.getInt("maxspeed", cfg.maxSpeed);
  cfg.deadzone = prefs.getFloat("deadzone", cfg.deadzone);
  prefs.end();

  Serial.println("Config: Loaded from NVS");
}

void configSave() {
  prefs.begin(NVS_NS, false);
  prefs.putBool("saved",     true);
  prefs.putString("ssid",    cfg.wifiSSID);
  prefs.putString("wpass",   cfg.wifiPassword);
  prefs.putString("otapass", cfg.otaPassword);
  prefs.putString("cfgpass", cfg.configPassword);
  prefs.putInt("maxspeed",   cfg.maxSpeed);
  prefs.putFloat("deadzone", cfg.deadzone);
  prefs.end();

  Serial.println("Config: Saved to NVS");
}

void configReset() {
  applyDefaults();
  prefs.begin(NVS_NS, false);
  prefs.clear();
  prefs.end();
  Serial.println("Config: Reset to defaults");
}
