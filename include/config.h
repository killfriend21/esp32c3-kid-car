#pragma once

// === WiFi ===
#define WIFI_SSID       "KidCar"
#define WIFI_PASSWORD   "12345678"

// === Config Page ===
#define CONFIG_PASSWORD "config1234"
#define FIRMWARE_VERSION "1.0.0"

// === Pins ===
#define LED_PIN   8   // Built-in LED
#define STBY_PIN  10  // TB6612FNG STBY (HIGH = active)
#define PWMA_PIN  3   // Motor A PWM  (LEFT wheels)
#define AIN1_PIN  4   // Motor A IN1
#define AIN2_PIN  5   // Motor A IN2
#define PWMB_PIN  6   // Motor B PWM  (RIGHT wheels)
#define BIN1_PIN  7   // Motor B IN1
#define BIN2_PIN  2   // Motor B IN2

// === Motor defaults ===
#define DEFAULT_MAX_SPEED  200   // PWM duty 0-255
#define DEFAULT_DEADZONE   0.1f  // joystick deadzone

// === WebSocket ===
#define WS_CLEANUP_INTERVAL  1000  // ms

// === LED ===
#define LED_BLINK_INTERVAL   500   // ms
