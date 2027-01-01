#include "options.h"
#if SDC_CS!=255
#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include "vfs_api.h"
#include "sd_diskio.h"
//#define USE_SD
#include "config.h"
#include "sdmanager.h"
#include "display.h"
#include "player.h"
#include "network.h"
#include "storage.h"
#include "diagnostics.h"

#if defined(SD_SPIPINS) || SD_HSPI
SPIClass  SDSPI(HSPI);
#define SDREALSPI SDSPI
#else
  #define SDREALSPI SPI
#endif

#ifndef SDSPISPEED
  #define SDSPISPEED 20000000
#endif

SDManager sdman(FSImplPtr(new VFSImpl()));

bool SDManager::start(){
  StorageGuard _fs;
  ready = begin(SDC_CS, SDREALSPI, SDSPISPEED);
  vTaskDelay(10);
  if(!ready) ready = begin(SDC_CS, SDREALSPI, SDSPISPEED);
  vTaskDelay(20);
  if(!ready) ready = begin(SDC_CS, SDREALSPI, SDSPISPEED);
  vTaskDelay(50);
  if(!ready) ready = begin(SDC_CS, SDREALSPI, SDSPISPEED);
  return ready;
}

void SDManager::stop(){
  StorageGuard _fs;
  end();
  ready = false;
}

bool SDManager::cardProbe(){
  StorageGuard _fs;
  if(ready) {
    if(cardPresent()) return true;
    end();
    ready = false;
    return false;
  }
  pinMode(SDC_CS, OUTPUT);
  digitalWrite(SDC_CS, HIGH);
  SDREALSPI.begin();
  SDREALSPI.beginTransaction(SPISettings(400000, MSBFIRST, SPI_MODE0));
  for(uint8_t i = 0; i < 10; i++) SDREALSPI.transfer(0xFF);
  digitalWrite(SDC_CS, LOW);
  SDREALSPI.transfer(0xFF);
  static const uint8_t cmd0[6] = {0x40, 0x00, 0x00, 0x00, 0x00, 0x95};
  for(uint8_t i = 0; i < 6; i++) SDREALSPI.transfer(cmd0[i]);
  uint8_t r = 0xFF;
  for(uint8_t i = 0; i < 32; i++) {
    r = SDREALSPI.transfer(0xFF);
    if(!(r & 0x80)) break;
  }
  digitalWrite(SDC_CS, HIGH);
  SDREALSPI.transfer(0xFF);
  SDREALSPI.transfer(0xFF);
  SDREALSPI.endTransaction();
  return (r == 0x01);
}

bool SDManager::probe(){
  StorageGuard _fs;
  if(ready) {
    if(cardPresent()) return true;
    end();
    ready = false;
  }
  if(begin(SDC_CS, SDREALSPI, SDSPISPEED)) {
    ready = true;
    if(cardPresent()) return true;
    end();
    ready = false;
    return false;
  }
  ready = false;
  return false;
}
#include "diskio_impl.h"
bool SDManager::cardPresent() {
  StorageGuard _fs;
  if(!ready) return false;
  size_t ss = sectorSize();
  if(ss < 1 || ss > 512) {
    return false;
  }
  uint8_t buff[512] = { 0 };
  bool bread = readRAW(buff, 1);
  if(!bread) return false;
  return bread;
}

bool SDManager::_checkNoMedia(const char* path){
  if (path[strlen(path) - 1] == '/')
    snprintf(config.tmpBuf, sizeof(config.tmpBuf), "%s%s", path, ".nomedia");
  else
    snprintf(config.tmpBuf, sizeof(config.tmpBuf), "%s/%s", path, ".nomedia");
  bool nm = exists(config.tmpBuf);
  return nm;
}

bool SDManager::_endsWith (const char* base, const char* str) {
  if(base == NULL || str == NULL) return false;
  size_t blen = strlen(base);
  size_t slen = strlen(str);
  if(slen == 0) return false;
  while(blen > 0 && isspace((unsigned char)base[blen - 1])) blen--;
  if(blen < slen) return false;
  for(size_t i = 0; i < slen; i++){
    if(tolower((unsigned char)base[blen - slen + i]) != tolower((unsigned char)str[i])) return false;
  }
  return true;
}

void SDManager::listSD(File &plSDfile, File &plSDindex, const char* dirname, uint8_t levels) {
    File root = sdman.open(dirname);
    if (!root) {
        Serial.println("##[ERROR]#\tFailed to open directory");
        return;
    }
    if (!root.isDirectory()) {
        Serial.println("##[ERROR]#\tNot a directory");
        return;
    }

    uint32_t pos = 0;
    char* filePath;
    while (true) {
        vTaskDelay(2);
        bool isDir;
        String fileName = root.getNextFileName(&isDir);
        if (fileName.isEmpty()) break;
        filePath = (char*)malloc(fileName.length() + 1);
        if (filePath == NULL) {
            Serial.println("Memory allocation failed");
            break;
        }
        strcpy(filePath, fileName.c_str());
        const char* fn = strrchr(filePath, '/') + 1;
        if (isDir) {
            if (levels && !_checkNoMedia(filePath)) {
                listSD(plSDfile, plSDindex, filePath, levels - 1);
            }
        } else {
            if (_endsWith(strlwr((char*)fn), ".mp3") || _endsWith(fn, ".m4a") || _endsWith(fn, ".aac") ||
                _endsWith(fn, ".wav") || _endsWith(fn, ".flac")) {
                pos = plSDfile.position();
                plSDfile.printf("%s\t%s\t0\n", fn, filePath);
                plSDindex.write((uint8_t*)&pos, 4);
                Serial.print(".");
                if(display.mode()==SDCHANGE) display.putRequest(SDFILEINDEX, _sdFCount+1);
                _sdFCount++;
                if (_sdFCount % 64 == 0) Serial.println();
            }
        }
        free(filePath);
    }
    root.close();
}

void SDManager::indexSDPlaylist() {
  StorageGuard _fs;
  _sdFCount = 0;
  if(exists(PLAYLIST_SD_PATH)) remove(PLAYLIST_SD_PATH);
  if(exists(INDEX_SD_PATH)) remove(INDEX_SD_PATH);
  File playlist = open(PLAYLIST_SD_PATH, "w", true);
  if (!playlist) {
    return;
  }
  File index = open(INDEX_SD_PATH, "w", true);
  listSD(playlist, index, "/", SD_MAX_LEVELS);
  index.flush();
  index.close();
  playlist.flush();
  playlist.close();
  Serial.println();
  delay(50);
}

#ifndef SD_CARD_DETECT_INTERVAL_MS
  #define SD_CARD_DETECT_INTERVAL_MS 1500
#endif
static void sdCardDetectTask(void *pvParameters) {
  (void)pvParameters;
  diagRegisterTask("sdDetect");
  uint8_t pendingTarget = 0xFF;
  uint8_t pendingTicks = 0;
  bool wasPresent = false;
  bool firstRun = true;
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(SD_CARD_DETECT_INTERVAL_MS));
    if (display.mode() == UPDATING || display.mode() == SDCHANGE) continue;
    if (pendingTarget != 0xFF) {
      if ((uint8_t)config.getMode() == pendingTarget || ++pendingTicks > 20) {
        pendingTarget = 0xFF;
        pendingTicks = 0;
      }
      continue;
    }
    if (config.getMode() == PM_SDCARD) {
      if (!sdman.ready) continue;
      bool present = sdman.cardPresent();
      if (firstRun) {
        wasPresent = true;
        firstRun = false;
      }
      if (!present) {
        wasPresent = false;
        pendingTarget = PM_WEB;
        pendingTicks = 0;
        player.sendCommand({PR_CHANGEMODE, PM_WEB});
      } else {
        wasPresent = true;
      }
    } else {
#if SD_AUTOPLAY
      if (network.status == CONNECTED) {
        if (firstRun) {
          // Keep the saved mode after boot regardless of a card already
          // being inserted. Auto-switch only on a later insert/eject event.
          // Mount the card and leave it ready: switching to SD mode later
          // then does not need to reinitialize it.
          bool mounted = sdman.probe();
          wasPresent = mounted ? true : sdman.cardProbe();
          firstRun = false;
          continue;
        }
        bool present = sdman.cardProbe();
        if (present && !sdman.ready && !wasPresent) {
          if (sdman.probe()) {
            wasPresent = true;
            pendingTarget = PM_SDCARD;
            pendingTicks = 0;
            player.sendCommand({PR_CHANGEMODE, PM_SDCARD});
          } else {
            // Card answers but cannot be mounted; wait for removal/reinsert.
            wasPresent = true;
          }
        } else if (present && !wasPresent) {
          wasPresent = true;
          pendingTarget = PM_SDCARD;
          pendingTicks = 0;
          player.sendCommand({PR_CHANGEMODE, PM_SDCARD});
        } else if (!present) {
          wasPresent = false;
        }
      }
#else
      firstRun = false;
#endif
    }
  }
}

void SDManager::startAutoDetect() {
  static bool started = false;
  if (started) return;
  started = true;
  xTaskCreatePinnedToCore(sdCardDetectTask, "sdDetect", 1024 * 3, NULL, 1, NULL, 0);
}
#endif


