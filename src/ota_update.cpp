#include "ota_update.h"
#include "config.h"
#include "config_manager.h"
#include "websocket_handler.h"
#include <Update.h>
#include <LittleFS.h>
#include <Arduino.h>

// WTRF bundle format: magic(4) + fw_size(4) + fw_data + fs_size(4) + fs_data

enum OTAState {
  OTA_IDLE, OTA_HEADER, OTA_FIRMWARE, OTA_FS_SIZE, OTA_FILESYSTEM, OTA_DONE
};

static OTAState  otaState    = OTA_IDLE;
static uint8_t   hdrBuf[8]   = {0};
static size_t    hdrPos      = 0;
static uint32_t  fwSize      = 0;
static uint32_t  fsSize      = 0;
static size_t    fwWritten   = 0;
static size_t    fsWritten   = 0;
static uint8_t   fsSizeBuf[4]= {0};
static size_t    fsSizePos   = 0;
static bool      otaError    = false;
static size_t    otaTotal    = 0;
static size_t    otaWritten  = 0;

static void otaReset() {
  otaState  = OTA_IDLE;
  hdrPos    = 0;
  fwSize    = 0;
  fsSize    = 0;
  fwWritten = 0;
  fsWritten = 0;
  fsSizePos = 0;
  otaError  = false;
}

static void processChunk(uint8_t* data, size_t len) {
  size_t pos = 0;

  while (pos < len && !otaError) {
    switch (otaState) {

      case OTA_IDLE:
        otaState = OTA_HEADER;
        // fall through

      case OTA_HEADER: {
        size_t need = 8 - hdrPos;
        size_t take = (len - pos) < need ? (len - pos) : need;
        memcpy(hdrBuf + hdrPos, data + pos, take);
        hdrPos += take;
        pos    += take;
        if (hdrPos < 8) break;
        if (memcmp(hdrBuf, "WTRF", 4) != 0) {
          Serial.println("OTA: bad magic");
          otaError = true; break;
        }
        fwSize = hdrBuf[4] | (hdrBuf[5]<<8) | (hdrBuf[6]<<16) | (hdrBuf[7]<<24);
        Serial.printf("OTA: fw_size=%u\n", fwSize);
        if (!Update.begin(fwSize, U_FLASH)) {
          Update.printError(Serial); otaError = true; break;
        }
        fwWritten = 0;
        otaState  = OTA_FIRMWARE;
        break;
      }

      case OTA_FIRMWARE: {
        size_t remain = fwSize - fwWritten;
        size_t take   = (len - pos) < remain ? (len - pos) : remain;
        if (take > 0) { Update.write(data + pos, take); fwWritten += take; pos += take; }
        if (fwWritten >= fwSize) {
          if (!Update.end(true)) { Update.printError(Serial); otaError = true; break; }
          Serial.printf("OTA: firmware done (%u bytes)\n", fwWritten);
          fsSizePos = 0;
          otaState  = OTA_FS_SIZE;
        }
        break;
      }

      case OTA_FS_SIZE: {
        size_t need = 4 - fsSizePos;
        size_t take = (len - pos) < need ? (len - pos) : need;
        memcpy(fsSizeBuf + fsSizePos, data + pos, take);
        fsSizePos += take;
        pos       += take;
        if (fsSizePos < 4) break;
        fsSize = fsSizeBuf[0] | (fsSizeBuf[1]<<8) | (fsSizeBuf[2]<<16) | (fsSizeBuf[3]<<24);
        Serial.printf("OTA: fs_size=%u\n", fsSize);
        LittleFS.end();
        if (!Update.begin(fsSize, U_SPIFFS)) {
          Update.printError(Serial); otaError = true; break;
        }
        fsWritten = 0;
        otaState  = OTA_FILESYSTEM;
        break;
      }

      case OTA_FILESYSTEM: {
        size_t remain = fsSize - fsWritten;
        size_t take   = (len - pos) < remain ? (len - pos) : remain;
        if (take > 0) { Update.write(data + pos, take); fsWritten += take; pos += take; }
        if (fsWritten >= fsSize) {
          if (!Update.end(true)) { Update.printError(Serial); otaError = true; break; }
          Serial.printf("OTA: filesystem done (%u bytes)\n", fsWritten);
          otaState = OTA_DONE;
        }
        break;
      }

      case OTA_DONE:
        pos = len;
        break;

      default:
        pos = len;
    }
  }
}

void initOTA(AsyncWebServer& server) {
  server.on("/api/ota/upload", HTTP_POST,
    [](AsyncWebServerRequest* request) {
      bool success = !otaError && (fwWritten > 0) && (fsWritten > 0);
      setOTAInProgress(false);
      Serial.printf("OTA response: success=%d state=%d err=%d fw=%u fs=%u\n",
        success, otaState, otaError, fwWritten, fsWritten);
      otaReset();
      AsyncWebServerResponse* res = request->beginResponse(200, "application/json",
        success ? "{\"ok\":true}" : "{\"ok\":false,\"err\":\"Flash failed\"}");
      res->addHeader("Connection", "close");
      request->send(res);
      if (success) { delay(800); ESP.restart(); }
    },
    [](AsyncWebServerRequest* request, const String& filename,
       size_t index, uint8_t* data, size_t len, bool final) {
      if (index == 0) {
        otaTotal   = request->contentLength();
        otaWritten = 0;
        otaReset();
        setOTAInProgress(true);
        Serial.printf("OTA stream start: %s (%u bytes)\n", filename.c_str(), otaTotal);
      }
      otaWritten += len;
      processChunk(data, len);
      if (final) Serial.printf("OTA stream end: %u/%u state=%d err=%d\n",
        otaWritten, otaTotal, otaState, otaError);
    }
  );
}
