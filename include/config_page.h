#pragma once
#include <ESPAsyncWebServer.h>

extern bool pendingRestart;
extern unsigned long restartTime;

void initConfigPage(AsyncWebServer& server);
