#include "options.h"
#include "Arduino.h"
#include <SPIFFS.h>
#include <Update.h>
#include "config.h"
#include "netserver.h"
#include "player.h"
#include "telnet.h"
#include "display.h"
#include "network.h"
#include "mqtt.h"
#include "controls.h"
#include "commandhandler.h"
#include "timekeeper.h"
#include "storage.h"
#include "../displays/dspcore.h"
#include "../displays/widgets/widgetsconfig.h" //BitrateFormat

#if DSP_MODEL==DSP_DUMMY
#define DUMMYDISPLAY
#endif

#ifdef USE_SD
#include "sdmanager.h"
#endif
#ifndef MIN_MALLOC
#define MIN_MALLOC 24112
#endif
#ifndef NSQ_SEND_DELAY
  #define NSQ_SEND_DELAY       0
#endif
#ifndef NS_QUEUE_TICKS
  //#define NS_QUEUE_TICKS pdMS_TO_TICKS(2)
  #define NS_QUEUE_TICKS 0
#endif

#ifdef DEBUG_V
#define DBGVB( ... ) { char buf[200]; sprintf( buf, __VA_ARGS__ ) ; Serial.print("[DEBUG]\t"); Serial.println(buf); }
#else
#define DBGVB( ... )
#endif

//#define CORS_DEBUG //Enable CORS policy: 'Access-Control-Allow-Origin' (for testing)

NetServer netserver;

AsyncWebServer webserver(80);
AsyncWebSocket websocket("/ws");

void handleUpload(AsyncWebServerRequest *request, String filename, size_t index, uint8_t *data, size_t len, bool final);
void handleIndex(AsyncWebServerRequest * request);
void handleNotFound(AsyncWebServerRequest * request);
void onWsEvent(AsyncWebSocket *server, AsyncWebSocketClient *client, AwsEventType type, void *arg, uint8_t *data, size_t len);

bool  shouldReboot  = false;

struct UploadCtx {
  bool failed;
  int errorCode;
  size_t limit;
  size_t total;
  int lastProgress;
};

static UploadCtx* uploadCtx(AsyncWebServerRequest *request) {
  if(request->_tempObject == NULL) {
    request->_tempObject = calloc(1, sizeof(UploadCtx));
  }
  return (UploadCtx*)request->_tempObject;
}

static void jsonEscape(const char* src, char* dst, size_t dstSize) {
  if(dst == NULL || dstSize == 0) return;
  if(src == NULL) src = "";
  size_t j = 0;
  for(size_t i = 0; src[i] != 0 && j + 1 < dstSize; i++) {
    unsigned char c = (unsigned char)src[i];
    const char* rep = NULL;
    switch(c) {
      case '"': rep = "\\\""; break;
      case '\\': rep = "\\\\"; break;
      case '\n': rep = "\\n"; break;
      case '\r': rep = "\\r"; break;
      case '\t': rep = "\\t"; break;
      case '\b': rep = "\\b"; break;
      case '\f': rep = "\\f"; break;
      default: break;
    }
    if(rep != NULL) {
      if(j + 2 >= dstSize) break;
      dst[j++] = rep[0];
      dst[j++] = rep[1];
    } else if(c < 0x20) {
      if(j + 6 >= dstSize) break;
      int n = snprintf(dst + j, dstSize - j, "\\u%04x", (unsigned)c);
      if(n < 0) break;
      j += (size_t)n;
    } else {
      dst[j++] = (char)c;
    }
  }
  dst[j] = '\0';
}

#ifdef MQTT_ROOT_TOPIC
//Ticker mqttplaylistticker;
bool  mqttplaylistblock = false;
void mqttplaylistSend() {
  mqttplaylistblock = true;
//  mqttplaylistticker.detach();
  mqttPublishPlaylist();
  mqttplaylistblock = false;
}
#endif

char* updateError() {
  snprintf(netserver.nsBuf, sizeof(netserver.nsBuf), "Update failed with error (%d)<br /> %s", (int)Update.getError(), Update.errorString());
  return netserver.nsBuf;
}

bool NetServer::begin(bool quiet) {
  if(network.status==SDREADY) return true;
  if(!quiet) Serial.print("##[BOOT]#\tnetserver.begin\t");
  importRequest = IMDONE;
  irRecordEnable = false;
  if(psramInit()) {
    playerBufMax = 300000 > 16384 ? 300000 - 16384 : 0;
  } else {
    playerBufMax = config.store.abuff > 1 ? 1600 * (uint32_t)config.store.abuff - 1600 : 0;
  }
  nsQueue = xQueueCreate( 32, sizeof( nsRequestParams_t ) );
  while(nsQueue==NULL){ delay(1); }

  webserver.on("/", HTTP_ANY, handleIndex);
  webserver.onNotFound(handleNotFound);
  webserver.onFileUpload(handleUpload);

  webserver.serveStatic("/", SPIFFS, "/www/").setCacheControl("max-age=31536000");
#ifdef CORS_DEBUG
  DefaultHeaders::Instance().addHeader(F("Access-Control-Allow-Origin"), F("*"));
  DefaultHeaders::Instance().addHeader(F("Access-Control-Allow-Headers"), F("content-type"));
#endif
  webserver.begin();
  //if(strlen(config.store.mdnsname)>0)
  //  MDNS.begin(config.store.mdnsname);
  websocket.onEvent(onWsEvent);
  webserver.addHandler(&websocket);
  if(!quiet) Serial.println("done");
  return true;
}

void NetServer::sendFileResponse(AsyncWebServerRequest *request, const char * path) {
  StorageGuard _fs;
  File file;
  bool sdpl = strcmp(path, PLAYLIST_SD_PATH) == 0;
  if(sdpl){
    file = config.SDPLFS()->open(path, "r");
  }else{
    file = SPIFFS.open(path, "r");
  }
  if(!file){
    request->send(404, "text/plain", "Not found");
    return;
  }
  AsyncWebServerResponse *response = request->beginResponse(file, path, "application/octet-stream");
  if(response){
    response->addHeader("Cache-Control","no-cache");
    request->send(response);
  }else{
    file.close();
    request->send(404, "text/plain", "Not found");
  }
}

#ifndef DSP_NOT_FLIPPED
  #define DSP_CAN_FLIPPED true
#else
  #define DSP_CAN_FLIPPED false
#endif
#if !defined(HIDE_WEATHER) && (!defined(DUMMYDISPLAY) && !defined(USE_NEXTION))
  #define SHOW_WEATHER  true
#else
  #define SHOW_WEATHER  false
#endif

const char *getFormat(BitrateFormat _format) {
  switch (_format) {
    case BF_MP3:  return "MP3";
    case BF_AAC:  return "AAC";
    case BF_FLAC: return "FLC";
    case BF_OGG:  return "OGG";
    case BF_WAV:  return "WAV";
    default:      return "bitrate";
  }
}

void NetServer::processQueue(){
  if(nsQueue==NULL) return;
  nsRequestParams_t request;
  if(xQueueReceive(nsQueue, &request, NS_QUEUE_TICKS)){
    uint8_t clientId = request.clientId;
    char jesc[BUFLEN * 2];
    wsBuf[0]='\0';
    switch (request.type) {
      case PLAYLIST:        getPlaylist(clientId); break;
      case PLAYLISTSAVED:   {
        #ifdef USE_SD
        if(config.getMode()==PM_SDCARD) {
          config.initSDPlaylist();
        }
        #endif
        if(config.getMode()==PM_WEB){
          config.indexPlaylist(); 
          config.initPlaylist(); 
        }
        getPlaylist(clientId); break;
      }
      case GETACTIVE: {
          bool dbgact = false, nxtn=false;
          //String act = F("\"group_wifi\",");
          nsBuf[0]='\0';
          APPEND_GROUP("group_wifi");
          if (network.status == CONNECTED) {
                                                                //act += F("\"group_system\",");
                                                                APPEND_GROUP("group_system");
            if (BRIGHTNESS_PIN != 255 || DSP_CAN_FLIPPED || DSP_MODEL == DSP_NOKIA5110 || dbgact)    APPEND_GROUP("group_display");
          #ifdef USE_NEXTION
                                                                APPEND_GROUP("group_nextion");
            if (!SHOW_WEATHER || dbgact)                        APPEND_GROUP("group_weather");
            nxtn=true;
          #endif
                                                              #if defined(LCD_I2C) || defined(DSP_OLED)
                                                                APPEND_GROUP("group_oled");
                                                              #endif
                                                              #if !defined(HIDE_VU) && !defined(DUMMYDISPLAY)
                                                                APPEND_GROUP("group_vu");
                                                              #endif
            if (BRIGHTNESS_PIN != 255 || nxtn || dbgact)        APPEND_GROUP("group_brightness");
            if (DSP_CAN_FLIPPED || dbgact)                      APPEND_GROUP("group_tft");
            if (TS_MODEL != TS_MODEL_UNDEFINED || dbgact)       APPEND_GROUP("group_touch");
            if (DSP_MODEL == DSP_NOKIA5110)                     APPEND_GROUP("group_nokia");
                                                                APPEND_GROUP("group_timezone");
            if (SHOW_WEATHER || dbgact)                         APPEND_GROUP("group_weather");
                                                                APPEND_GROUP("group_controls");
            if (ENC_BTNL != 255 || ENC2_BTNL != 255 || dbgact)  APPEND_GROUP("group_encoder");
            if (IR_PIN != 255 || dbgact)                        APPEND_GROUP("group_ir");
            if (!psramInit())                                   APPEND_GROUP("group_buffer");
                                                              #if RTCSUPPORTED
                                                                APPEND_GROUP("group_rtc");
                                                              #else
                                                                APPEND_GROUP("group_wortc");
                                                              #endif
          }
          size_t len = strlen(nsBuf);
          if (len > 0 && nsBuf[len - 1] == ',') nsBuf[len - 1] = '\0';
          
          snprintf(wsBuf, sizeof(wsBuf), "{\"act\":[%s]}", nsBuf);
          break;
        }
      case GETINDEX:      {
          requestOnChange(STATION, clientId); 
          requestOnChange(TITLE, clientId); 
          requestOnChange(VOLUME, clientId); 
          requestOnChange(EQUALIZER, clientId); 
          requestOnChange(BALANCE, clientId); 
          requestOnChange(BITRATE, clientId); 
          requestOnChange(MODE, clientId); 
          requestOnChange(SDINIT, clientId);
          requestOnChange(GETPLAYERMODE, clientId); 
          if (config.getMode()==PM_SDCARD) { requestOnChange(SDPOS, clientId); requestOnChange(SDLEN, clientId); requestOnChange(SDSNUFFLE, clientId); } 
          return; 
          break;
        }
      case GETSYSTEM:     jsonEscape(config.store.mdnsname, jesc, sizeof(jesc));
                                  snprintf(wsBuf, sizeof(wsBuf), "{\"sst\":%d,\"aif\":%d,\"vu\":%d,\"softr\":%d,\"vut\":%d,\"mdns\":\"%s\",\"ipaddr\":\"%s\", \"abuff\": %d, \"telnet\": %d, \"watchdog\": %d }", 
                                  config.store.smartstart != 2, 
                                  config.store.audioinfo, 
                                  config.store.vumeter, 
                                  config.store.softapdelay,
                                  config.vuThreshold,
                                  jesc,
                                  config.ipToStr(WiFi.localIP()),
                                  config.store.abuff,
                                  config.store.telnet,
                                  config.store.watchdog); 
                                  break;
      case GETSCREEN:     sprintf (wsBuf, "{\"flip\":%d,\"inv\":%d,\"nump\":%d,\"tsf\":%d,\"tsd\":%d,\"dspon\":%d,\"br\":%d,\"con\":%d,\"scre\":%d,\"scrt\":%d,\"scrb\":%d,\"scrpe\":%d,\"scrpt\":%d,\"scrpb\":%d,\"scrspd\":%d}", 
                                  config.store.flipscreen, 
                                  config.store.invertdisplay, 
                                  config.store.numplaylist, 
                                  config.store.fliptouch, 
                                  config.store.dbgtouch, 
                                  config.store.dspon, 
                                  config.store.brightness, 
                                  config.store.contrast,
                                  config.store.screensaverEnabled,
                                  config.store.screensaverTimeout,
                                  config.store.screensaverBlank,
                                  config.store.screensaverPlayingEnabled,
                                  config.store.screensaverPlayingTimeout,
                                  config.store.screensaverPlayingBlank,
                                  config.store.screensaverClockSpeed);
                                  break;
      case GETTIMEZONE:   {
                                  jsonEscape(config.store.sntp1, jesc, sizeof(jesc));
                                  snprintf(wsBuf, sizeof(wsBuf), "{\"tzh\":%d,\"tzm\":%d,\"sntp1\":\"%s\",", config.store.tzHour, config.store.tzMin, jesc);
                                  jsonEscape(config.store.sntp2, jesc, sizeof(jesc));
                                  size_t wl = strlen(wsBuf);
                                  snprintf(wsBuf + wl, sizeof(wsBuf) - wl, "\"sntp2\":\"%s\", \"timeint\":%d,\"timeintrtc\":%d}", jesc, config.store.timeSyncInterval, config.store.timeSyncIntervalRTC);
                                  break;
                                }
      case GETWEATHER:    {
                                  jsonEscape(config.store.weatherlat, jesc, sizeof(jesc));
                                  snprintf(wsBuf, sizeof(wsBuf), "{\"wen\":%d,\"wlat\":\"%s\",", config.store.showweather, jesc);
                                  size_t wl = strlen(wsBuf);
                                  jsonEscape(config.store.weatherlon, jesc, sizeof(jesc));
                                  snprintf(wsBuf + wl, sizeof(wsBuf) - wl, "\"wlon\":\"%s\",", jesc);
                                  wl = strlen(wsBuf);
                                  jsonEscape(config.store.weatherkey, jesc, sizeof(jesc));
                                  snprintf(wsBuf + wl, sizeof(wsBuf) - wl, "\"wkey\":\"%s\",\"wint\":%d}", jesc, config.store.weatherSyncInterval);
                                  break;
                                }
      case GETCONTROLS:   sprintf (wsBuf, "{\"vols\":%d,\"enca\":%d,\"irtl\":%d,\"skipup\":%d}", 
                                  config.store.volsteps, 
                                  config.store.encacc, 
                                  config.store.irtlp,
                                  config.store.skipPlaylistUpDown); 
                                  break;
      case DSPON:         sprintf (wsBuf, "{\"dspontrue\":%d}", 1); break;
      case STATION:       requestOnChange(STATIONNAME, clientId); requestOnChange(ITEM, clientId); break;
      case STATIONNAME:   jsonEscape(config.station.name, jesc, sizeof(jesc));
                                  snprintf(wsBuf, sizeof(wsBuf), "{\"payload\":[{\"id\":\"nameset\", \"value\": \"%s\"}]}", jesc); break;
      case ITEM:          snprintf(wsBuf, sizeof(wsBuf), "{\"current\": %d}", config.lastStation()); break;
      case TITLE:         jsonEscape(config.station.title, jesc, sizeof(jesc));
                                  snprintf(wsBuf, sizeof(wsBuf), "{\"payload\":[{\"id\":\"meta\", \"value\": \"%s\"}]}", jesc);
                                  telnet.printf("##CLI.META#: %s\n> ", config.station.title); break;
      case VOLUME:        snprintf(wsBuf, sizeof(wsBuf), "{\"payload\":[{\"id\":\"volume\", \"value\": %d}]}", config.store.volume); telnet.printf("##CLI.VOL#: %d\n", config.store.volume); break;
      case NRSSI:         snprintf(wsBuf, sizeof(wsBuf), "{\"payload\":[{\"id\":\"rssi\", \"value\": %d}, {\"id\":\"heap\", \"value\": %d}]}", rssi, (player.isRunning() && config.store.audioinfo && playerBufMax > 0)?(int)(100*player.inBufferFilled()/playerBufMax):0); break;
      case SDPOS:         snprintf(wsBuf, sizeof(wsBuf), "{\"sdpos\": %lu,\"sdend\": %lu,\"sdtpos\": %lu,\"sdtend\": %lu}", 
                                  (unsigned long)player.getPlaybackFilePos(), 
                                  (unsigned long)player.getFileSize(), 
                                  (unsigned long)player.getAudioCurrentTime(), 
                                  (unsigned long)player.getAudioFileDuration()); 
                                  break;
      case SDLEN:         snprintf(wsBuf, sizeof(wsBuf), "{\"sdmin\": %lu,\"sdmax\": %lu}", (unsigned long)player.sd_min, (unsigned long)player.sd_max); break;
      case SDSNUFFLE:     snprintf(wsBuf, sizeof(wsBuf), "{\"snuffle\": %d}", config.store.sdsnuffle); break;
      case BITRATE:       snprintf(wsBuf, sizeof(wsBuf), "{\"payload\":[{\"id\":\"bitrate\", \"value\": %d}, {\"id\":\"fmt\", \"value\": \"%s\"}]}", config.station.bitrate, getFormat(config.configFmt)); break;
      case MODE:          snprintf(wsBuf, sizeof(wsBuf), "{\"payload\":[{\"id\":\"playerwrap\", \"value\": \"%s\"}]}", player.status() == PLAYING ? "playing" : "stopped"); telnet.info(); break;
      case EQUALIZER:     snprintf(wsBuf, sizeof(wsBuf), "{\"payload\":[{\"id\":\"bass\", \"value\": %d}, {\"id\": \"middle\", \"value\": %d}, {\"id\": \"trebble\", \"value\": %d}]}", config.store.bass, config.store.middle, config.store.trebble); break;
      case BALANCE:       snprintf(wsBuf, sizeof(wsBuf), "{\"payload\":[{\"id\": \"balance\", \"value\": %d}]}", config.store.balance); break;
      case SDINIT:        snprintf(wsBuf, sizeof(wsBuf), "{\"sdinit\": %d}", SDC_CS!=255); break;
      case GETPLAYERMODE: snprintf(wsBuf, sizeof(wsBuf), "{\"playermode\": \"%s\"}", config.getMode()==PM_SDCARD?"modesd":"modeweb"); break;
      #ifdef USE_SD
        case CHANGEMODE:    player.sendCommand({PR_CHANGEMODE, config.newConfigMode}); return; break;
      #endif
      default:          break;
    }
    if (strlen(wsBuf) > 0) {
      if (clientId == 0) { websocket.textAll(wsBuf); }else{ websocket.text(clientId, wsBuf); }
  #ifdef MQTT_ROOT_TOPIC
      if (clientId == 0 && (request.type == STATION || request.type == ITEM || request.type == TITLE || request.type == MODE)) mqttPublishStatus();
      if (clientId == 0 && request.type == VOLUME) mqttPublishVolume();
  #endif
    }
  }
}

void NetServer::loop() {
  if(network.status==SDREADY) return;
  if (shouldReboot) {
    Serial.println("Rebooting...");
    delay(100);
    ESP.restart();
  }
  processQueue();
  websocket.cleanupClients();
  switch (importRequest) {
    case IMPL:    if(!importPlaylist()) Serial.println("##[ERROR]#\tPlaylist import failed"); importRequest = IMDONE; break;
    case IMWIFI:  config.saveWifi(); importRequest = IMDONE; break;
    default:      break;
  }
  //processQueue();
}

#if IR_PIN!=255
void NetServer::irToWs(const char* protocol, uint64_t irvalue) {
  wsBuf[0]='\0';
  snprintf(wsBuf, sizeof(wsBuf), "{\"ircode\": %llu, \"protocol\": \"%s\"}", (unsigned long long)irvalue, protocol);
  websocket.textAll(wsBuf);
}
void NetServer::irValsToWs() {
  if (!irRecordEnable) return;
  wsBuf[0]='\0';
  snprintf(wsBuf, sizeof(wsBuf), "{\"irvals\": [%llu, %llu, %llu]}", (unsigned long long)config.ircodes.irVals[config.irindex][0], (unsigned long long)config.ircodes.irVals[config.irindex][1], (unsigned long long)config.ircodes.irVals[config.irindex][2]);
  websocket.textAll(wsBuf);
}
#endif

void NetServer::onWsMessage(void *arg, uint8_t *data, size_t len, uint8_t clientId) {
  AwsFrameInfo *info = (AwsFrameInfo*)arg;
  if (info->final && info->index == 0 && info->len == len && info->opcode == WS_TEXT) {
    char msg[132];
    if (len == 0 || len >= sizeof(msg)) return;
    memcpy(msg, data, len);
    msg[len] = 0;
    if (config.parseWsCommand(msg, _wscmd, _wsval, sizeof(_wscmd))) {
      if (strcmp(_wscmd, "ping") == 0) {
        websocket.text(clientId, "{\"pong\": 1}");
        return;
      }
      if (strcmp(_wscmd, "trebble") == 0) {
        int8_t valb = atoi(_wsval);
        config.setTone(config.store.bass, config.store.middle, valb);
        return;
      }
      if (strcmp(_wscmd, "middle") == 0) {
        int8_t valb = atoi(_wsval);
        config.setTone(config.store.bass, valb, config.store.trebble);
        return;
      }
      if (strcmp(_wscmd, "bass") == 0) {
        int8_t valb = atoi(_wsval);
        config.setTone(valb, config.store.middle, config.store.trebble);
        return;
      }
      if (strcmp(_wscmd, "submitplaylistdone") == 0) {
#ifdef MQTT_ROOT_TOPIC
        //mqttplaylistticker.attach(5, mqttplaylistSend);
        timekeeper.waitAndDo(5, mqttplaylistSend);
#endif
        if (player.isRunning()) player.sendCommand({PR_PLAY, -config.lastStation()});
        return;
      }
      
      cmd.post(_wscmd, _wsval, clientId);
      return;
    }
  }
}

void NetServer::getPlaylist(uint8_t clientId) {
  snprintf(nsBuf, sizeof(nsBuf), "{\"file\": \"http://%s%s\"}", config.ipToStr(WiFi.localIP()), PLAYLIST_PATH);
  if (clientId == 0) { websocket.textAll(nsBuf); } else { websocket.text(clientId, nsBuf); }
}

int NetServer::_readPlaylistLine(File &file, char * line, size_t size){
  int bytesRead = file.readBytesUntil('\n', line, size);
  if(bytesRead>0){
    line[bytesRead] = 0;
    if(line[bytesRead-1]=='\r') line[bytesRead-1]=0;
  }
  return bytesRead;
}

bool NetServer::importPlaylist() {
  StorageGuard _fs;
  if(config.getMode()==PM_SDCARD) {
    SPIFFS.remove(TMP_PATH);
    return false;
  }
  File tempfile = SPIFFS.open(TMP_PATH, "r");
  if (!tempfile) {
    return false;
  }
  char linePl[BUFLEN*3];
  int sOvol;
  int format = 0; // 1 = csv, 2 = json
  size_t lines = 0;
  while (tempfile.available()) {
    int n = _readPlaylistLine(tempfile, linePl, sizeof(linePl)-1);
    if (n <= 0) continue;
    if (format == 0) {
      if (config.parseCSV(linePl, nsBuf, sizeof(nsBuf), nsBuf2, sizeof(nsBuf2), sOvol)) format = 1;
      else if (config.parseJSON(linePl, nsBuf, sizeof(nsBuf), nsBuf2, sizeof(nsBuf2), sOvol)) format = 2;
      else { tempfile.close(); SPIFFS.remove(TMP_PATH); return false; }
    }
    if (format == 1) {
      if (!config.parseCSV(linePl, nsBuf, sizeof(nsBuf), nsBuf2, sizeof(nsBuf2), sOvol)) {
        tempfile.close();
        SPIFFS.remove(TMP_PATH);
        return false;
      }
    } else {
      if (!config.parseJSON(linePl, nsBuf, sizeof(nsBuf), nsBuf2, sizeof(nsBuf2), sOvol)) {
        tempfile.close();
        SPIFFS.remove(TMP_PATH);
        return false;
      }
    }
    lines++;
  }
  if (format == 0 || lines == 0) {
    tempfile.close();
    SPIFFS.remove(TMP_PATH);
    return false;
  }
  if (format == 1) {
    tempfile.close();
    if (SPIFFS.exists(INDEX_PATH)) SPIFFS.remove(INDEX_PATH);
    if (SPIFFS.exists(PLAYLIST_PATH)) SPIFFS.remove(PLAYLIST_PATH);
    if (!SPIFFS.rename(TMP_PATH, PLAYLIST_PATH)) {
      SPIFFS.remove(TMP_PATH);
      return false;
    }
    requestOnChange(PLAYLISTSAVED, 0);
    return true;
  }
  // JSON -> CSV conversion after full validation
  tempfile.seek(0, SeekSet);
  if (SPIFFS.exists(INDEX_PATH)) SPIFFS.remove(INDEX_PATH);
  if (SPIFFS.exists(PLAYLIST_PATH)) SPIFFS.remove(PLAYLIST_PATH);
  File playlistfile = SPIFFS.open(PLAYLIST_PATH, "w");
  if (!playlistfile) {
    tempfile.close();
    SPIFFS.remove(TMP_PATH);
    return false;
  }
  bool ok = true;
  while (tempfile.available()) {
    int n = _readPlaylistLine(tempfile, linePl, sizeof(linePl)-1);
    if (n <= 0) continue;
    if (!config.parseJSON(linePl, nsBuf, sizeof(nsBuf), nsBuf2, sizeof(nsBuf2), sOvol)) { ok = false; break; }
    int w = snprintf(linePl, sizeof(linePl), "%s\t%s\t%d", nsBuf, nsBuf2, sOvol);
    if (w <= 0 || (size_t)w >= sizeof(linePl)) { ok = false; break; }
    size_t written = playlistfile.println(linePl);
    if (written == 0) { ok = false; break; }
  }
  playlistfile.flush();
  playlistfile.close();
  tempfile.close();
  if (!ok) {
    SPIFFS.remove(PLAYLIST_PATH);
    SPIFFS.remove(TMP_PATH);
    return false;
  }
  SPIFFS.remove(TMP_PATH);
  requestOnChange(PLAYLISTSAVED, 0);
  return true;
}

void NetServer::requestOnChange(requestType_e request, uint8_t clientId) {
  if(nsQueue==NULL) return;
  nsRequestParams_t nsrequest;
  nsrequest.type = request;
  nsrequest.clientId = clientId;
  xQueueSend(nsQueue, &nsrequest, NSQ_SEND_DELAY);
}

void NetServer::resetQueue(){
  if(nsQueue!=NULL) xQueueReset(nsQueue);
}

void handleUpload(AsyncWebServerRequest *request, String filename, size_t index, uint8_t *data, size_t len, bool final) {
  UploadCtx *ctx = uploadCtx(request);
  if(ctx == NULL) return;
  if(request->url()=="/upload"){
    StorageGuard _fs;
    if (!index) {
      if(SPIFFS.exists(TMP_PATH)) SPIFFS.remove(TMP_PATH);
      size_t total = SPIFFS.totalBytes();
      size_t used = SPIFFS.usedBytes();
      const size_t reserve = 8192;
      ctx->limit = (total > used + reserve) ? total - used - reserve : 0;
      request->_tempFile = SPIFFS.open(TMP_PATH, "w");
      if(!request->_tempFile || ctx->limit == 0) {
        Serial.printf("##[UPLOAD]# open=%d total=%u used=%u limit=%u\n", (bool)request->_tempFile, (unsigned)total, (unsigned)used, (unsigned)ctx->limit);
        ctx->failed = true;
        ctx->errorCode = 413;
        if(request->_tempFile) request->_tempFile.close();
        SPIFFS.remove(TMP_PATH);
      }
    }
    if (!ctx->failed && len) {
      if(index > ctx->limit || len > ctx->limit - index) {
        Serial.printf("##[UPLOAD]# limit hit idx=%u len=%u limit=%u\n", (unsigned)index, (unsigned)len, (unsigned)ctx->limit);
        ctx->failed = true;
        ctx->errorCode = 413;
        request->_tempFile.close();
        SPIFFS.remove(TMP_PATH);
      } else {
        size_t written = request->_tempFile.write(data, len);
        if(written != len) {
          Serial.printf("##[UPLOAD]# write fail idx=%u len=%u written=%u limit=%u\n", (unsigned)index, (unsigned)len, (unsigned)written, (unsigned)ctx->limit);
          ctx->failed = true;
          ctx->errorCode = 413;
          request->_tempFile.close();
          SPIFFS.remove(TMP_PATH);
        }
      }
    }
    if (final) {
      if(request->_tempFile) request->_tempFile.close();
      if(ctx->failed) SPIFFS.remove(TMP_PATH);
    }
  }else if(request->url()=="/update"){
    if (!index) {
      int target = U_FLASH;
      AsyncWebParameter *p = request->getParam("updatetarget", true);
      if(p && p->value() == "spiffs") target = U_SPIFFS;
      Serial.printf("Update Start: %s\n", filename.c_str());
      ctx->total = request->contentLength();
      ctx->lastProgress = -1;
      player.sendCommand({PR_STOP, 0});
      display.putRequest(NEWMODE, UPDATING);
      display.putRequest(UPDATEPROGRESS, 0);
      if (!Update.begin(UPDATE_SIZE_UNKNOWN, target)) {
        Update.printError(Serial);
        ctx->failed = true;
        ctx->errorCode = 500;
      }
    }
    if (!ctx->failed && !Update.hasError() && len) {
      if (Update.write(data, len) != len) {
        Update.printError(Serial);
        ctx->failed = true;
        ctx->errorCode = 500;
      }
    }
    if (!ctx->failed && !Update.hasError() && ctx->total > 0) {
      size_t uploaded = index + len;
      int percent = (int)((uploaded * 100ULL) / (unsigned long long)ctx->total);
      if(percent > 99) percent = 99;
      if(percent == 0 || percent >= ctx->lastProgress + 2) {
        ctx->lastProgress = percent;
        display.putRequest(UPDATEPROGRESS, percent);
      }
    }
    if (final) {
      if (!ctx->failed && Update.end(true)) {
        Serial.printf("Update Success: %uB\n", index + len);
        display.putRequest(UPDATEPROGRESS, 100);
      } else {
        Update.printError(Serial);
        ctx->failed = true;
        ctx->errorCode = 500;
      }
    }
  }else{ // "/webboard"
    StorageGuard _fs;
    DBGVB("File: %s, size:%u bytes, index: %u, final: %s\n", filename.c_str(), len, index, final?"true":"false");
    if (!index) {
      String spath = "/www/";
      if(filename=="playlist.csv" || filename=="wifi.csv") spath = "/data/";
      request->_tempFile = SPIFFS.open(spath + filename , "w");
      if(!request->_tempFile) {
        ctx->failed = true;
        ctx->errorCode = 500;
      }
    }
    if (!ctx->failed && len) {
      if(request->_tempFile.write(data, len) != len) {
        ctx->failed = true;
        ctx->errorCode = 500;
      }
    }
    if (final) {
      if(request->_tempFile) request->_tempFile.close();
      if(!ctx->failed && filename=="playlist.csv") netserver.requestOnChange(PLAYLISTSAVED, 0);
    }
  }
}

void onWsEvent(AsyncWebSocket *server, AsyncWebSocketClient *client, AwsEventType type, void *arg, uint8_t *data, size_t len) {
  switch (type) {
    case WS_EVT_CONNECT: /*netserver.requestOnChange(STARTUP, client->id()); */if (config.store.audioinfo) Serial.printf("[WEBSOCKET] client #%lu connected from %s\n", client->id(), config.ipToStr(client->remoteIP())); break;
    case WS_EVT_DISCONNECT: if (config.store.audioinfo) Serial.printf("[WEBSOCKET] client #%lu disconnected\n", client->id()); break;
    case WS_EVT_DATA: netserver.onWsMessage(arg, data, len, client->id()); break;
    case WS_EVT_PONG:
    case WS_EVT_ERROR:
      break;
  }
}
void handleNotFound(AsyncWebServerRequest * request) {
#if defined(HTTP_USER) && defined(HTTP_PASS)
  if(network.status == CONNECTED)
    if (request->url() == "/logout") {
      request->send(401);
      return;
    }
    if (!request->authenticate(HTTP_USER, HTTP_PASS)) {
      return request->requestAuthentication();
    }
#endif
  if(request->url()=="/emergency") { request->send_P(200, "text/html", emergency_form); return; }
  if(request->method() == HTTP_POST && request->url()=="/webboard" && config.emptyFS) { request->redirect("/"); ESP.restart(); return; }
  if(request->method() == HTTP_POST && request->url()=="/webboard") {
    UploadCtx *ctx = (UploadCtx*)request->_tempObject;
    if(ctx && ctx->failed) {
      request->send(ctx->errorCode ? ctx->errorCode : 500, "text/plain", "Upload failed");
      return;
    }
  }
  if (request->method() == HTTP_GET) {
    DBGVB("[%s] client ip=%s request of %s", __func__, config.ipToStr(request->client()->remoteIP()), request->url().c_str());
    if (strcmp(request->url().c_str(), PLAYLIST_PATH) == 0 || 
        strcmp(request->url().c_str(), SSIDS_PATH) == 0 || 
        strcmp(request->url().c_str(), INDEX_PATH) == 0 || 
        strcmp(request->url().c_str(), TMP_PATH) == 0 || 
        strcmp(request->url().c_str(), PLAYLIST_SD_PATH) == 0 || 
        strcmp(request->url().c_str(), INDEX_SD_PATH) == 0) {
      if(strcmp(request->url().c_str(), PLAYLIST_PATH) == 0 && config.getMode()==PM_SDCARD){
        netserver.sendFileResponse(request, PLAYLIST_SD_PATH);
      }else{
        netserver.sendFileResponse(request, request->url().c_str());
      }
      return;
    }// if (strcmp(request->url().c_str(), PLAYLIST_PATH) == 0 || 
  }// if (request->method() == HTTP_GET)
  
  if (request->method() == HTTP_POST) {
    if(request->url()=="/webboard"){ request->redirect("/"); return; } // <--post files from /data/www
    if(request->url()=="/upload"){ // <--upload playlist.csv or wifi.csv
      StorageGuard _fs;
      UploadCtx *ctx = (UploadCtx*)request->_tempObject;
      if(ctx && ctx->failed) {
        request->send(ctx->errorCode ? ctx->errorCode : 500, "text/plain", ctx->errorCode == 413 ? "Playlist too large for SPIFFS" : "Upload failed");
        return;
      }
      if (request->hasParam("plfile", true, true)) {
        if(!SPIFFS.exists(TMP_PATH)) { request->send(400, "text/plain", "No file uploaded"); return; }
        netserver.importRequest = IMPL;
        request->send(200);
      } else if (request->hasParam("wifile", true, true)) {
        if(!SPIFFS.exists(TMP_PATH)) { request->send(400, "text/plain", "No file uploaded"); return; }
        netserver.importRequest = IMWIFI;
        request->send(200);
      } else {
        request->send(404);
      }
      return;
    }
    if(request->url()=="/update"){ // <--upload firmware
      UploadCtx *ctx = (UploadCtx*)request->_tempObject;
      bool ok = !Update.hasError() && (!ctx || !ctx->failed);
      shouldReboot = ok;
      AsyncWebServerResponse *response = request->beginResponse(ok ? 200 : 500, "text/plain", ok ? "OK" : updateError());
      response->addHeader("Connection", "close");
      request->send(response);
      return;
    }
  }// if (request->method() == HTTP_POST)
  
  if (request->url() == "/favicon.ico") {
    request->send(200, "image/x-icon", "data:,");
    return;
  }
  if (request->url() == "/variables.js") {
    snprintf(netserver.nsBuf, sizeof(netserver.nsBuf), "var yoVersion='%s';\nvar formAction='%s';\nvar playMode='%s';\n", YOVERSION, (network.status == CONNECTED && !config.emptyFS)?"webboard":"", (network.status == CONNECTED)?"player":"ap");
    request->send(200, "text/html", netserver.nsBuf);
    return;
  }
  if (strcmp(request->url().c_str(), "/settings.html") == 0 || strcmp(request->url().c_str(), "/update.html") == 0 || strcmp(request->url().c_str(), "/ir.html") == 0){
    //request->send_P(200, "text/html", index_html);
    AsyncWebServerResponse *response = request->beginResponse_P(200, "text/html", index_html);
    response->addHeader("Cache-Control","max-age=31536000");
    request->send(response);
    return;
  }
  if (request->method() == HTTP_GET && request->url() == "/webboard") {
    request->send_P(200, "text/html", emptyfs_html);
    return;
  }
  Serial.print("Not Found: ");
  Serial.println(request->url());
  request->send(404, "text/plain", "Not found");
}

void handleIndex(AsyncWebServerRequest * request) {
  if(config.emptyFS){
    if(request->url()=="/" && request->method() == HTTP_GET ) { request->send_P(200, "text/html", emptyfs_html); return; }
    if(request->url()=="/" && request->method() == HTTP_POST) {
      if(request->arg("ssid")!="" && request->arg("pass")!=""){
        netserver.nsBuf[0]='\0';
        snprintf(netserver.nsBuf, sizeof(netserver.nsBuf), "%s\t%s", request->arg("ssid").c_str(), request->arg("pass").c_str());
        request->redirect("/");
        config.saveWifiFromNextion(netserver.nsBuf);
        return;
      }
      request->redirect("/"); 
      ESP.restart();
      return;
    }
    Serial.print("Not Found: ");
    Serial.println(request->url());
    request->send(404, "text/plain", "Not found");
    return;
  } // end if(config.emptyFS)
#if defined(HTTP_USER) && defined(HTTP_PASS)
  if(network.status == CONNECTED)
    if (!request->authenticate(HTTP_USER, HTTP_PASS)) {
      return request->requestAuthentication();
    }
#endif
  if (strcmp(request->url().c_str(), "/") == 0 && request->params() == 0) {
    if(network.status == CONNECTED) {
      AsyncWebServerResponse *response = request->beginResponse_P(200, "text/html", index_html);
      response->addHeader("Cache-Control","max-age=31536000");
      request->send(response);
      //request->send_P(200, "text/html", index_html); 
    } else request->redirect("/settings.html");
    return;
  }
  if(network.status == CONNECTED){
    int paramsNr = request->params();
    if(paramsNr==1){
      AsyncWebParameter* p = request->getParam(0);
      if(p->name()=="reset" || p->name()=="clearspiffs") request->redirect("/");
      cmd.post(p->name().c_str(), p->value().c_str(), 0);
      request->send(200, "text/plain", "");
      return;
    }
    if (request->hasArg("trebble") && request->hasArg("middle") && request->hasArg("bass")) {
      config.setTone(request->getParam("bass")->value().toInt(), request->getParam("middle")->value().toInt(), request->getParam("trebble")->value().toInt());
      request->send(200, "text/plain", "");
      return;
    }
    if (request->hasArg("sleep")) {
      int sford = request->getParam("sleep")->value().toInt();
      int safterd = request->hasArg("after")?request->getParam("after")->value().toInt():0;
      if(sford > 0 && safterd >= 0){ request->send(200, "text/plain", ""); config.sleepForAfter(sford, safterd); return; }
    }
    request->send(404, "text/plain", "Not found");
    
  }else{
    request->send(404, "text/plain", "Not found");
  }
}
