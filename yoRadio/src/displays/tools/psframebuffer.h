#ifndef psframebuffer_h
#define psframebuffer_h

#ifdef PSFBUFFER
#include <Adafruit_GFX.h>
#include "yofont.h"

class  psFrameBuffer : public Adafruit_GFX {
  public:
    psFrameBuffer(int16_t w, int16_t h):Adafruit_GFX(w, h){ setTextWrap(false); cp437(true); }
    ~psFrameBuffer(){ freeBuffer(); }
    using Adafruit_GFX::write;
    size_t write(uint8_t data) override {
      if(gfxFont) return Adafruit_GFX::write(data);
      return yofontWrite(*this, data, cursor_x, cursor_y, textcolor, textbgcolor, textsize_x, textsize_y, wrap, _width);
    }
    bool ready() { return _ready; }
    
    void freeBuffer(){
      _ready = false;
      if(buffer || bands) {
        if(_dspl) _dspl->fillRect(_ll, _tt, _ww, _hh, _bgcolor);
      }
      _releaseMemory();
    }
    bool begin(yoDisplay *dspl, int16_t l, int16_t t, int16_t w, int16_t h, uint16_t bgcolor = 0, bool useSram = false){
      _dspl = dspl; _ll = l; _tt = t; _ww = w; _hh = h; _bgcolor = bgcolor;
      _releaseMemory();
      _ready = false;
      _createBuffer(useSram);
      return _ready;
    }
    void setPosition(int16_t l, int16_t t){ _ll = l; _tt = t; }
    int16_t x() const { return _ll; }
    int16_t y() const { return _tt; }
    int16_t width() const { return _ww; }
    int16_t height() const { return _hh; }
    void move(int16_t l, int16_t t, int16_t w, int16_t h){
      _ll = l; _tt = t; _ww = w; _hh = h;
      freeBuffer();
      _createBuffer();
    }
    void drawPixel( int16_t x, int16_t y, uint16_t color){
      if (x < 0 || x >= _ww || y < 0 || y >= _hh) return;
      uint16_t *p = _rowPtr(y);
      if(!p) return;
      p[x] = color;
    }
    void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color){
      if((!buffer && !bands) || w <= 0 || h <= 0) return;
      if(x < 0) { w += x; x = 0; }
      if(y < 0) { h += y; y = 0; }
      if(x >= _ww || y >= _hh) return;
      if(x + w > _ww) w = _ww - x;
      if(y + h > _hh) h = _hh - y;
      if(w <= 0 || h <= 0) return;
      for(int16_t j = 0; j < h; j++){
        uint16_t *p = _rowPtr(y + j);
        if(!p) continue;
        p += x;
        int16_t n = w;
        if((uintptr_t)p & 2){ *p++ = color; n--; }
        uint32_t c32 = ((uint32_t)color << 16) | color;
        uint32_t *p32 = (uint32_t*)p;
        int16_t n32 = n >> 1;
        while(n32--) *p32++ = c32;
        if(n & 1) p[n - 1] = color;
      }
    }
    void writeFillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color){ fillRect(x, y, w, h, color); }
    void drawFastVLine(int16_t x, int16_t y, int16_t h, uint16_t color){ fillRect(x, y, 1, h, color); }
    void drawFastHLine(int16_t x, int16_t y, int16_t w, uint16_t color){ fillRect(x, y, w, 1, color); }
    void writeFastVLine(int16_t x, int16_t y, int16_t h, uint16_t color){ fillRect(x, y, 1, h, color); }
    void writeFastHLine(int16_t x, int16_t y, int16_t w, uint16_t color){ fillRect(x, y, w, 1, color); }
    void display(){
      if(buffer){
        _dspl->startWrite();
        _dspl->setAddrWindow(_ll, _tt, _ww, _hh);
        _dspl->writePixels(buffer, _ww * _hh);
        _dspl->endWrite();
      } else if(bands){
        _dspl->startWrite();
        uint16_t y0 = 0;
        for(uint16_t i = 0; i < _bandCount; i++){
          uint16_t rows = _hh - y0;
          if(rows > _bandH) rows = _bandH;
          _dspl->setAddrWindow(_ll, _tt + y0, _ww, rows);
          _dspl->writePixels(bands[i], (uint32_t)_ww * rows);
          y0 += rows;
        }
        _dspl->endWrite();
      }
    }
    void clear(){
      if(!buffer && !bands) return;
      fillRect(0, 0, _ww, _hh, _bgcolor);
    }
  private:
    int16_t _ll = 0, _tt = 0, _ww = 0, _hh = 0;
    yoDisplay *_dspl = nullptr;
    uint16_t *buffer = nullptr;
    uint16_t **bands = nullptr;
    uint16_t _bandH = 0, _bandCount = 0;
    bool _ready = false;
    uint16_t _bgcolor = 0;

    uint16_t* _rowPtr(int16_t y){
      if(buffer) return buffer + (int32_t)y * _ww;
      if(bands && _bandH){
        uint16_t bi = (uint16_t)y / _bandH;
        if(bi >= _bandCount) return nullptr;
        return bands[bi] + (int32_t)((uint16_t)y % _bandH) * _ww;
      }
      return nullptr;
    }
    uint16_t* _allocBlock(size_t bytes, bool useSram){
      if(psramInit()) return (uint16_t*) ps_malloc(bytes);
      if(useSram) return (uint16_t*) malloc(bytes);
      #ifdef SFBUFFER
      return (uint16_t*) malloc(bytes);
      #else
      (void)bytes;
      (void)useSram;
      return nullptr;
      #endif
    }
    void _releaseMemory(){
      if(buffer){ free(buffer); buffer = nullptr; }
      if(bands){
        for(uint16_t i = 0; i < _bandCount; i++) free(bands[i]);
        free(bands);
        bands = nullptr;
      }
      _bandH = 0;
      _bandCount = 0;
    }
    void _fillStorage(){
      if(buffer){
        uint32_t c32 = ((uint32_t)_bgcolor << 16) | _bgcolor;
        uint32_t *p = (uint32_t*)buffer;
        uint32_t words = ((uint32_t)_ww * _hh) >> 1;
        while(words--) *p++ = c32;
        if(((uint32_t)_ww * _hh) & 1) buffer[(uint32_t)_ww * _hh - 1] = _bgcolor;
      } else if(bands){
        for(uint16_t i = 0; i < _bandCount; i++){
          uint16_t y0 = i * _bandH;
          uint16_t rows = _hh - y0;
          if(rows > _bandH) rows = _bandH;
          uint32_t count = (uint32_t)_ww * rows;
          uint32_t c32 = ((uint32_t)_bgcolor << 16) | _bgcolor;
          uint32_t *p = (uint32_t*)bands[i];
          uint32_t words = count >> 1;
          while(words--) *p++ = c32;
          if(count & 1) bands[i][count - 1] = _bgcolor;
        }
      }
    }
    void _createBuffer(bool useSram = false){
      if(USE_FBUFFER){
        buffer = _allocBlock((size_t)_ww * _hh * sizeof(uint16_t), useSram);
        if(!buffer && !psramInit() && ((uint32_t)_ww * _hh >= 8192)){
          // Fragmented heap may not have one contiguous block for a large clock.
          // Split the framebuffer into small row bands instead.
          const uint16_t rowsPerBand = 16;
          uint16_t count = (_hh + rowsPerBand - 1) / rowsPerBand;
          uint16_t **b = (uint16_t**)malloc(sizeof(uint16_t*) * count);
          if(b){
            uint16_t done = 0;
            bool ok = true;
            for(uint16_t i = 0; i < count; i++){
              uint16_t y0 = i * rowsPerBand;
              uint16_t rows = _hh - y0;
              if(rows > rowsPerBand) rows = rowsPerBand;
              b[i] = _allocBlock((size_t)_ww * rows * sizeof(uint16_t), useSram);
              if(!b[i]){ ok = false; break; }
              done++;
            }
            if(ok){
              bands = b;
              _bandH = rowsPerBand;
              _bandCount = count;
            } else {
              for(uint16_t i = 0; i < done; i++) free(b[i]);
              free(b);
            }
          }
        }
      }
      if(buffer || bands){
        _fillStorage();
        _ready = true;
      }
    }
};
#else
struct psFrameBuffer {
  bool ready() { return false; }
  void display() {}
};
#endif //#ifdef PSFBUFFER


#endif
