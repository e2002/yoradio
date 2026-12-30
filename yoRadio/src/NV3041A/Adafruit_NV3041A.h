#ifndef _ADAFRUIT_NV3041AH_
#define _ADAFRUIT_NV3041AH_

#include <Arduino.h>
#include <Adafruit_GFX.h>
#include <driver/spi_master.h>

/******************************/
#define NV3041A_TFTWIDTH 480
#define NV3041A_TFTHEIGHT 272

#define NV3041A_RST_DELAY 120    ///< delay ms wait for reset finish
#define NV3041A_SLPIN_DELAY 120  ///< delay ms wait for sleep in finish
#define NV3041A_SLPOUT_DELAY 120 ///< delay ms wait for sleep out finish

#define NV3041A_NOP 0x00
#define NV3041A_SWRESET 0x01

#define NV3041A_SLPIN 0x10
#define NV3041A_SLPOUT 0x11

#define NV3041A_INVOFF 0x20
#define NV3041A_INVON 0x21
#define NV3041A_DISPOFF 0x28
#define NV3041A_DISPON 0x29

#define NV3041A_CASET 0x2A
#define NV3041A_RASET 0x2B
#define NV3041A_RAMWR 0x2C

#define NV3041A_MADCTL 0x36
#define NV3041A_COLMOD 0x3A

#define NV3041A_MADCTL_MY 0x80
#define NV3041A_MADCTL_MX 0x40
#define NV3041A_MADCTL_MV 0x20
#define NV3041A_MADCTL_ML 0x10
#define NV3041A_MADCTL_RGB 0x00

/* Default wiring of the JC4827W543C / ESP32-S3-4827S043C 4.3" board. */
#define NV3041A_BOARD_CS 45
#define NV3041A_BOARD_SCK 47
#define NV3041A_BOARD_D0 21
#define NV3041A_BOARD_D1 48
#define NV3041A_BOARD_D2 40
#define NV3041A_BOARD_D3 39

/*
 * The board SD card (and VS1053 in that configuration) use the Arduino
 * default SPI bus (FSPI = SPI2_HOST on ESP32-S3).  Keep the LCD on the
 * other general purpose SPI controller (SPI3_HOST / HSPI) so both buses
 * can run at the same time.  Override before including this header if a
 * different host is needed.
 */
#ifndef NV3041A_DEFAULT_SPI_HOST
#if defined(CONFIG_IDF_TARGET_ESP32S3)
#define NV3041A_DEFAULT_SPI_HOST SPI3_HOST
#else
#define NV3041A_DEFAULT_SPI_HOST HSPI_HOST
#endif
#endif

#ifndef NV3041A_SPI_FREQ
#define NV3041A_SPI_FREQ 32000000UL
#endif

#define NV3041A_MAX_PIXELS 1024

// Color definitions
#define NV3041A_BLACK 0x0000       ///<   0,   0,   0
#define NV3041A_NAVY 0x000F        ///<   0,   0, 123
#define NV3041A_DARKGREEN 0x03E0   ///<   0, 125,   0
#define NV3041A_DARKCYAN 0x03EF    ///<   0, 125, 123
#define NV3041A_MAROON 0x7800      ///< 123,   0,   0
#define NV3041A_PURPLE 0x780F      ///< 123,   0, 123
#define NV3041A_OLIVE 0x7BE0       ///< 123, 125,   0
#define NV3041A_LIGHTGREY 0xC618   ///< 198, 195, 198
#define NV3041A_DARKGREY 0x7BEF    ///< 123, 125, 123
#define NV3041A_BLUE 0x001F        ///<   0,   0, 255
#define NV3041A_GREEN 0x07E0       ///<   0, 255,   0
#define NV3041A_CYAN 0x07FF        ///<   0, 255, 255
#define NV3041A_RED 0xF800         ///< 255,   0,   0
#define NV3041A_MAGENTA 0xF81F     ///< 255,   0, 255
#define NV3041A_YELLOW 0xFFE0      ///< 255, 255,   0
#define NV3041A_WHITE 0xFFFF       ///< 255, 255, 255
#define NV3041A_ORANGE 0xFD20      ///< 255, 165,   0
#define NV3041A_GREENYELLOW 0xAFE5 ///< 173, 255,  41
#define NV3041A_PINK 0xFC18        ///< 255, 130, 198

/**************************************************************************/
/*!
    @brief  QSPI driver for NV3041A (ST3401A compatible) 480x272 TFT.
            Inherits from Adafruit_GFX and uses the ESP32-S3 SPI master
            driver in QIO mode.  No DC pin is needed: command/data
            selection is encoded in the QSPI transaction.
*/
/**************************************************************************/
class Adafruit_NV3041A : public Adafruit_GFX {
public:
  Adafruit_NV3041A(int8_t cs, int8_t sck, int8_t d0, int8_t d1, int8_t d2,
                   int8_t d3, int8_t rst = -1,
                   spi_host_device_t host = NV3041A_DEFAULT_SPI_HOST);
  explicit Adafruit_NV3041A(int8_t rst = -1,
                            spi_host_device_t host = NV3041A_DEFAULT_SPI_HOST);
  ~Adafruit_NV3041A();

  void begin(uint32_t freq = 0);
  bool initialized() const { return _handle != nullptr; }

  uint16_t color565(uint8_t r, uint8_t g, uint8_t b) {
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
  }

  void sendCommand(uint8_t cmd);
  void sendCommand(uint8_t cmd, uint8_t data) { _writeC8D8(cmd, data); }

  void setRotation(uint8_t r) override;
  void invertDisplay(bool i) override;

  void startWrite(void) override {}
  void endWrite(void) override {}

  void setAddrWindow(uint16_t x, uint16_t y, uint16_t w, uint16_t h);
  void writePixels(uint16_t *colors, uint32_t len);
  void writeColor(uint16_t color, uint32_t len);

  void writePixel(int16_t x, int16_t y, uint16_t color) override;
  void writeFillRect(int16_t x, int16_t y, int16_t w, int16_t h,
                     uint16_t color) override;
  void writeFastHLine(int16_t x, int16_t y, int16_t w, uint16_t color) override;
  void writeFastVLine(int16_t x, int16_t y, int16_t h, uint16_t color) override;

  void drawPixel(int16_t x, int16_t y, uint16_t color) override;
  void fillRect(int16_t x, int16_t y, int16_t w, int16_t h,
                uint16_t color) override;
  void fillScreen(uint16_t color) override;
  void drawFastHLine(int16_t x, int16_t y, int16_t w, uint16_t color) override;
  void drawFastVLine(int16_t x, int16_t y, int16_t h, uint16_t color) override;

  using Adafruit_GFX::drawRGBBitmap;
  void drawRGBBitmap(int16_t x, int16_t y, uint16_t *pcolors, int16_t w,
                     int16_t h);

private:
  int8_t _csPin, _sckPin, _d0Pin, _d1Pin, _d2Pin, _d3Pin, _rstPin;
  spi_host_device_t _host;
  spi_device_handle_t _handle = nullptr;
  spi_transaction_ext_t _tran;
  uint8_t *_buffer = nullptr;
  uint16_t _curX = 0xFFFF;
  uint16_t _curY = 0xFFFF;
  uint16_t _curW = 0xFFFF;
  uint16_t _curH = 0xFFFF;
  bool _busReady = false;

  void _csLow();
  void _csHigh();
  void _poll();
  void _writeCommand(uint8_t c);
  void _writeC8D8(uint8_t c, uint8_t d);
  void _writeC8D16D16(uint8_t c, uint16_t d1, uint16_t d2);
};

#endif // _ADAFRUIT_NV3041AH_
