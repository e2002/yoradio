#ifndef network_h
#define network_h
#include <WiFi.h>

enum n_Status_e { CONNECTED, SOFT_AP, FAILED, SDREADY };

class MyNetwork {
  public:
    n_Status_e status;
    struct tm timeinfo;
    volatile bool lostPlaying = false, beginReconnect = false;
    volatile bool gotIpPending = false, lostPending = false;
  public:
    MyNetwork() {};
    void begin();
    void loop();
    void requestTimeSync(bool withTelnetOutput=false, uint8_t clientId=0);
    void requestWeatherSync();
    void setWifiParams();
    bool wifiBegin(bool silent=false);
  private:
    uint32_t _reconnectAttemptStarted = 0;
    uint32_t _reconnectNextTry = 0;
    uint32_t _linkDownSince = 0;
    uint32_t _linkUpSince = 0;
    uint8_t _reconnectAttempts = 0;
    uint8_t _reconnectSsid = 0;
    void raiseSoftAP();
    static void WiFiLostConnection(WiFiEvent_t event, WiFiEventInfo_t info);
    static void WiFiReconnected(WiFiEvent_t event, WiFiEventInfo_t info);
};

extern MyNetwork network;

void rebootTime();
extern __attribute__((weak)) void network_on_connect();

#endif
