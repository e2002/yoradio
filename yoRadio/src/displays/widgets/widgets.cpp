#include "../../core/options.h"
#if DSP_MODEL!=DSP_DUMMY
#include "../dspcore.h"
#include "Arduino.h"
#include "widgets.h"
#include "../../core/player.h"    //  for VU widget
#include "../../core/network.h"   //  for Clock widget
#include "../../core/config.h"
#include "../tools/l10n.h"
#include "../tools/psframebuffer.h"

/************************
      FILL WIDGET
 ************************/
void FillWidget::init(FillConfig conf, uint16_t bgcolor){
  Widget::init(conf.widget, bgcolor, bgcolor);
  _width = conf.width;
  _height = conf.height;
  
}

void FillWidget::_draw(){
  if(!_active) return;
  dsp.fillRect(_config.left, _config.top, _width, _height, _bgcolor);
}

void FillWidget::setHeight(uint16_t newHeight){
  _height = newHeight;
  //_draw();
}
/************************
      TEXT WIDGET
 ************************/
TextWidget::~TextWidget() {
  free(_text);
  free(_oldtext);
}

void TextWidget::_charSize(uint8_t textsize, uint8_t& width, uint16_t& height){
#ifndef DSP_LCD
  width = textsize * CHARWIDTH;
  height = textsize * CHARHEIGHT;
#else
  width = 1;
  height = 1;
#endif
}

void TextWidget::init(WidgetConfig wconf, uint16_t buffsize, bool uppercase, uint16_t fgcolor, uint16_t bgcolor) {
  Widget::init(wconf, fgcolor, bgcolor);
  _buffsize = buffsize;
  _text = (char *) malloc(sizeof(char) * _buffsize);
  memset(_text, 0, _buffsize);
  _oldtext = (char *) malloc(sizeof(char) * _buffsize);
  memset(_oldtext, 0, _buffsize);
  _charSize(_config.textsize, _charWidth, _textheight);
  _textwidth = _oldtextwidth = _oldleft = 0;
  _uppercase = uppercase;
}

void TextWidget::setText(const char* txt) {
  strlcpy(_text, utf8Rus(txt, _uppercase), _buffsize);
  _textwidth = strlen(_text) * _charWidth;
  if (strcmp(_oldtext, _text) == 0) return;
  if (_active) dsp.fillRect(_oldleft == 0 ? _realLeft() : min(_oldleft, _realLeft()),  _config.top, max(_oldtextwidth, _textwidth), _textheight, _bgcolor);
  _oldtextwidth = _textwidth;
  _oldleft = _realLeft();
  if (_active) _draw();
}

void TextWidget::setText(int val, const char *format){
  char buf[_buffsize];
  snprintf(buf, _buffsize, format, val);
  setText(buf);
}

void TextWidget::setText(const char* txt, const char *format){
  char buf[_buffsize];
  snprintf(buf, _buffsize, format, txt);
  setText(buf);
}

uint16_t TextWidget::_realLeft(bool w_fb) {
  uint16_t realwidth = (_width>0 && w_fb)?_width:dsp.width();
  switch (_config.align) {
    case WA_CENTER: return (realwidth - _textwidth) / 2; break;
    case WA_RIGHT: return (realwidth - _textwidth - (!w_fb?_config.left:0)); break;
    default: return !w_fb?_config.left:0; break;
  }
}

void TextWidget::_draw() {
  if(!_active) return;
  dsp.setTextColor(_fgcolor, _bgcolor);
  dsp.setCursor(_realLeft(), _config.top);
  dsp.setFont();
  dsp.setTextSize(_config.textsize);
  dsp.print(_text);
  strlcpy(_oldtext, _text, _buffsize);
}

/************************
      SCROLL WIDGET
 ************************/
ScrollWidget::ScrollWidget(const char* separator, ScrollConfig conf, uint16_t fgcolor, uint16_t bgcolor) {
  init(separator, conf, fgcolor, bgcolor);
}

ScrollWidget::~ScrollWidget() {
  delete _fb;
  free(_sep);
  free(_window);
}

void ScrollWidget::init(const char* separator, ScrollConfig conf, uint16_t fgcolor, uint16_t bgcolor) {
  TextWidget::init(conf.widget, conf.buffsize, conf.uppercase, fgcolor, bgcolor);
  _sep = (char *) malloc(sizeof(char) * 4);
  memset(_sep, 0, 4);
  snprintf(_sep, 4, " %.*s ", 1, separator);
  _x = conf.widget.left;
  _startscrolldelay = conf.startscrolldelay;
  _scrolldelta = conf.scrolldelta;
  _scrolltime = conf.scrolltime;
  _charSize(_config.textsize, _charWidth, _textheight);
  _sepwidth = strlen(_sep) * _charWidth;
  _width = conf.width;
  _backMove.width = _width;
  _window = (char *) malloc(sizeof(char) * (MAX_WIDTH / _charWidth + 1));
  memset(_window, 0, (MAX_WIDTH / _charWidth + 1));  // +1?
  _doscroll = false;
  #ifdef PSFBUFFER
  _fb = new psFrameBuffer(dsp.width(), dsp.height());
  uint16_t _rl = (_config.align==WA_CENTER)?(dsp.width()-_width)/2:_config.left;
  _fb->begin(&dsp, _rl, _config.top, _width, _textheight, _bgcolor);
  #endif
}

void ScrollWidget::_setTextParams() {
  if (_config.textsize == 0) return;
  if(_fb->ready()){
  #ifdef PSFBUFFER
    _fb->setTextSize(_config.textsize);
    _fb->setTextColor(_fgcolor, _bgcolor);
  #endif
  }else{
    dsp.setTextSize(_config.textsize);
    dsp.setTextColor(_fgcolor, _bgcolor);
  }
}

bool ScrollWidget::_checkIsScrollNeeded() {
  return _textwidth > _width;
}

void ScrollWidget::setText(const char* txt) {
  strlcpy(_text, utf8Rus(txt, _uppercase), _buffsize - 1);
  if (strcmp(_oldtext, _text) == 0) return;
  _textwidth = strlen(_text) * _charWidth;
  _x = _fb->ready()?0:_config.left;
  _doscroll = _checkIsScrollNeeded();
  if (dsp.getScrollId() == this) dsp.setScrollId(NULL);
  _scrolldelay = millis();
  if (_active) {
    _setTextParams();
    if (_doscroll) {
      if(_fb->ready()){
      #ifdef PSFBUFFER
        _fb->fillRect(0, 0, _width, _textheight, _bgcolor);
        _fb->setCursor(0, 0);
        snprintf(_window, _width / _charWidth + 1, "%s", _text); //TODO
        _fb->print(_window);
        _fb->display();
      #endif
      } else {
        dsp.fillRect(_config.left,  _config.top, _width, _textheight, _bgcolor);
        dsp.setCursor(_config.left, _config.top);
        snprintf(_window, _width / _charWidth + 1, "%s", _text); //TODO
        dsp.setClipping({_config.left, _config.top, _width, _textheight});
        dsp.print(_window);
        dsp.clearClipping();
      }
    } else {
      if(_fb->ready()){
      #ifdef PSFBUFFER
        _fb->fillRect(0, 0, _width, _textheight, _bgcolor);
        _fb->setCursor(_realLeft(true), 0);
        _fb->print(_text);
        _fb->display();
      #endif
      } else {
        dsp.fillRect(_config.left, _config.top, _width, _textheight, _bgcolor);
        dsp.setCursor(_realLeft(), _config.top);
        //dsp.setClipping({_config.left, _config.top, _width, _textheight});
        dsp.print(_text);
        //dsp.clearClipping();
      }
    }
    strlcpy(_oldtext, _text, _buffsize);
  }
}

void ScrollWidget::setText(const char* txt, const char *format){
  char buf[_buffsize];
  snprintf(buf, _buffsize, format, txt);
  setText(buf);
}

void ScrollWidget::loop() {
  if(_locked) return;
  if (!_doscroll || _config.textsize == 0 || (dsp.getScrollId() != NULL && dsp.getScrollId() != this)) return;
  uint16_t fbl = _fb->ready()?0:_config.left;
  if (_checkDelay(_x == fbl ? _startscrolldelay : _scrolltime, _scrolldelay)) {
    _calcX();
    if (_active) _draw();
  }
}

void ScrollWidget::_clear(){
  if(_fb->ready()){
    #ifdef PSFBUFFER
    _fb->fillRect(0, 0, _width, _textheight, _bgcolor);
    _fb->display();
    #endif
  } else {
    dsp.fillRect(_config.left, _config.top, _width, _textheight, _bgcolor);
  }
}

void ScrollWidget::_draw() {
  if(!_active || _locked) return;
  _setTextParams();
  if (_doscroll) {
    uint16_t fbl = _fb->ready()?0:_config.left;
    uint16_t _newx = fbl - _x;
    const char* _cursor = _text + _newx / _charWidth;
    uint16_t hiddenChars = _cursor - _text;
    uint8_t addChars = _fb->ready()?2:1;
    if (hiddenChars < strlen(_text)) {
    //TODO
    #pragma GCC diagnostic push
    #pragma GCC diagnostic ignored "-Wformat-truncation="
      snprintf(_window, _width / _charWidth + addChars, "%s%s%s", _cursor, _sep, _text);
    #pragma GCC diagnostic pop
    } else {
      const char* _scursor = _sep + (_cursor - (_text + strlen(_text)));
      snprintf(_window, _width / _charWidth + addChars, "%s%s", _scursor, _text);
    }
    if(_fb->ready()){
    #ifdef PSFBUFFER
      _fb->fillRect(0, 0, _width, _textheight, _bgcolor);
      _fb->setCursor(_x + hiddenChars * _charWidth, 0);
      _fb->print(_window);
      _fb->display();
    #endif
    } else {
      dsp.setCursor(_x + hiddenChars * _charWidth, _config.top);
      dsp.setClipping({_config.left, _config.top, _width, _textheight});
      dsp.print(_window);
      #ifndef DSP_LCD
        dsp.print(" ");
      #endif
      dsp.clearClipping();
    }
  } else {
    if(_fb->ready()){
    #ifdef PSFBUFFER
      _fb->fillRect(0, 0, _width, _textheight, _bgcolor);
      _fb->setCursor(_realLeft(true), 0);
      _fb->print(_text);
      _fb->display();
    #endif
    } else {
      dsp.fillRect(_config.left, _config.top, _width, _textheight, _bgcolor);
      dsp.setCursor(_realLeft(), _config.top);
      dsp.setClipping({_realLeft(), _config.top, _width, _textheight});
      dsp.print(_text);
      dsp.clearClipping();
    }
  }
}

void ScrollWidget::_calcX() {
  if (!_doscroll || _config.textsize == 0) return;
  _x -= _scrolldelta;
  uint16_t fbl = _fb->ready()?0:_config.left;
  if (-_x > _textwidth + _sepwidth - fbl) {
    _x = fbl;
    dsp.setScrollId(NULL);
  } else {
    dsp.setScrollId(this);
  }
}

bool ScrollWidget::_checkDelay(int m, uint32_t &tstamp) {
  if (millis() - tstamp > m) {
    tstamp = millis();
    return true;
  } else {
    return false;
  }
}

void ScrollWidget::_reset(){
  dsp.setScrollId(NULL);
  _x = _fb->ready()?0:_config.left;
  _scrolldelay = millis();
  _doscroll = _checkIsScrollNeeded();
  #ifdef PSFBUFFER
  _fb->freeBuffer();
  uint16_t _rl = (_config.align==WA_CENTER)?(dsp.width()-_width)/2:_config.left;
  _fb->begin(&dsp, _rl, _config.top, _width, _textheight, _bgcolor);
  #endif
}

/************************
      SLIDER WIDGET
 ************************/
void SliderWidget::init(FillConfig conf, uint16_t fgcolor, uint16_t bgcolor, uint32_t maxval, uint16_t oucolor) {
  Widget::init(conf.widget, fgcolor, bgcolor);
  _width = conf.width; _height = conf.height; _outlined = conf.outlined; _oucolor = oucolor, _max = maxval;
  _oldvalwidth = _value = 0;
}

void SliderWidget::setValue(uint32_t val) {
  _value = val;
  if (_active && !_locked) _drawslider();

}

void SliderWidget::_drawslider() {
  uint16_t valwidth = map(_value, 0, _max, 0, _width - _outlined * 2);
  if (_oldvalwidth == valwidth) return;
  dsp.fillRect(_config.left + _outlined + min(valwidth, _oldvalwidth), _config.top + _outlined, abs(_oldvalwidth - valwidth), _height - _outlined * 2, _oldvalwidth > valwidth ? _bgcolor : _fgcolor);
  _oldvalwidth = valwidth;
}

void SliderWidget::_draw() {
  if(_locked) return;
  _clear();
  if(!_active) return;
  if (_outlined) dsp.drawRect(_config.left, _config.top, _width, _height, _oucolor);
  uint16_t valwidth = map(_value, 0, _max, 0, _width - _outlined * 2);
  dsp.fillRect(_config.left + _outlined, _config.top + _outlined, valwidth, _height - _outlined * 2, _fgcolor);
}

void SliderWidget::_clear() {
//  _oldvalwidth = 0;
  dsp.fillRect(_config.left, _config.top, _width, _height, _bgcolor);
}
void SliderWidget::_reset() {
  _oldvalwidth = 0;
}
/************************
      VU WIDGET
 ************************/
#if !defined(DSP_LCD) && !defined(DSP_OLED)
VuWidget::~VuWidget() {
  delete _canvas;
  _canvas = nullptr;
}

void VuWidget::init(WidgetConfig wconf, VUBandsConfig bands, uint16_t vumaxcolor, uint16_t vumincolor, uint16_t bgcolor) {
  Widget::init(wconf, bgcolor, bgcolor);
  _vumaxcolor = vumaxcolor;
  _vumincolor = vumincolor;
  _bands = bands;
  _measL = 0;
  _measR = 0;
  _lastUpdate = 0;
  _drawn = false;
  _canvas = nullptr;
  // The default (vertical) layout is drawn directly on the display.
  // The canvas is allocated only when the horizontal layout needs a framebuffer.
  if(_config.align) {
    _canvas = new Canvas(_bands.width * 2 + _bands.space, _bands.height);
  }
}

void VuWidget::_drawVerticalChannel(uint16_t x, uint16_t oldMeas, uint16_t newMeas,
                                    uint16_t dimension, bool force) {
  if(dimension == 0 || _bands.perheight == 0) return;
  uint16_t step = dimension / _bands.perheight;
  if(step == 0) return;
  uint16_t barH = step > _bands.vspace ? step - _bands.vspace : 1;
  uint16_t maxColorEnd = (_bands.height / _bands.perheight) * 3;

  auto drawBands = [&](uint16_t fromY, uint16_t toY) {
    for(uint16_t by = 0; by < dimension; by += step) {
      uint16_t byEnd = by + barH;
      if(byEnd > dimension) byEnd = dimension;
      uint16_t y0 = by > fromY ? by : fromY;
      uint16_t y1 = byEnd < toY ? byEnd : toY;
      if(y0 < y1) {
        uint16_t color = (by < maxColorEnd) ? _vumaxcolor : _vumincolor;
        dsp.fillRect(x, _config.top + y0, _bands.width, y1 - y0, color);
      }
    }
  };

  if(force) {
    dsp.fillRect(x, _config.top, _bands.width, dimension, _bgcolor);
    drawBands(0, dimension);
    uint16_t cut = newMeas > dimension ? dimension : newMeas;
    if(cut) dsp.fillRect(x, _config.top, _bands.width, cut, _bgcolor);
    return;
  }
  if(newMeas == oldMeas) return;
  uint16_t top = min(oldMeas, newMeas);
  uint16_t bottom = max(oldMeas, newMeas);
  if(top >= dimension) return;
  if(bottom > dimension) bottom = dimension;
  if(top >= bottom) return;
  dsp.fillRect(x, _config.top + top, _bands.width, bottom - top, _bgcolor);
  if(newMeas < oldMeas) drawBands(top, bottom);
}

void VuWidget::_drawCanvas(){
  if(!_canvas) return;
  uint16_t totalWidth = _bands.width * 2 + _bands.space;
  uint16_t dimension = _bands.width;
  if(dimension == 0 || _bands.perheight == 0) return;
  uint16_t step = dimension / _bands.perheight;
  if(step == 0) return;
  uint16_t h = step > _bands.vspace ? step - _bands.vspace : 1;
  uint16_t bandColor;
  _canvas->fillRect(0, 0, totalWidth, _bands.height, _bgcolor);
  for(uint16_t i = 0; i < dimension; i += step) {
    #ifndef BOOMBOX_STYLE
      bandColor = (i > _bands.width - (_bands.width / _bands.perheight) * 4) ? _vumaxcolor : _vumincolor;
      _canvas->fillRect(i, 0, h, _bands.height, bandColor);
      _canvas->fillRect(i + _bands.width + _bands.space, 0, h, _bands.height, bandColor);
    #else
      bandColor = (i > (_bands.width / _bands.perheight)) ? _vumincolor : _vumaxcolor;
      _canvas->fillRect(i, 0, h, _bands.height, bandColor);
      bandColor = (i > _bands.width - (_bands.width / _bands.perheight) * 3) ? _vumaxcolor : _vumincolor;
      _canvas->fillRect(i + _bands.width + _bands.space, 0, h, _bands.height, bandColor);
    #endif
  }
  uint16_t clearL = min(_measL, (uint16_t)_bands.width);
  uint16_t clearR = min(_measR, (uint16_t)_bands.width);
  #ifndef BOOMBOX_STYLE
    _canvas->fillRect(_bands.width - clearL, 0, clearL, _bands.height, _bgcolor);
    _canvas->fillRect(_bands.width * 2 + _bands.space - clearR, 0, clearR, _bands.height, _bgcolor);
    dsp.drawRGBBitmap(_config.left, _config.top, _canvas->getBuffer(), totalWidth, _bands.height);
  #else
    _canvas->fillRect(0, 0, clearL, _bands.height, _bgcolor);
    _canvas->fillRect(_bands.width * 2 + _bands.space - clearR, 0, clearR, _bands.height, _bgcolor);
    dsp.startWrite();
    dsp.setAddrWindow(_config.left, _config.top, totalWidth, _bands.height);
    dsp.writePixels((uint16_t*)_canvas->getBuffer(), totalWidth * _bands.height);
    dsp.endWrite();
  #endif
}

void VuWidget::_draw(){
  if(!_active || _locked) return;
  uint32_t now = millis();
  uint32_t elapsed = _lastUpdate ? (now - _lastUpdate) : VU_REFRESH_INTERVAL_MS;
  if(elapsed > 200) elapsed = 200;
  _lastUpdate = now;
  if(_bands.perheight == 0) return;

  uint16_t dimension = _config.align ? _bands.width : _bands.height;
  if(dimension == 0) return;
  // Time-based ballistics: fast attack, slower release.
  // Keeps configured fadespeed (px/10 ms) semantics independent of FPS.
  uint32_t baseStep = (uint32_t)_bands.fadespeed * elapsed;
  uint16_t attackStep = (baseStep + VU_ATTACK_DIV - 1) / VU_ATTACK_DIV;
  uint16_t releaseStep = (baseStep + VU_RELEASE_DIV - 1) / VU_RELEASE_DIV;
  if(attackStep == 0 && _bands.fadespeed > 0) attackStep = 1;
  if(releaseStep == 0 && _bands.fadespeed > 0) releaseStep = 1;
  bool played = player.isRunning();
  uint16_t vulevel = played ? player.get_VUlevel(dimension) : 0;

  uint8_t L = (vulevel >> 8) & 0xFF;
  uint8_t R = vulevel & 0xFF;

  uint16_t prevL = _measL;
  uint16_t prevR = _measR;
  bool hadDrawn = _drawn;

  if(!hadDrawn){
    if(played) {
      _measL = L;
      _measR = R;
    } else {
      _measL = dimension;
      _measR = dimension;
    }
  } else if(played){
    if(L > _measL) {
      _measL = min<uint16_t>(L, _measL + releaseStep);
    } else if(L < _measL) {
      _measL = (_measL - L > attackStep) ? (_measL - attackStep) : L;
    }
    if(R > _measR) {
      _measR = min<uint16_t>(R, _measR + releaseStep);
    } else if(R < _measR) {
      _measR = (_measR - R > attackStep) ? (_measR - attackStep) : R;
    }
  }else{
    if(_measL < dimension) _measL = min<uint16_t>(dimension, _measL + releaseStep);
    if(_measR < dimension) _measR = min<uint16_t>(dimension, _measR + releaseStep);
  }
  if(_measL > dimension) _measL = dimension;
  if(_measR > dimension) _measR = dimension;

  // Nothing changed visually: do not touch the display/SPI at all.
  if(hadDrawn && _measL == prevL && _measR == prevR) return;

  if(_config.align) {
    _drawCanvas();
  } else {
    uint16_t totalWidth = _bands.width * 2 + _bands.space;
    if(!hadDrawn) {
      dsp.fillRect(_config.left, _config.top, totalWidth, _bands.height, _bgcolor);
    }
    if(!hadDrawn || _measL != prevL) {
      _drawVerticalChannel(_config.left, prevL, _measL, dimension, !hadDrawn);
    }
    if(!hadDrawn || _measR != prevR) {
      _drawVerticalChannel(_config.left + _bands.width + _bands.space, prevR, _measR, dimension, !hadDrawn);
    }
  }
  _drawn = true;
}

void VuWidget::loop(){
  if(!_active || _locked) return;
  if(millis() - _lastUpdate < VU_REFRESH_INTERVAL_MS) return;
  _draw();
}

void VuWidget::_clear(){
  dsp.fillRect(_config.left, _config.top, _bands.width * 2 + _bands.space, _bands.height, _bgcolor);
  _drawn = false;
}

void VuWidget::_reset(){
  _drawn = false;
}
#else // DSP_LCD
VuWidget::~VuWidget() { }
void VuWidget::init(WidgetConfig wconf, VUBandsConfig bands, uint16_t vumaxcolor, uint16_t vumincolor, uint16_t bgcolor) {
  Widget::init(wconf, bgcolor, bgcolor);
}
void VuWidget::_draw(){ }
void VuWidget::loop(){ }
void VuWidget::_clear(){ }
void VuWidget::_reset(){ }
#endif

/************************
      NUM & CLOCK
 ************************/
#if !defined(DSP_LCD)
  #if TIME_SIZE<19 //19->NOKIA
  const GFXfont* Clock_GFXfontPtr = nullptr;
  #define CLOCKFONT5x7
  #else
  const GFXfont* Clock_GFXfontPtr = &Clock_GFXfont;
  #endif
#endif //!defined(DSP_LCD)

#if !defined(CLOCKFONT5x7) && !defined(DSP_LCD)
  inline GFXglyph *pgm_read_glyph_ptr(const GFXfont *gfxFont, uint8_t c) {
    return gfxFont->glyph + c;
  }
  uint8_t _charWidth(unsigned char c){
    GFXglyph *glyph = pgm_read_glyph_ptr(&Clock_GFXfont, c - 0x20);
    return pgm_read_byte(&glyph->xAdvance);
  }
  uint16_t _textHeight(){
    GFXglyph *glyph = pgm_read_glyph_ptr(&Clock_GFXfont, '8' - 0x20);
    return pgm_read_byte(&glyph->height);
  }
#else //!defined(CLOCKFONT5x7) && !defined(DSP_LCD)
  uint8_t _charWidth(unsigned char c){
  #ifndef DSP_LCD
    return CHARWIDTH * TIME_SIZE;
  #else
    return 1;
  #endif
  }
  uint16_t _textHeight(){
    return CHARHEIGHT * TIME_SIZE;
  }
#endif
uint16_t _textWidth(const char *txt){
  uint16_t w = 0, l=strlen(txt);
  for(uint16_t c=0;c<l;c++) w+=_charWidth(txt[c]);
//  #if DSP_MODEL==DSP_ILI9225
//  return w+l;
//  #else
  return w;
//  #endif
}

/************************
      NUM WIDGET
 ************************/
void NumWidget::init(WidgetConfig wconf, uint16_t buffsize, bool uppercase, uint16_t fgcolor, uint16_t bgcolor) {
  Widget::init(wconf, fgcolor, bgcolor);
  _buffsize = buffsize;
  _text = (char *) malloc(sizeof(char) * _buffsize);
  memset(_text, 0, _buffsize);
  _oldtext = (char *) malloc(sizeof(char) * _buffsize);
  memset(_oldtext, 0, _buffsize);
  _textwidth = _oldtextwidth = _oldleft = 0;
  _uppercase = uppercase;
  _textheight = TIME_SIZE/*wconf.textsize*/;
}

void NumWidget::setText(const char* txt) {
  strlcpy(_text, txt, _buffsize);
  _getBounds();
  if (strcmp(_oldtext, _text) == 0) return;
  uint16_t realth = _textheight;
#if defined(DSP_OLED) && DSP_MODEL!=DSP_SSD1322
  if(Clock_GFXfontPtr==nullptr) realth = _textheight * 8; //CHARHEIGHT
#endif
  if (_active)
  #ifndef CLOCKFONT5x7
    dsp.fillRect(_oldleft == 0 ? _realLeft() : min(_oldleft, _realLeft()),  _config.top-_textheight+1, max(_oldtextwidth, _textwidth), realth, _bgcolor);
  #else
    dsp.fillRect(_oldleft == 0 ? _realLeft() : min(_oldleft, _realLeft()),  _config.top, max(_oldtextwidth, _textwidth), realth, _bgcolor);
  #endif

  _oldtextwidth = _textwidth;
  _oldleft = _realLeft();
  if (_active) _draw();
}

void NumWidget::setText(int val, const char *format){
  char buf[_buffsize];
  snprintf(buf, _buffsize, format, val);
  setText(buf);
}

void NumWidget::_getBounds() {
  _textwidth= _textWidth(_text);
}

void NumWidget::_draw() {
#ifndef DSP_LCD
  if(!_active || TIME_SIZE<2) return;
  dsp.setTextSize(Clock_GFXfontPtr==nullptr?TIME_SIZE:1);
  dsp.setFont(Clock_GFXfontPtr);
  dsp.setTextColor(_fgcolor, _bgcolor);
#endif
  if(!_active) return;
  dsp.setCursor(_realLeft(), _config.top);
  dsp.print(_text);
  strlcpy(_oldtext, _text, _buffsize);
  dsp.setFont();
}

/**************************
      PROGRESS WIDGET
 **************************/
void ProgressWidget::_progress() {
  char buf[_width + 1];
  snprintf(buf, _width, "%*s%.*s%*s", _pg <= _barwidth ? 0 : _pg - _barwidth, "", _pg <= _barwidth ? _pg : 5, ".....", _width - _pg, "");
  _pg++; if (_pg >= _width + _barwidth) _pg = 0;
  setText(buf);
}

bool ProgressWidget::_checkDelay(int m, uint32_t &tstamp) {
  if (millis() - tstamp > m) {
    tstamp = millis();
    return true;
  } else {
    return false;
  }
}

void ProgressWidget::loop() {
  if (_checkDelay(_speed, _scrolldelay)) {
    _progress();
  }
}

/**************************
      CLOCK WIDGET
 **************************/

void ClockWidget::init(WidgetConfig wconf, uint16_t fgcolor, uint16_t bgcolor){
  Widget::init(wconf, fgcolor, bgcolor);
  _space = 0;
  _dateheight = 0;
  _animating = false;
  _animX = _animY = 0;
  _animAccX = _animAccY = 0;
  _animVX = _animVY = 0;
  _animLast = 0;
  _animTransferUs = 0;
  _timeheight = _textHeight();
  _fullclock = TIME_SIZE>35 || DSP_MODEL==DSP_ILI9225;
  if(_fullclock) _superfont = TIME_SIZE / 17; //magick
  else if(TIME_SIZE==19 || TIME_SIZE==2) _superfont=1;
  else _superfont=0;
  _space = (5*_superfont)/2; //magick
  #ifndef HIDE_DATE
  if(_fullclock){
    _dateheight = _superfont<4?1:2;
    _clockheight = _timeheight + _space + CHARHEIGHT * _dateheight;
  } else {
    _clockheight = _timeheight;
  }
  #else
    _clockheight = _timeheight;
  #endif
  _getTimeBounds();
#ifdef PSFBUFFER
  _fb = new psFrameBuffer(dsp.width(), dsp.height());
  _begin();
#endif
}

void ClockWidget::_begin(){
#ifdef PSFBUFFER
  _fb->begin(&dsp, _clockleft, _config.top-_timeheight, _clockwidth, _clockheight+1, config.theme.background);
#endif
}

bool ClockWidget::_getTime(){
  strftime(_timebuffer, sizeof(_timebuffer), "%H:%M", &network.timeinfo);
  bool ret = network.timeinfo.tm_sec==0 || _forceflag!=network.timeinfo.tm_year;
  _forceflag = network.timeinfo.tm_year;
  return ret;
}

uint16_t ClockWidget::_left(){
  if(_fb && _fb->ready()) return 0; else return _clockleft;
}
uint16_t ClockWidget::_top(){
  if(_fb && _fb->ready()) return _timeheight; else return _config.top;
}

void ClockWidget::_getTimeBounds() {
  _timewidth = _textWidth(_timebuffer);
  uint8_t fs = _superfont>0?_superfont:TIME_SIZE;
  uint16_t rightside = CHARWIDTH * fs * 2; // seconds
  if(_fullclock){
    rightside += _space*2+1; //2space+vline
    _clockwidth = _timewidth+rightside;
  } else {
    if(_superfont==0)
      _clockwidth = _timewidth;
    else
      _clockwidth = _timewidth + rightside;
  }
  switch(_config.align){
    case WA_LEFT: _clockleft = _config.left; break;
    case WA_RIGHT: _clockleft = dsp.width()-_clockwidth-_config.left; break;
    default:
      _clockleft = (dsp.width()/2 - _clockwidth/2)+_config.left;
      break;
  }
  char buf[4];
  strftime(buf, 4, "%H", &network.timeinfo);
  _dotsleft=_textWidth(buf);
}

#ifndef DSP_LCD

Adafruit_GFX& ClockWidget::getRealDsp(){
#ifdef PSFBUFFER
  if (_fb && _fb->ready()) return *_fb;
#endif
  return dsp;
}

void ClockWidget::_printClock(bool force, bool clear, bool toggleDots){
  auto& gfx = getRealDsp();
  gfx.setTextSize(Clock_GFXfontPtr==nullptr?TIME_SIZE:1);
  gfx.setFont(Clock_GFXfontPtr);
  bool clockInTitle=!config.isScreensaver && _config.top<_timeheight; //DSP_SSD1306x32
  if(force){
    _getTimeBounds();
    if(clear) _clearClock();
    #ifndef DSP_OLED
    if(CLOCKFONT_MONO) {
      gfx.setTextColor(config.theme.clockbg, config.theme.background);
      gfx.setCursor(_left(), _top());
      gfx.print("88:88");
    }
    #endif
    if(clockInTitle)
      gfx.setTextColor(config.theme.meta, config.theme.metabg);
    else
      gfx.setTextColor(config.theme.clock, config.theme.background);
    gfx.setCursor(_left(), _top());
    gfx.print(_timebuffer);
    if(_fullclock){
      // lines, date & dow
      bool fullClockOnScreensaver = (!config.isScreensaver || ((_fb && _fb->ready()) && FULL_SCR_CLOCK));
      _linesleft = _left()+_timewidth+_space;
      if(fullClockOnScreensaver){
        gfx.drawFastVLine(_linesleft, _top()-_timeheight, _timeheight, config.theme.div);
        gfx.drawFastHLine(_linesleft, _top()-(_timeheight)/2, CHARWIDTH * _superfont * 2 + _space, config.theme.div);
        gfx.setFont();
        gfx.setTextSize(_superfont);
        gfx.setCursor(_linesleft+_space+1, _top()-CHARHEIGHT * _superfont);
        gfx.setTextColor(config.theme.dow, config.theme.background);
        gfx.print(utf8Rus(LANG::dow[network.timeinfo.tm_wday], false));
        sprintf(_tmp, "%2d %s %d", network.timeinfo.tm_mday,LANG::mnths[network.timeinfo.tm_mon], network.timeinfo.tm_year+1900);
        #ifndef HIDE_DATE
        strlcpy(_datebuf, utf8Rus(_tmp, true), sizeof(_datebuf));
        uint16_t _datewidth = strlen(_datebuf) * CHARWIDTH*_dateheight;
        gfx.setTextSize(_dateheight);
        #if DSP_MODEL==DSP_GC9A01A
        gfx.setCursor((dsp.width()-_datewidth)/2, _top() + _space);
        #else
        gfx.setCursor(_left()+_clockwidth-_datewidth, _top() + _space);
        #endif
        gfx.setTextColor(config.theme.date, config.theme.background);
        gfx.print(_datebuf);
        #endif
      }
    }
  }
  if(_fullclock || _superfont>0){
    gfx.setFont();
    gfx.setTextSize(_superfont);
    if(!_fullclock){
      #ifndef CLOCKFONT5x7
      gfx.setCursor(_left()+_timewidth+_space, _top()-_timeheight+_space);
      #else
      gfx.setCursor(_left()+_timewidth+_space, _top());
      #endif
    }else{
      gfx.setCursor(_linesleft+_space+1, _top()-_timeheight);
    }
    gfx.setTextColor(config.theme.seconds, config.theme.background);
    sprintf(_tmp, "%02d", network.timeinfo.tm_sec);
    gfx.print(_tmp);
  }
  gfx.setTextSize(Clock_GFXfontPtr==nullptr?TIME_SIZE:1);
  gfx.setFont(Clock_GFXfontPtr);
  bool dotsNow = dots;
  if(toggleDots) dots = !dots;
  #ifndef DSP_OLED
  gfx.setTextColor(dotsNow ? config.theme.clock : (CLOCKFONT_MONO?config.theme.clockbg:config.theme.background), config.theme.background);
  #else
  if(clockInTitle)
    gfx.setTextColor(dotsNow ? config.theme.meta:config.theme.metabg, config.theme.metabg);
  else
    gfx.setTextColor(dotsNow ? config.theme.clock:config.theme.background, config.theme.background);
  #endif
  gfx.setCursor(_left()+_dotsleft, _top());
  gfx.print(":");
  gfx.setFont();
  if(_fb && _fb->ready()) _fb->display();
}

void ClockWidget::_clearClock(){
#ifdef PSFBUFFER
  if(_fb && _fb->ready()) _fb->clear();
  else
#endif
#ifndef CLOCKFONT5x7
  dsp.fillRect(_left(), _top()-_timeheight, _clockwidth, _clockheight+1, config.theme.background);
#else
  dsp.fillRect(_left(), _top(), _clockwidth+1, _clockheight+1, config.theme.background);
#endif
}

void ClockWidget::startScreensaver(){
#if defined(PSFBUFFER) || DSP_MODEL==DSP_SSD1322
  if(_animating) return;
  _getTimeBounds();
  int16_t minX, maxX, minY, maxY;
  _getAnimBounds(minX, maxX, minY, maxY);
  long spanX = (long)maxX - minX;
  long spanY = (long)maxY - minY;
  _animX = (int16_t)(minX + (spanX > 0 ? random(spanX + 1) : 0));
  _animY = (int16_t)(minY + (spanY > 0 ? random(spanY + 1) : 0));
  _animVX = (int16_t)((1 + random(0, 2)) * 256);   // Q8 units
  _animVY = (int16_t)((1 + random(0, 2)) * 256);
  if(random(0, 2)) _animVX = -_animVX;
  if(random(0, 2)) _animVY = -_animVY;
  _animAccX = _animAccY = 0;
  if(maxX <= minX) _animVX = 0;
  if(maxY <= minY) _animVY = 0;
  _config.left = (uint16_t)_animX;
  _config.top = (uint16_t)_animY;
  _moved = true;
  _getTimeBounds();
#ifdef PSFBUFFER
  if(_fb && !_fb->ready()) {
    _fb->begin(&dsp, _clockleft, _config.top - _timeheight, _clockwidth, _clockheight + 1, config.theme.background, true);
    if(!_fb->ready()) {
      Serial.printf("##[WARN]#\tscreensaver clock framebuffer allocation failed (%ux%u), free heap: %u\n",
                    (unsigned)_clockwidth, (unsigned)(_clockheight + 1), (unsigned)ESP.getFreeHeap());
    }
  } else if(_fb) {
    _fb->setPosition(_clockleft, _config.top - _timeheight);
  }
#endif
  _animLast = millis();
  _animTransferUs = 0;
  _animating = true;
#endif
}

void ClockWidget::stopScreensaver(){
  _animating = false;
#ifdef PSFBUFFER
  if(_fb && _fb->ready() && !psramInit()) {
    _fb->freeBuffer();
  }
#endif
}

void ClockWidget::_getAnimBounds(int16_t &minX, int16_t &maxX, int16_t &minY, int16_t &maxY){
  int16_t screenW = (int16_t)dsp.width();
  int16_t screenH = (int16_t)dsp.height();
  int16_t cw = (int16_t)_clockwidth;
  int16_t offsetX = 0;
  if(_config.align == WA_CENTER) offsetX = (screenW - cw) / 2;
  minX = (int16_t)TFT_FRAMEWDT - offsetX;
  maxX = screenW - cw - (int16_t)TFT_FRAMEWDT - offsetX;
  if(maxX < minX) {
    minX = maxX = (int16_t)((screenW - cw) / 2) - offsetX;
  }
#if TIME_SIZE<19
  minY = (int16_t)TFT_FRAMEWDT;
  maxY = screenH - (int16_t)(TIME_SIZE * CHARHEIGHT) - (int16_t)TFT_FRAMEWDT;
#else
  minY = (int16_t)(TFT_FRAMEWDT + TIME_SIZE);
  maxY = screenH - (int16_t)dateSize() - (int16_t)(TFT_FRAMEWDT * 2);
#endif
  if(maxY < minY) minY = maxY = 0;
}

void ClockWidget::_moveAnimated(uint16_t x, uint16_t y){
  if(!_active || _locked) return;
  _moved = true;
#ifdef PSFBUFFER
  if(_fb && _fb->ready()) {
    int16_t oldX = _fb->x();
    int16_t oldY = _fb->y();
    int16_t w = _fb->width();
    int16_t h = _fb->height();
    _config.left = x;
    _config.top = y;
    _getTimeBounds();
    int16_t newX = (int16_t)_clockleft;
    int16_t newY = (int16_t)_config.top - (int16_t)_timeheight;
    if(newX == oldX && newY == oldY) return;
    int16_t oldBottom = oldY + h;
    int16_t newRight = newX + w;
    int16_t newBottom = newY + h;
    uint16_t bg = config.theme.background;
    // Clear only the parts of the old rectangle that are not covered by the
    // new opaque clock buffer. This avoids the blank frame/flicker.
    if(newY > oldY) {
      dsp.fillRect(oldX, oldY, w, min<int16_t>(newY - oldY, h), bg);
    } else if(newY < oldY) {
      dsp.fillRect(oldX, newBottom, w, min<int16_t>(oldY - newY, h), bg);
    }
    int16_t overlapTop = max<int16_t>(oldY, newY);
    int16_t overlapBottom = min<int16_t>(oldBottom, newBottom);
    if(overlapBottom > overlapTop) {
      if(newX > oldX) {
        dsp.fillRect(oldX, overlapTop, min<int16_t>(newX - oldX, w), overlapBottom - overlapTop, bg);
      } else if(newX < oldX) {
        dsp.fillRect(newRight, overlapTop, min<int16_t>(oldX - newX, w), overlapBottom - overlapTop, bg);
      }
    }
    _fb->setPosition(newX, newY);
    // The current clock image is already stored in the framebuffer; updating
    // the window position and pushing the existing buffer avoids clearing and
    // re-rendering the whole clock at every animation step.
    uint32_t t0 = micros();
    _fb->display();
    _animTransferUs = micros() - t0;
    return;
  }
#endif
  _clearClock();              // fallback: display has its own full framebuffer
  _config.left = x;
  _config.top = y;
  _printClock(true, false, false);
}

void ClockWidget::_deflectAfterBounce(bool hitX, bool hitY){
  if(!hitX && !hitY) return;
  if(_animVX == 0 && _animVY == 0) return;
  int8_t signX = _animVX > 0 ? 1 : (_animVX < 0 ? -1 : 0);
  int8_t signY = _animVY > 0 ? 1 : (_animVY < 0 ? -1 : 0);
  int deg = (int)random(1, SCREENSAVER_CLOCK_BOUNCE_JITTER_DEG + 1);
  if(random(0, 2)) deg = -deg;
  float vx = (float)_animVX;
  float vy = (float)_animVY;
  float a = (float)deg * 0.0174532925f;
  float c = cosf(a);
  float s = sinf(a);
  float nvx = vx * c - vy * s;
  float nvy = vx * s + vy * c;
  float mag = sqrtf(vx * vx + vy * vy);
  // Keep a small component on both axes so the clock never slides along a
  // single edge/axis forever, then restore the original speed magnitude.
  float minComp = mag * 0.15f;
  if(fabsf(nvx) < minComp) nvx = nvx < 0 ? -minComp : minComp;
  if(fabsf(nvy) < minComp) nvy = nvy < 0 ? -minComp : minComp;
  float nmag = sqrtf(nvx * nvx + nvy * nvy);
  if(nmag > 0.001f) {
    nvx = nvx * mag / nmag;
    nvy = nvy * mag / nmag;
  }
  // After a wall hit the reflected component must still point into the screen.
  if(hitX && signX != 0 && ((signX > 0 && nvx < 0) || (signX < 0 && nvx > 0))) nvx = -nvx;
  if(hitY && signY != 0 && ((signY > 0 && nvy < 0) || (signY < 0 && nvy > 0))) nvy = -nvy;
  _animVX = (int16_t)lroundf(nvx);
  _animVY = (int16_t)lroundf(nvy);
  if(_animVX == 0 && signX != 0) _animVX = signX;
  if(_animVY == 0 && signY != 0) _animVY = signY;
}

void ClockWidget::_animate(uint16_t elapsedMs){
#if defined(PSFBUFFER) || DSP_MODEL==DSP_SSD1322
  if(elapsedMs < 1) elapsedMs = 1;
  int16_t minX, maxX, minY, maxY;
  _getAnimBounds(minX, maxX, minY, maxY);
  if(_animX < minX) { _animX = minX; if(_animVX < 0) _animVX = -_animVX; }
  if(_animX > maxX) { _animX = maxX; if(_animVX > 0) _animVX = -_animVX; }
  if(_animY < minY) { _animY = minY; if(_animVY < 0) _animVY = -_animVY; }
  if(_animY > maxY) { _animY = maxY; if(_animVY > 0) _animVY = -_animVY; }
  if(maxX <= minX) _animVX = 0;
  if(maxY <= minY) _animVY = 0;

  // Speed is normalized by the display diagonal (reference 320x240,
  // speed 5 = previous 1-2 px per 40 ms step) and scaled by the configured
  // 1..10 speed, using Q8 fixed-point velocity for smooth sub-pixel moves.
  int32_t diag = (int32_t)sqrtf((float)dsp.width() * dsp.width() + (float)dsp.height() * dsp.height());
  if(diag < 1) diag = 1;
  uint8_t speed = config.store.screensaverClockSpeed;
  if(speed < 1) speed = 1;
  if(speed > 10) speed = 10;
  int32_t baseQ8 = (int32_t)((int64_t)diag * speed * 256 * elapsedMs / (400 * 5 * 40));
  if(baseQ8 < 1) baseQ8 = 1;
  _animAccX += (int32_t)(((int32_t)_animVX * baseQ8) >> 8);
  _animAccY += (int32_t)(((int32_t)_animVY * baseQ8) >> 8);
  int16_t dx = (int16_t)(_animAccX >> 8);
  int16_t dy = (int16_t)(_animAccY >> 8);
  _animAccX -= (int32_t)(dx << 8);
  _animAccY -= (int32_t)(dy << 8);

  int16_t nx = _animX + dx;
  int16_t ny = _animY + dy;
  bool hitX = false, hitY = false;
  if(nx < minX) { nx = minX; hitX = true; }
  else if(nx > maxX) { nx = maxX; hitX = true; }
  if(ny < minY) { ny = minY; hitY = true; }
  else if(ny > maxY) { ny = maxY; hitY = true; }
  if(hitX) _animVX = -_animVX;
  if(hitY) _animVY = -_animVY;
  _deflectAfterBounce(hitX, hitY);
  if(nx == _animX && ny == _animY) return;
  _animX = nx;
  _animY = ny;
  _moveAnimated((uint16_t)_animX, (uint16_t)_animY);
#endif
}

void ClockWidget::loop(){
#if defined(PSFBUFFER) || DSP_MODEL==DSP_SSD1322
  if(!_active || _locked || !_animating) return;
  uint32_t now = millis();
  uint32_t minStep = SCREENSAVER_CLOCK_STEP_MS;
  uint32_t transferGuard = ((_animTransferUs + 999) / 1000) * SCREENSAVER_CLOCK_FRAME_GUARD;
  if(transferGuard > minStep) minStep = transferGuard;
  if(minStep > 150) minStep = 150;
  uint32_t elapsed = now - _animLast;
  if(elapsed < minStep) return;
  _animLast = now;
  if(elapsed > 200) elapsed = 200;
  _animate((uint16_t)elapsed);
#endif
}

void ClockWidget::draw(bool force){
  if(!_active) return;
  _printClock(_getTime() || force);
}

void ClockWidget::_draw(){
  if(!_active) return;
  _printClock(true);
}

void ClockWidget::_reset(){
#ifdef PSFBUFFER
  if(_fb && _fb->ready()) {
    _fb->freeBuffer();
    _getTimeBounds();
    _begin();
  }
#endif
}

void ClockWidget::_clear(){
  _clearClock();
}
#else //#ifndef DSP_LCD

void ClockWidget::_printClock(bool force, bool clear, bool toggleDots){
  (void)clear;
  (void)toggleDots;
  strftime(_timebuffer, sizeof(_timebuffer), "%H:%M", &network.timeinfo);
  if(force){
    dsp.setCursor(dsp.width()-5, 0);
    dsp.print(_timebuffer);
  }
  dsp.setCursor(dsp.width()-5+2, 0);
  dsp.print((network.timeinfo.tm_sec % 2 == 0)?":":" ");
}

void ClockWidget::_clearClock(){}

void ClockWidget::startScreensaver(){}
void ClockWidget::stopScreensaver(){}
void ClockWidget::loop(){}
void ClockWidget::draw(bool force){
  if(!_active) return;
  _printClock(true);
}
void ClockWidget::_draw(){
  if(!_active) return;
  _printClock(true);
}
void ClockWidget::_reset(){}
void ClockWidget::_clear(){}
#endif //#ifndef DSP_LCD

/**************************
      BITRATE WIDGET
 **************************/
void BitrateWidget::init(BitrateConfig bconf, uint16_t fgcolor, uint16_t bgcolor){
  Widget::init(bconf.widget, fgcolor, bgcolor);
  _dimension = bconf.dimension;
  _bitrate = 0;
  _format = BF_UNKNOWN;
  _charSize(bconf.widget.textsize, _charWidth, _textheight);
  memset(_buf, 0, 6);
}

void BitrateWidget::setBitrate(uint16_t bitrate){
  _bitrate = bitrate;
  if(_bitrate>999) _bitrate=999;
  _draw();
}

void BitrateWidget::setFormat(BitrateFormat format){
  _format = format;
  _draw();
}

//TODO move to parent
void BitrateWidget::_charSize(uint8_t textsize, uint8_t& width, uint16_t& height){
#ifndef DSP_LCD
  width = textsize * CHARWIDTH;
  height = textsize * CHARHEIGHT;
#else
  width = 1;
  height = 1;
#endif
}

void BitrateWidget::_draw(){
  _clear();
  if(!_active || _format == BF_UNKNOWN || _bitrate==0) return;
  dsp.drawRect(_config.left, _config.top, _dimension, _dimension, _fgcolor);
  dsp.fillRect(_config.left, _config.top + _dimension/2, _dimension, _dimension/2, _fgcolor);
  dsp.setFont();
  dsp.setTextSize(_config.textsize);
  dsp.setTextColor(_fgcolor, _bgcolor);
  snprintf(_buf, 6, "%d", _bitrate);
  dsp.setCursor(_config.left + _dimension/2 - _charWidth*strlen(_buf)/2 + 1, _config.top + _dimension/4 - _textheight/2+1);
  dsp.print(_buf);
  dsp.setTextColor(_bgcolor, _fgcolor);
  dsp.setCursor(_config.left + _dimension/2 - _charWidth*3/2 + 1, _config.top + _dimension - _dimension/4 - _textheight/2);
  switch(_format){
    case BF_MP3:  dsp.print("MP3"); break;
    case BF_AAC:  dsp.print("AAC"); break;
    case BF_FLAC: dsp.print("FLC"); break;
    case BF_OGG:  dsp.print("OGG"); break;
    case BF_WAV:  dsp.print("WAV"); break;
    default:                        break;
  }
}

void BitrateWidget::_clear() {
  dsp.fillRect(_config.left, _config.top, _dimension, _dimension, _bgcolor);
}


/**************************
      PLAYLIST WIDGET
 **************************/
void PlayListWidget::init(ScrollWidget* current){
  Widget::init({0, 0, 0, WA_LEFT}, 0, 0);
  _current = current;
  #ifndef DSP_LCD
  _plItemHeight = playlistConf.widget.textsize*(CHARHEIGHT-1)+playlistConf.widget.textsize*4;
  _plTtemsCount = round((float)dsp.height()/_plItemHeight);
  if(_plTtemsCount%2==0) _plTtemsCount++;
  _plCurrentPos = _plTtemsCount/2;
  _plYStart = (dsp.height() / 2 - _plItemHeight / 2) - _plItemHeight * (_plTtemsCount - 1) / 2 + playlistConf.widget.textsize*2;
  #else
  _plTtemsCount = PLMITEMS;
  _plCurrentPos = 1;
  #endif
}

uint8_t PlayListWidget::_fillPlMenu(int from, uint8_t count) {
  int     ls      = from;
  uint8_t c       = 0;
  bool    finded  = false;
  if (config.playlistLength() == 0) {
    return 0;
  }
  File playlist = config.SDPLFS()->open(REAL_PLAYL, "r");
  File index = config.SDPLFS()->open(REAL_INDEX, "r");
  while (true) {
    if (ls < 1) {
      ls++;
      _printPLitem(c, "");
      c++;
      continue;
    }
    if (!finded) {
      index.seek((ls - 1) * 4, SeekSet);
      uint32_t pos;
      index.readBytes((char *) &pos, 4);
      finded = true;
      index.close();
      playlist.seek(pos, SeekSet);
    }
    bool pla = true;
    while (pla) {
      pla = playlist.available();
      String stationName = playlist.readStringUntil('\n');
      stationName = stationName.substring(0, stationName.indexOf('\t'));
      if(config.store.numplaylist && stationName.length()>0) stationName = String(from+c)+" "+stationName;
      _printPLitem(c, stationName.c_str());
      c++;
      if (c >= count) break;
    }
    break;
  }
  playlist.close();
  return c;
}
#ifndef DSP_LCD
void PlayListWidget::drawPlaylist(uint16_t currentItem) {
  uint8_t lastPos = _fillPlMenu(currentItem - _plCurrentPos, _plTtemsCount);
  if(lastPos<_plTtemsCount){
    dsp.fillRect(0, lastPos*_plItemHeight+_plYStart, dsp.width(), dsp.height()/2, config.theme.background);
  }
}

void PlayListWidget::_printPLitem(uint8_t pos, const char* item){
  dsp.setTextSize(playlistConf.widget.textsize);
  if (pos == _plCurrentPos) {
    _current->setText(item);
  } else {
    uint8_t plColor = (abs(pos - _plCurrentPos)-1)>4?4:abs(pos - _plCurrentPos)-1;
    dsp.setTextColor(config.theme.playlist[plColor], config.theme.background);
    dsp.setCursor(TFT_FRAMEWDT, _plYStart + pos * _plItemHeight);
    dsp.fillRect(0, _plYStart + pos * _plItemHeight - 1, dsp.width(), _plItemHeight - 2, config.theme.background);
    dsp.print(utf8Rus(item, true));
  }
}
#else
void PlayListWidget::_printPLitem(uint8_t pos, const char* item){
  if (pos == _plCurrentPos) {
    _current->setText(item);
  } else {
    dsp.setCursor(1, pos);
    char tmp[dsp.width()] = {0};
    strlcpy(tmp, utf8Rus(item, true), dsp.width());
    dsp.print(tmp);
  }
}

void PlayListWidget::drawPlaylist(uint16_t currentItem) {
  dsp.clear();
  _fillPlMenu(currentItem - _plCurrentPos, _plTtemsCount);
  dsp.setCursor(0,1);
  dsp.write(uint8_t(126));
}
#endif


#endif // #if DSP_MODEL!=DSP_DUMMY
