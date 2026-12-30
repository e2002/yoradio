#ifndef yofont_h
#define yofont_h

#include <Arduino.h>
#include <Adafruit_GFX.h>

// 5x7 classic font renderer and UTF-8 -> selected display codepage converter.
// Font data lives in src/displays/fonts/glcd_cpXXXX.h (selected by DSP_CODEPAGE).

const uint8_t* yofontGlyph(uint8_t c);

void yofontDrawGlyph(Adafruit_GFX &gfx, const uint8_t *glyph,
                     int16_t x, int16_t y,
                     uint16_t color, uint16_t bg,
                     uint8_t size_x, uint8_t size_y);

size_t yofontWrite(Adafruit_GFX &gfx, uint8_t data,
                   int16_t &cursor_x, int16_t &cursor_y,
                   uint16_t textcolor, uint16_t textbgcolor,
                   uint8_t textsize_x, uint8_t textsize_y,
                   bool wrap, int16_t width);

char* yofontConvertUtf8(const char* str, bool uppercase, char* out, size_t outSize);

#endif // yofont_h
