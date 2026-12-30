#include "options.h"
#include <ESPmDNS.h>
#include "time.h"
#include "rtcsupport.h"
#include "network.h"
#include "display.h"
#include "config.h"
#include "telnet.h"
#include "netserver.h"
#include "player.h"
#include "mqtt.h"
#include "timekeeper.h"
#include "../pluginsManager/pluginsManager.h"
#include "diagnostics.h"

#ifndef WIFI_ATTEMPTS
  #define WIFI_ATTEMPTS  16
#endif

#ifndef SEARCH_WIFI_CORE_ID
  #define SEARCH_WIFI_CORE_ID  0
#endif
MyNetwork network;

// WiFi event callbacks run in the WiFi/event task. Never call WiFi.reconnect(),
// display or player code directly from here: only publish a flag and let the
// main loop handle it with a proper timeout/backoff state machine.
void MyNetwork::WiFiReconnected(WiFiEvent_t event, WiFiEventInfo_t info){
  (void)event;
  (void)info;
  network.gotIpPending = true;
}

void MyNetwork::WiFiLostConnection(WiFiEvent_t event, WiFiEventInfo_t info){
  (void)event;
  (void)info;
  network.lostPending = true;
}

bool MyNetwork::wifiBegin(bool silent){
  uint8_t ls = (config.store.lastSSID == 0 || config.store.lastSSID > config.ssidsCount) ? 0 : config.store.lastSSID - 1;
  uint8_t startedls = ls;
  uint8_t errcnt = 0;
  //WiFi.mode(WIFI_STA);
  while (true) {
    if(!silent){
      Serial.printf("##[BOOT]#\tAttempt to connect to %s\n", config.ssids[ls].ssid);
      Serial.print("##[BOOT]#\t");
      display.putRequest(BOOTSTRING, ls);
    }
    //WiFi.disconnect(true, true); //disconnect & erase internal credentials https://github.com/e2002/yoradio/pull/164/commits/89d8b4450dde99cd7930b84bb14d81dab920b879
    //delay(100);
    WiFi.mode(WIFI_STA);
    WiFi.begin(config.ssids[ls].ssid, config.ssids[ls].password);
    while (WiFi.status() != WL_CONNECTED) {
      if(!silent) Serial.print(".");
      delay(500);
      if(REAL_LEDBUILTIN!=255 && !silent) digitalWrite(REAL_LEDBUILTIN, !digitalRead(REAL_LEDBUILTIN));
      errcnt++;
      if (errcnt > WIFI_ATTEMPTS) {
        errcnt = 0;
        ls++;
        if (ls > config.ssidsCount - 1) ls = 0;
        if(!silent) Serial.println();
        WiFi.mode(WIFI_OFF);
        break;
      }
    }
    if (WiFi.status() != WL_CONNECTED && ls == startedls) {
      return false; break;
    }
    if (WiFi.status() == WL_CONNECTED) {
      config.setLastSSID(ls + 1);
      return true; break;
    }
  }
  return false;
}

static TaskHandle_t _wifiSearchTaskHandle = NULL;

static void searchWiFiTask(void * pvParameters){
  (void)pvParameters;
  diagRegisterTask("searchWiFi");
  for(;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    while(network.status == SDREADY) {
      if(network.wifiBegin(true)) {
        network.status = CONNECTED;
        config.setTimeConf();
        netserver.begin(true);
        telnet.begin(true);
        network.setWifiParams();
        display.putRequest(NEWIP, 0);
        #ifdef MQTT_ROOT_TOPIC
          mqttInit();
        #endif
        if (network_on_connect) network_on_connect();
        pm.on_connect();
        break;
      }
      for(uint8_t i = 0; i < 10 && network.status == SDREADY; i++) {
        vTaskDelay(pdMS_TO_TICKS(1000));
      }
    }
  }
}

static void searchWiFiStart() {
  if(_wifiSearchTaskHandle == NULL) {
    xTaskCreatePinnedToCore(searchWiFiTask, "searchWiFi", 1024 * 4, NULL, 0, &_wifiSearchTaskHandle, SEARCH_WIFI_CORE_ID);
  }
  if(_wifiSearchTaskHandle != NULL) xTaskNotifyGive(_wifiSearchTaskHandle);
}

#ifndef WIFI_RECONNECT_TRY_MS
  #define WIFI_RECONNECT_TRY_MS 8000
#endif
#ifndef WIFI_LINK_LOST_DEBOUNCE_MS
  #define WIFI_LINK_LOST_DEBOUNCE_MS 2000
#endif

void MyNetwork::loop() {
  // Process GOT_IP outside the WiFi event callback.
  if(gotIpPending) {
    gotIpPending = false;
    lostPending = false;
    beginReconnect = false;
    _reconnectAttempts = 0;
    _reconnectAttemptStarted = 0;
    _reconnectNextTry = 0;
    _linkUpSince = 0;
    if(config.getMode() == PM_SDCARD) {
      status = CONNECTED;
      player.lockOutput = false;
      display.putRequest(NEWIP, 0);
      display.putRequest(NEWMODE, PLAYER);
    } else {
      status = CONNECTED;
      player.lockOutput = false;
      display.putRequest(NEWIP, 0);
      display.putRequest(NEWMODE, PLAYER);
      if(lostPlaying) {
        lostPlaying = false;
        player.sendCommand({PR_PLAY, config.lastStation()});
      }
      #ifdef MQTT_ROOT_TOPIC
        connectToMqtt();
      #endif
    }
    config.setTimeConf();
  }

  // Process DISCONNECTED outside the WiFi event callback.
  if(lostPending) {
    lostPending = false;
    if(config.getMode() == PM_SDCARD) {
      if(status == CONNECTED) {
        status = SDREADY;
        display.putRequest(NEWIP, 0);
        searchWiFiStart();
      }
    } else if(status == CONNECTED) {
      uint8_t ls = (config.store.lastSSID == 0 || config.store.lastSSID > config.ssidsCount) ? 0 : config.store.lastSSID - 1;
      if(config.ssidsCount > 0) Serial.printf("Lost connection, reconnecting to %s...\n", config.ssids[ls].ssid);
      lostPlaying = player.isRunning() || player.status() == PLAYING;
      if(lostPlaying) {
        player.lockOutput = true;
        player.sendCommand({PR_STOP, 0});
      }
      status = FAILED;
      beginReconnect = true;
      display.putRequest(NEWMODE, LOST);
      _reconnectAttempts = 0;
      _reconnectAttemptStarted = 0;
      _reconnectNextTry = millis();
      _reconnectSsid = ls;
    }
  }

  static uint32_t lastPoll = 0;
  uint32_t now = millis();
  if(now - lastPoll < 200) return;
  lastPoll = now;

  // Safety net: recover even if a DISCONNECTED event was missed.
  if(status == CONNECTED) {
    if(WiFi.status() != WL_CONNECTED) {
      uint32_t now = millis();
      if(_linkDownSince == 0) _linkDownSince = now;
      else if(now - _linkDownSince >= WIFI_LINK_LOST_DEBOUNCE_MS) lostPending = true;
    } else {
      _linkDownSince = 0;
    }
  } else {
    _linkDownSince = 0;
  }

  if(status != FAILED || !beginReconnect) return;

  // If the link came up but GOT_IP event was missed, synthesize it.
  if(WiFi.status() == WL_CONNECTED) {
    if(WiFi.localIP() != IPAddress((uint32_t)0)) {
      if(_linkUpSince == 0) _linkUpSince = now;
      else if(now - _linkUpSince >= 1000) gotIpPending = true;
    }
    return;
  }
  _linkUpSince = 0;

  if(_reconnectAttemptStarted != 0) {
    if(now - _reconnectAttemptStarted < WIFI_RECONNECT_TRY_MS) return;
    // Current attempt timed out.
    _reconnectAttemptStarted = 0;
    _reconnectAttempts++;
    if((_reconnectAttempts % 5) == 0) {
      // Periodically reinitialize the radio driver for a clean restart.
      WiFi.disconnect(false, false);
      WiFi.mode(WIFI_OFF);
      _reconnectNextTry = now + 1500;
      return;
    }
    if(config.ssidsCount > 0) _reconnectSsid = (_reconnectSsid + 1) % config.ssidsCount;
    _reconnectNextTry = now;
  }

  if(now < _reconnectNextTry) return;
  if(config.ssidsCount == 0) return;
  if(_reconnectSsid >= config.ssidsCount) _reconnectSsid = 0;
  WiFi.disconnect(false, false);
  WiFi.mode(WIFI_STA);
  WiFi.begin(config.ssids[_reconnectSsid].ssid, config.ssids[_reconnectSsid].password);
  _reconnectAttemptStarted = now;
  _reconnectNextTry = now + WIFI_RECONNECT_TRY_MS;
}

#define DBGAP false

void MyNetwork::begin() {
  BOOTLOG("network.begin");
  config.initNetwork();
  if (config.ssidsCount == 0 || DBGAP) {
    raiseSoftAP();
    return;
  }
  if(config.getMode()!=PM_SDCARD){
    if(!wifiBegin()){
      raiseSoftAP();
      Serial.println("##[BOOT]#\tdone");
      return;
    }
    Serial.println(".");
    status = CONNECTED;
    config.setTimeConf();
    setWifiParams();
    #ifdef MQTT_ROOT_TOPIC
      mqttInit();
    #endif
  }else{
    status = SDREADY;
    searchWiFiStart();
  }
  
  Serial.println("##[BOOT]#\tdone");
  if(REAL_LEDBUILTIN!=255) digitalWrite(REAL_LEDBUILTIN, LOW);
  
#if RTCSUPPORTED
  if(config.isRTCFound()){
    rtc.getTime(&network.timeinfo);
    mktime(&network.timeinfo);
    display.putRequest(CLOCK);
  }
#endif
  if (network_on_connect) network_on_connect();
  pm.on_connect();
}

void MyNetwork::setWifiParams(){
  WiFi.setSleep(false);
  WiFi.onEvent(WiFiReconnected, WiFiEvent_t::ARDUINO_EVENT_WIFI_STA_GOT_IP);
  WiFi.onEvent(WiFiLostConnection, WiFiEvent_t::ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
  //config.setTimeConf(); //??
  if(strlen(config.store.mdnsname)>0)
    MDNS.begin(config.store.mdnsname);
}

void MyNetwork::requestTimeSync(bool withTelnetOutput, uint8_t clientId) {
  if (withTelnetOutput) {
    char timeStringBuff[50];
    strftime(timeStringBuff, sizeof(timeStringBuff), "%Y-%m-%dT%H:%M:%S", &timeinfo);
    if (config.store.tzHour < 0) {
      telnet.printf(clientId, "##SYS.DATE#: %s%03d:%02d\n> ", timeStringBuff, config.store.tzHour, config.store.tzMin);
    } else {
      telnet.printf(clientId, "##SYS.DATE#: %s+%02d:%02d\n> ", timeStringBuff, config.store.tzHour, config.store.tzMin);
    }
  }
}

void rebootTime() {
  ESP.restart();
}

void MyNetwork::raiseSoftAP() {
  WiFi.mode(WIFI_AP);
  WiFi.softAP(apSsid, apPassword);
  Serial.println("##[BOOT]#");
  BOOTLOG("************************************************");
  BOOTLOG("Running in AP mode");
  BOOTLOG("Connect to AP %s with password %s", apSsid, apPassword);
  BOOTLOG("and go to http:/192.168.4.1/ to configure");
  BOOTLOG("************************************************");
  status = SOFT_AP;
  if(config.store.softapdelay>0)
    timekeeper.waitAndDo(config.store.softapdelay*60, rebootTime);
}

void MyNetwork::requestWeatherSync(){
  display.putRequest(NEWWEATHER);
}
