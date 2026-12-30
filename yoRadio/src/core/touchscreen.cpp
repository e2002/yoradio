#include "options.h"
#if (TS_MODEL!=TS_MODEL_UNDEFINED) && (DSP_MODEL!=DSP_DUMMY)
#include "Arduino.h"
#include "touchscreen.h"
#include "config.h"
#include "controls.h"
#include "display.h"
#include "player.h"

#ifndef TS_X_MIN
  #define TS_X_MIN              400
#endif
#ifndef TS_X_MAX
  #define TS_X_MAX              3800
#endif
#ifndef TS_Y_MIN
  #define TS_Y_MIN              260
#endif
#ifndef TS_Y_MAX
  #define TS_Y_MAX              3800
#endif

#if TS_MODEL==TS_MODEL_XPT2046
  #ifdef TS_SPIPINS
    SPIClass  TSSPI(HSPI);
  #endif
  #include <XPT2046_Touchscreen.h>
  XPT2046_Touchscreen ts(TS_CS);
  typedef TS_Point TSPoint;
#elif TS_MODEL==TS_MODEL_GT911
  #include "../GT911_Touchscreen/TAMC_GT911.h"
  TAMC_GT911 ts = TAMC_GT911(TS_SDA, TS_SCL, TS_INT, TS_RST, 0, 0);
  typedef TP_Point TSPoint;
#endif

void TouchScreen::init(uint16_t w, uint16_t h){
  
#if TS_MODEL==TS_MODEL_XPT2046
  #ifdef TS_SPIPINS
    TSSPI.begin(TS_SPIPINS);
    ts.begin(TSSPI);
  #else
    #if TS_HSPI
      ts.begin(SPI2);
    #else
      ts.begin();
    #endif
  #endif
  ts.setRotation(config.store.fliptouch?3:1);
#endif
#if TS_MODEL==TS_MODEL_GT911
  ts.begin();
  #ifdef TS_ROTATE_90
    ts.setRotation(config.store.fliptouch?3:1);
  #else
    ts.setRotation(config.store.fliptouch?0:2);
  #endif
#endif
  _width  = w;
  _height = h;
#if TS_MODEL==TS_MODEL_GT911
  ts.setResolution(_width, _height);
#endif
}

enum touchZone_e : uint8_t {
  TZ_NONE = 0,
  TZ_PLAYLIST, TZ_PREV, TZ_PLAYSTOP, TZ_NEXT, TZ_VOLDOWN, TZ_VOLUP,
  TZ_CANCEL, TZ_UP, TZ_SELECT, TZ_DOWN
};

static touchZone_e playerZone(uint16_t x, uint16_t y, uint16_t W, uint16_t H) {
  // Boundaries follow touchzone.png (normalized for 320x240 and other screens).
  uint16_t yTop = (uint16_t)((uint32_t)H * 36 / 100);
  uint16_t yBottom = (uint16_t)((uint32_t)H * 74 / 100);
  if(y < yTop) return TZ_PLAYLIST;
  if(y < yBottom) {
    uint16_t xPrev = (uint16_t)((uint32_t)W * 29 / 100);
    uint16_t xNext = (uint16_t)((uint32_t)W * 75 / 100);
    if(x < xPrev) return TZ_PREV;
    if(x < xNext) return TZ_PLAYSTOP;
    return TZ_NEXT;
  }
  uint16_t xVol = (uint16_t)((uint32_t)W * 52 / 100);
  return (x < xVol) ? TZ_VOLDOWN : TZ_VOLUP;
}

static touchZone_e playlistZone(uint16_t x, uint16_t y, uint16_t W, uint16_t H) {
  // Boundaries follow touchzone_playlist.png.
  uint16_t xCancel = (uint16_t)((uint32_t)W * 65 / 100);
  if(x < xCancel) return TZ_CANCEL;
  uint16_t yUp = (uint16_t)((uint32_t)H * 35 / 100);
  uint16_t yDown = (uint16_t)((uint32_t)H * 69 / 100);
  if(y < yUp) return TZ_UP;
  if(y < yDown) return TZ_SELECT;
  return TZ_DOWN;
}

void TouchScreen::_handleTap(uint16_t x, uint16_t y) {
  displayMode_e mode = display.mode();
  if(mode == PLAYER) {
    switch(playerZone(x, y, _width, _height)) {
      case TZ_PLAYLIST: display.putRequest(NEWMODE, STATIONS); break;
      case TZ_PREV:     player.prev(); break;
      case TZ_PLAYSTOP: player.toggle(); break;
      case TZ_NEXT:     player.next(); break;
      case TZ_VOLDOWN:  player.stepVol(false); break;
      case TZ_VOLUP:    player.stepVol(true); break;
      default: break;
    }
    return;
  }
  if(mode == STATIONS) {
    switch(playlistZone(x, y, _width, _height)) {
      case TZ_CANCEL: display.putRequest(NEWMODE, PLAYER); break;
      case TZ_UP:     controlsEvent(false); break;
      case TZ_SELECT: display.putRequest(NEWMODE, PLAYER);
                      display.putRequest(CLOSEPLAYLIST, display.currentPlItem); break;
      case TZ_DOWN:   controlsEvent(true); break;
      default: break;
    }
    return;
  }
  onBtnClick(EVT_BTNCENTER);
}

void TouchScreen::flip(){
#if TS_MODEL==TS_MODEL_XPT2046
  ts.setRotation(config.store.fliptouch?3:1);
#endif
#if TS_MODEL==TS_MODEL_GT911
  #ifdef TS_ROTATE_90
    ts.setRotation(config.store.fliptouch?3:1);
  #else
    ts.setRotation(config.store.fliptouch?0:2);
  #endif
#endif
}

void TouchScreen::loop(){
  if (!_checklpdelay(20, _touchdelay)) return;
#if TS_MODEL==TS_MODEL_GT911
  ts.read();
#endif
  bool istouched = _istouched();
  if(istouched) {
    if(!_wasTouched) {
      uint16_t touchX = 0, touchY = 0;
    #if TS_MODEL==TS_MODEL_XPT2046
      TSPoint p = ts.getPoint();
      long mx = map(p.x, TS_X_MIN, TS_X_MAX, 0, _width);
      long my = map(p.y, TS_Y_MIN, TS_Y_MAX, 0, _height);
      if(mx < 0) mx = 0;
      if(my < 0) my = 0;
      if(mx >= _width) mx = _width - 1;
      if(my >= _height) my = _height - 1;
      touchX = (uint16_t)mx;
      touchY = (uint16_t)my;
    #elif TS_MODEL==TS_MODEL_GT911
      TSPoint p = ts.points[0];
      touchX = (p.x >= _width) ? (uint16_t)(_width - 1) : (uint16_t)p.x;
      touchY = (p.y >= _height) ? (uint16_t)(_height - 1) : (uint16_t)p.y;
    #endif
      _downX = touchX;
      _downY = touchY;
      _downMs = millis();
      if(config.store.dbgtouch) Serial.printf("Touch down: x=%u y=%u mode=%d\n", touchX, touchY, (int)display.mode());
    }
  } else {
    if(_wasTouched) {
      uint32_t pressTicks = millis() - _downMs;
      if(pressTicks < (uint32_t)BTN_PRESS_TICKS * 2) {
        if(pressTicks >= 20) _handleTap(_downX, _downY);
      } else {
        display.putRequest(NEWMODE, display.mode() == PLAYER ? STATIONS : PLAYER);
      }
      if(config.store.dbgtouch) Serial.printf("Touch up: %ums\n", (unsigned)pressTicks);
    }
  }
  _wasTouched = istouched;
}

bool TouchScreen::_checklpdelay(int m, uint32_t &tstamp) {
  if (millis() - tstamp > m) {
    tstamp = millis();
    return true;
  } else {
    return false;
  }
}

bool TouchScreen::_istouched(){
#if TS_MODEL==TS_MODEL_XPT2046
  return ts.touched();
#elif TS_MODEL==TS_MODEL_GT911
  return ts.isTouched;
#endif
}

#endif  // TS_MODEL!=TS_MODEL_UNDEFINED
