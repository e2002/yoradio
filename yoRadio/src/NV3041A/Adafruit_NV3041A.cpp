#include "Adafruit_NV3041A.h"

#include <esp_heap_caps.h>

namespace {

struct Nv3041aInitCmd {
  uint8_t cmd;
  uint8_t data;
};

static const Nv3041aInitCmd nv3041a_init[] PROGMEM = {
    {0xFF, 0xA5},
    {0x36, 0xC0}, // Memory Access Control: MX|MY, landscape 480x272
    {0x3A, 0x01}, // Pixel format: 16-bit RGB565
    {0x41, 0x03}, // Interface: 16-bit (QSPI)
    {0x44, 0x15}, // VBP
    {0x45, 0x15}, // VFP
    {0x7D, 0x03}, // vdds_trim
    {0xC1, 0xAB},
    {0xC2, 0x17},
    {0xC3, 0x10},
    {0xC6, 0x3A},
    {0xC7, 0x25},
    {0xC8, 0x11},
    {0x7A, 0x49},
    {0x6F, 0x2F},
    {0x78, 0x4B},
    {0xC9, 0x00},
    {0x67, 0x33},

    {0x51, 0x4B},
    {0x52, 0x7C},
    {0x53, 0x1C},
    {0x54, 0x77},

    {0x46, 0x0A},
    {0x47, 0x2A},
    {0x48, 0x0A},
    {0x49, 0x1A},
    {0x56, 0x43},
    {0x57, 0x42},
    {0x58, 0x3C},
    {0x59, 0x64},
    {0x5A, 0x41},
    {0x5B, 0x3C},
    {0x5C, 0x02},
    {0x5D, 0x3C},
    {0x5E, 0x1F},
    {0x60, 0x80},
    {0x61, 0x3F},
    {0x62, 0x21},
    {0x63, 0x07},
    {0x64, 0xE0},
    {0x65, 0x01},

    {0xCA, 0x20},
    {0xCB, 0x52},
    {0xCC, 0x10},
    {0xCD, 0x42},

    {0xD0, 0x20},
    {0xD1, 0x52},
    {0xD2, 0x10},
    {0xD3, 0x42},

    {0xD4, 0x0A},
    {0xD5, 0x32},

    // Gamma
    {0x80, 0x04},
    {0xA0, 0x00},
    {0x81, 0x07},
    {0xA1, 0x05},
    {0x82, 0x06},
    {0xA2, 0x04},
    {0x86, 0x2C},
    {0xA6, 0x2A},
    {0x87, 0x46},
    {0xA7, 0x44},
    {0x83, 0x39},
    {0xA3, 0x39},
    {0x84, 0x3A},
    {0xA4, 0x3A},
    {0x85, 0x3F},
    {0xA5, 0x3F},
    {0x88, 0x08},
    {0xA8, 0x08},
    {0x89, 0x0F},
    {0xA9, 0x0F},
    {0x8A, 0x17},
    {0xAA, 0x17},
    {0x8B, 0x10},
    {0xAB, 0x10},
    {0x8C, 0x16},
    {0xAC, 0x16},
    {0x8D, 0x14},
    {0xAD, 0x14},
    {0x8E, 0x11},
    {0xAE, 0x11},
    {0x8F, 0x14},
    {0xAF, 0x14},
    {0x90, 0x06},
    {0xB0, 0x06},
    {0x91, 0x0F},
    {0xB1, 0x0F},
    {0x92, 0x16},
    {0xB2, 0x16},

    {0xFF, 0x00},
    {0x11, 0x00}, // Sleep out
    {0x29, 0x00}, // Display on
};

} // namespace

Adafruit_NV3041A::Adafruit_NV3041A(int8_t cs, int8_t sck, int8_t d0, int8_t d1,
                                   int8_t d2, int8_t d3, int8_t rst,
                                   spi_host_device_t host)
    : Adafruit_GFX(NV3041A_TFTWIDTH, NV3041A_TFTHEIGHT),
      _csPin(cs),
      _sckPin(sck),
      _d0Pin(d0),
      _d1Pin(d1),
      _d2Pin(d2),
      _d3Pin(d3),
      _rstPin(rst),
      _host(host) {}

Adafruit_NV3041A::Adafruit_NV3041A(int8_t rst, spi_host_device_t host)
    : Adafruit_NV3041A(NV3041A_BOARD_CS, NV3041A_BOARD_SCK, NV3041A_BOARD_D0,
                       NV3041A_BOARD_D1, NV3041A_BOARD_D2, NV3041A_BOARD_D3,
                       rst, host) {}

Adafruit_NV3041A::~Adafruit_NV3041A() {
  if (_handle) {
    spi_bus_remove_device(_handle);
    _handle = nullptr;
  }
  if (_busReady) {
    spi_bus_free(_host);
    _busReady = false;
  }
  if (_buffer) {
    heap_caps_free(_buffer);
    _buffer = nullptr;
  }
}

inline void Adafruit_NV3041A::_csLow() { digitalWrite(_csPin, LOW); }
inline void Adafruit_NV3041A::_csHigh() { digitalWrite(_csPin, HIGH); }

inline void Adafruit_NV3041A::_poll() {
  if (!_handle) return;
  spi_device_polling_start(_handle, (spi_transaction_t *)&_tran,
                           portMAX_DELAY);
  spi_device_polling_end(_handle, portMAX_DELAY);
}

void Adafruit_NV3041A::_writeCommand(uint8_t c) {
  if (!_handle) return;
  _csLow();
  _tran.base.flags = SPI_TRANS_MULTILINE_CMD | SPI_TRANS_MULTILINE_ADDR;
  _tran.base.cmd = 0x02;
  _tran.base.addr = ((uint32_t)c) << 8;
  _tran.base.tx_buffer = nullptr;
  _tran.base.length = 0;
  _poll();
  _csHigh();
}

void Adafruit_NV3041A::_writeC8D8(uint8_t c, uint8_t d) {
  if (!_handle) return;
  _csLow();
  _tran.base.flags = SPI_TRANS_USE_TXDATA | SPI_TRANS_MULTILINE_CMD |
                     SPI_TRANS_MULTILINE_ADDR;
  _tran.base.cmd = 0x02;
  _tran.base.addr = ((uint32_t)c) << 8;
  _tran.base.tx_data[0] = d;
  _tran.base.length = 8;
  _poll();
  _csHigh();
}

void Adafruit_NV3041A::_writeC8D16D16(uint8_t c, uint16_t d1, uint16_t d2) {
  if (!_handle) return;
  _csLow();
  _tran.base.flags = SPI_TRANS_USE_TXDATA | SPI_TRANS_MULTILINE_CMD |
                     SPI_TRANS_MULTILINE_ADDR;
  _tran.base.cmd = 0x02;
  _tran.base.addr = ((uint32_t)c) << 8;
  _tran.base.tx_data[0] = (uint8_t)(d1 >> 8);
  _tran.base.tx_data[1] = (uint8_t)d1;
  _tran.base.tx_data[2] = (uint8_t)(d2 >> 8);
  _tran.base.tx_data[3] = (uint8_t)d2;
  _tran.base.length = 32;
  _poll();
  _csHigh();
}

void Adafruit_NV3041A::begin(uint32_t freq) {
  if (_handle) return;
  if (!freq) freq = NV3041A_SPI_FREQ;

  pinMode(_csPin, OUTPUT);
  digitalWrite(_csPin, HIGH);

  spi_bus_config_t buscfg = {};
  buscfg.mosi_io_num = _d0Pin;
  buscfg.miso_io_num = _d1Pin;
  buscfg.sclk_io_num = _sckPin;
  buscfg.quadwp_io_num = _d2Pin;
  buscfg.quadhd_io_num = _d3Pin;
  buscfg.data4_io_num = -1;
  buscfg.data5_io_num = -1;
  buscfg.data6_io_num = -1;
  buscfg.data7_io_num = -1;
  buscfg.max_transfer_sz = NV3041A_MAX_PIXELS * 16 + 8;
  buscfg.flags = SPICOMMON_BUSFLAG_MASTER | SPICOMMON_BUSFLAG_GPIO_PINS;
  buscfg.intr_flags = 0;

  esp_err_t ret = spi_bus_initialize(_host, &buscfg, SPI_DMA_CH_AUTO);
  if (ret != ESP_OK) {
    Serial.printf("##[ERROR]#\tNV3041A spi_bus_initialize failed: %d (host %d)\n",
                  (int)ret, (int)_host);
    return;
  }
  _busReady = true;

  spi_device_interface_config_t devcfg = {};
  devcfg.command_bits = 8;
  devcfg.address_bits = 24;
  devcfg.dummy_bits = 0;
  devcfg.mode = 0;
  devcfg.duty_cycle_pos = 0;
  devcfg.cs_ena_pretrans = 0;
  devcfg.cs_ena_posttrans = 0;
  devcfg.clock_speed_hz = freq;
  devcfg.input_delay_ns = 0;
  devcfg.spics_io_num = -1; // CS is driven manually, as required by QSPI
  devcfg.flags = SPI_DEVICE_HALFDUPLEX;
  devcfg.queue_size = 1;
  devcfg.pre_cb = nullptr;
  devcfg.post_cb = nullptr;

  ret = spi_bus_add_device(_host, &devcfg, &_handle);
  if (ret != ESP_OK) {
    Serial.printf("##[ERROR]#\tNV3041A spi_bus_add_device failed: %d\n",
                  (int)ret);
    _handle = nullptr;
    spi_bus_free(_host);
    _busReady = false;
    return;
  }

  memset(&_tran, 0, sizeof(_tran));

  _buffer = (uint8_t *)heap_caps_aligned_alloc(
      16, NV3041A_MAX_PIXELS * sizeof(uint16_t), MALLOC_CAP_DMA);
  if (!_buffer) {
    Serial.println("##[ERROR]#\tNV3041A DMA buffer allocation failed");
    spi_bus_remove_device(_handle);
    _handle = nullptr;
    spi_bus_free(_host);
    _busReady = false;
    return;
  }

  if (_rstPin >= 0) {
    pinMode(_rstPin, OUTPUT);
    digitalWrite(_rstPin, HIGH);
    delay(100);
    digitalWrite(_rstPin, LOW);
    delay(NV3041A_RST_DELAY);
    digitalWrite(_rstPin, HIGH);
    delay(NV3041A_RST_DELAY);
  } else {
    _writeCommand(NV3041A_SWRESET);
    delay(NV3041A_RST_DELAY);
  }

  for (uint16_t i = 0; i < sizeof(nv3041a_init) / sizeof(nv3041a_init[0]); i++) {
    uint8_t cmd = pgm_read_byte(&nv3041a_init[i].cmd);
    uint8_t data = pgm_read_byte(&nv3041a_init[i].data);
    _writeC8D8(cmd, data);
    if (cmd == NV3041A_SLPOUT) delay(NV3041A_SLPOUT_DELAY);
    if (cmd == NV3041A_DISPON) delay(100);
  }

  _width = NV3041A_TFTWIDTH;
  _height = NV3041A_TFTHEIGHT;
  rotation = 0;
  _curX = _curY = _curW = _curH = 0xFFFF;
}

void Adafruit_NV3041A::sendCommand(uint8_t cmd) { _writeCommand(cmd); }

void Adafruit_NV3041A::setRotation(uint8_t r) {
  Adafruit_GFX::setRotation(r);
  uint8_t madctl;
  switch (rotation) {
  case 1:
    madctl = NV3041A_MADCTL_MY | NV3041A_MADCTL_MV | NV3041A_MADCTL_RGB;
    break;
  case 2:
    madctl = NV3041A_MADCTL_RGB;
    break;
  case 3:
    madctl = NV3041A_MADCTL_MX | NV3041A_MADCTL_MV | NV3041A_MADCTL_RGB;
    break;
  default: // case 0
    madctl = NV3041A_MADCTL_MX | NV3041A_MADCTL_MY | NV3041A_MADCTL_RGB;
    break;
  }
  _writeC8D8(NV3041A_MADCTL, madctl);
  _curX = _curY = _curW = _curH = 0xFFFF;
}

void Adafruit_NV3041A::invertDisplay(bool i) {
  _writeCommand(i ? NV3041A_INVON : NV3041A_INVOFF);
}

void Adafruit_NV3041A::setAddrWindow(uint16_t x, uint16_t y, uint16_t w,
                                     uint16_t h) {
  if ((x != _curX) || (w != _curW)) {
    _curX = x;
    _curW = w;
    _writeC8D16D16(NV3041A_CASET, x, (uint16_t)(x + w - 1));
  }
  if ((y != _curY) || (h != _curH)) {
    _curY = y;
    _curH = h;
    _writeC8D16D16(NV3041A_RASET, y, (uint16_t)(y + h - 1));
  }
  _writeCommand(NV3041A_RAMWR);
}

void Adafruit_NV3041A::writePixels(uint16_t *colors, uint32_t len) {
  if (!_handle || !colors || !len) return;

  _csLow();
  bool firstSend = true;
  uint16_t *src = colors;
  uint32_t remaining = len;
  uint16_t *buf16 = (uint16_t *)_buffer;

  while (remaining) {
    uint32_t l = remaining > NV3041A_MAX_PIXELS ? NV3041A_MAX_PIXELS : remaining;
    if (firstSend) {
      _tran.base.flags = SPI_TRANS_MODE_QIO;
      _tran.base.cmd = 0x32;
      _tran.base.addr = 0x003C00;
      firstSend = false;
    } else {
      _tran.base.flags = SPI_TRANS_MODE_QIO | SPI_TRANS_VARIABLE_CMD |
                         SPI_TRANS_VARIABLE_ADDR | SPI_TRANS_VARIABLE_DUMMY;
    }
    for (uint32_t i = 0; i < l; i++) {
      buf16[i] = __builtin_bswap16(src[i]);
    }
    _tran.base.tx_buffer = _buffer;
    _tran.base.length = l * 16;
    _poll();
    src += l;
    remaining -= l;
  }
  _csHigh();
}

void Adafruit_NV3041A::writeColor(uint16_t color, uint32_t len) {
  if (!_handle || !len) return;

  uint16_t swapped = __builtin_bswap16(color);
  uint16_t *buf16 = (uint16_t *)_buffer;
  uint32_t fillCount = len > NV3041A_MAX_PIXELS ? NV3041A_MAX_PIXELS : len;
  for (uint32_t i = 0; i < fillCount; i++) buf16[i] = swapped;

  _csLow();
  bool firstSend = true;
  while (len) {
    uint32_t l = len > NV3041A_MAX_PIXELS ? NV3041A_MAX_PIXELS : len;
    if (firstSend) {
      _tran.base.flags = SPI_TRANS_MODE_QIO;
      _tran.base.cmd = 0x32;
      _tran.base.addr = 0x003C00;
      firstSend = false;
    } else {
      _tran.base.flags = SPI_TRANS_MODE_QIO | SPI_TRANS_VARIABLE_CMD |
                         SPI_TRANS_VARIABLE_ADDR | SPI_TRANS_VARIABLE_DUMMY;
    }
    _tran.base.tx_buffer = _buffer;
    _tran.base.length = l * 16;
    _poll();
    len -= l;
  }
  _csHigh();
}

void Adafruit_NV3041A::writePixel(int16_t x, int16_t y, uint16_t color) {
  if ((x < 0) || (x >= _width) || (y < 0) || (y >= _height)) return;
  setAddrWindow((uint16_t)x, (uint16_t)y, 1, 1);
  writeColor(color, 1);
}

void Adafruit_NV3041A::writeFillRect(int16_t x, int16_t y, int16_t w,
                                     int16_t h, uint16_t color) {
  if (w <= 0 || h <= 0) return;
  if (x < 0) {
    w += x;
    x = 0;
  }
  if (y < 0) {
    h += y;
    y = 0;
  }
  if (x >= _width || y >= _height) return;
  if (x + w > _width) w = _width - x;
  if (y + h > _height) h = _height - y;
  if (w <= 0 || h <= 0) return;
  setAddrWindow((uint16_t)x, (uint16_t)y, (uint16_t)w, (uint16_t)h);
  writeColor(color, (uint32_t)w * (uint32_t)h);
}

void Adafruit_NV3041A::writeFastHLine(int16_t x, int16_t y, int16_t w,
                                      uint16_t color) {
  writeFillRect(x, y, w, 1, color);
}

void Adafruit_NV3041A::writeFastVLine(int16_t x, int16_t y, int16_t h,
                                      uint16_t color) {
  writeFillRect(x, y, 1, h, color);
}

void Adafruit_NV3041A::drawPixel(int16_t x, int16_t y, uint16_t color) {
  startWrite();
  writePixel(x, y, color);
  endWrite();
}

void Adafruit_NV3041A::fillRect(int16_t x, int16_t y, int16_t w, int16_t h,
                                uint16_t color) {
  startWrite();
  writeFillRect(x, y, w, h, color);
  endWrite();
}

void Adafruit_NV3041A::fillScreen(uint16_t color) {
  fillRect(0, 0, _width, _height, color);
}

void Adafruit_NV3041A::drawFastHLine(int16_t x, int16_t y, int16_t w,
                                     uint16_t color) {
  startWrite();
  writeFastHLine(x, y, w, color);
  endWrite();
}

void Adafruit_NV3041A::drawFastVLine(int16_t x, int16_t y, int16_t h,
                                     uint16_t color) {
  startWrite();
  writeFastVLine(x, y, h, color);
  endWrite();
}

void Adafruit_NV3041A::drawRGBBitmap(int16_t x, int16_t y, uint16_t *pcolors,
                                     int16_t w, int16_t h) {
  if (!pcolors || w <= 0 || h <= 0) return;

  int32_t srcW = w;
  int32_t srcX = x;
  int32_t srcY = y;
  int32_t drawW = w;
  int32_t drawH = h;
  const uint16_t *src = pcolors;

  if (srcX < 0) {
    src -= srcX;
    drawW += srcX;
    srcX = 0;
  }
  if (srcY < 0) {
    src += (int32_t)(-srcY) * srcW;
    drawH += srcY;
    srcY = 0;
  }
  if (srcX >= _width || srcY >= _height) return;
  if (srcX + drawW > _width) drawW = _width - srcX;
  if (srcY + drawH > _height) drawH = _height - srcY;
  if (drawW <= 0 || drawH <= 0) return;

  startWrite();
  for (int32_t row = 0; row < drawH; row++) {
    setAddrWindow((uint16_t)srcX, (uint16_t)(srcY + row), (uint16_t)drawW, 1);
    writePixels((uint16_t *)(src + row * srcW), (uint32_t)drawW);
  }
  endWrite();
}
