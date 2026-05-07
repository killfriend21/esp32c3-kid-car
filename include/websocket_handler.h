#pragma once
#include <ESPAsyncWebServer.h>

void initWebSocket(AsyncWebServer& server);
void wsCleanup();
void setOTAInProgress(bool v);
