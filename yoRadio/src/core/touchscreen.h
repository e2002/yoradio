#ifndef touchscreen_h
#define touchscreen_h

class TouchScreen {
  public:
    TouchScreen() {}
    void init(uint16_t w, uint16_t h);
    void loop();
    void flip();
  private:
    uint16_t _width = 0, _height = 0;
    uint16_t _downX = 0, _downY = 0;
    uint32_t _downMs = 0;
    uint32_t _touchdelay = 0;
    bool _wasTouched = false;
    bool _checklpdelay(int m, uint32_t &tstamp);
    bool _istouched();
    void _handleTap(uint16_t x, uint16_t y);
};

extern TouchScreen touchscreen;

#endif
