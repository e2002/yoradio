#include "Arduino.h"
#include "../../core/options.h"
#include <pgmspace.h>
#include "yofont.h"

#ifndef PROGMEM
#define PROGMEM
#endif

#if DSP_CODEPAGE == DSP_CODEPAGE_CP1252
  #include "../fonts/glcd_cp1252.h"
#elif DSP_CODEPAGE == DSP_CODEPAGE_CP1250
  #include "../fonts/glcd_cp1250.h"
#elif DSP_CODEPAGE == DSP_CODEPAGE_CP1254
  #include "../fonts/glcd_cp1254.h"
#else
  #include "../fonts/glcd_cp1251.h"
#endif

const uint8_t* yofontGlyph(uint8_t c) {
  return &yofont_data[(uint16_t)c * 5U];
}

void yofontDrawGlyph(Adafruit_GFX &gfx, const uint8_t *glyph,
                     int16_t x, int16_t y,
                     uint16_t color, uint16_t bg,
                     uint8_t size_x, uint8_t size_y) {
  if (!glyph) return;
  if ((x >= gfx.width()) ||
      (y >= gfx.height()) ||
      ((x + 6 * size_x - 1) < 0) ||
      ((y + 8 * size_y - 1) < 0)) return;

  gfx.startWrite();
  int8_t rp = 0, rb = 0;
  for (int8_t i = 0; i < 5; i++, rp = 0, rb = 0) {
    uint8_t line = pgm_read_byte(glyph + i);
    for (int8_t j = 0; j < 8; j++, line >>= 1) {
      if (line & 1) {
        rp++;
        if (!(1 & (line >> 1)) || j == 7) {
          if (rp == 1 && size_x == 1 && size_y == 1) {
            gfx.writePixel(x + i, y + j, color);
          } else if (rp > 0) {
            gfx.writeFillRect(x + i * size_x, y + (j - (rp - 1)) * size_y,
                              size_x, size_y * rp, color);
          }
          rp = 0;
        }
      } else if (bg != color) {
        rb++;
        if ((1 & (line >> 1)) || j == 7) {
          if (rb == 1 && size_x == 1 && size_y == 1) {
            gfx.writePixel(x + i, y + j, bg);
          } else if (rb > 0) {
            gfx.writeFillRect(x + i * size_x, y + (j - (rb - 1)) * size_y,
                              size_x, size_y * rb, bg);
          }
          rb = 0;
        }
      }
    }
  }
  if (bg != color) {
    gfx.writeFillRect(x + 5 * size_x, y, size_x, 8 * size_y, bg);
  }
  gfx.endWrite();
}

size_t yofontWrite(Adafruit_GFX &gfx, uint8_t data,
                   int16_t &cursor_x, int16_t &cursor_y,
                   uint16_t textcolor, uint16_t textbgcolor,
                   uint8_t textsize_x, uint8_t textsize_y,
                   bool wrap, int16_t width) {
  uint8_t c = data;
  if (c == '\n') {
    cursor_x = 0;
    cursor_y += textsize_y * 8;
  } else if (c != '\r') {
    if (wrap && ((cursor_x + textsize_x * 6) > width)) {
      cursor_x = 0;
      cursor_y += textsize_y * 8;
    }
    yofontDrawGlyph(gfx, yofontGlyph(c), cursor_x, cursor_y,
                    textcolor, textbgcolor, textsize_x, textsize_y);
    cursor_x += textsize_x * 6;
  }
  return 1;
}

static int yofontMapCodepoint(uint16_t cp) {
  int lo = 0;
  int hi = (int)(sizeof(yofont_unicode) / sizeof(yofont_unicode[0])) - 1;
  while (lo <= hi) {
    int mid = (lo + hi) >> 1;
    uint16_t v = pgm_read_word(&yofont_unicode[mid]);
    if (v == cp) return (int)pgm_read_byte(&yofont_code[mid]);
    if (v < cp) lo = mid + 1;
    else hi = mid - 1;
  }
  return -1;
}

static const char* yofontFindTranslit(uint16_t cp) {
  int lo = 0;
  int hi = (int)(sizeof(yofont_cyr_unicode) / sizeof(yofont_cyr_unicode[0])) - 1;
  while (lo <= hi) {
    int mid = (lo + hi) >> 1;
    uint16_t v = pgm_read_word(&yofont_cyr_unicode[mid]);
    if (v == cp) return yofont_cyr_translit[mid];
    if (v < cp) lo = mid + 1;
    else hi = mid - 1;
  }
  return nullptr;
}

static bool yofontAppendChar(char* out, size_t outSize, size_t &pos, char c) {
  if (pos >= outSize - 1) return false;
  out[pos++] = c;
  return true;
}

static void yofontAppendAscii(char* out, size_t outSize, size_t &pos, const char* s, bool uppercase) {
  while (s && *s && pos < outSize - 1) {
    char c = *s++;
    if (uppercase && c >= 'a' && c <= 'z') c = (char)(c - 32);
    out[pos++] = c;
  }
}

static void yofontAppendFallback(uint16_t cp, bool uppercase, char* out, size_t outSize, size_t &pos) {
  if (cp == 0x00A0) {
    yofontAppendChar(out, outSize, pos, ' ');
    return;
  }
  if (cp == 0x00AD || cp == 0x200B || cp == 0xFEFF) return;

  if (cp >= 0x00C0 && cp <= 0x017F) {
    char c = (char)pgm_read_byte(&yofont_latin_fallback[cp - 0x00C0]);
    if (c) {
      if (uppercase && c >= 'a' && c <= 'z') c = (char)(c - 32);
      yofontAppendChar(out, outSize, pos, c);
      return;
    }
  }

  const char* tr = yofontFindTranslit(cp);
  if (tr) {
    yofontAppendAscii(out, outSize, pos, tr, uppercase);
    return;
  }

  switch (cp) {
    case 0x2013: case 0x2014: case 0x2212:
      yofontAppendChar(out, outSize, pos, '-'); return;
    case 0x2018: case 0x2019: case 0x201A: case 0x2032:
      yofontAppendChar(out, outSize, pos, '\''); return;
    case 0x201C: case 0x201D: case 0x201E: case 0x2033:
      yofontAppendChar(out, outSize, pos, '"'); return;
    case 0x2022: case 0x00B7:
      yofontAppendChar(out, outSize, pos, '*'); return;
    case 0x2026:
      yofontAppendAscii(out, outSize, pos, "...", false); return;
    case 0x00D7:
      yofontAppendChar(out, outSize, pos, 'x'); return;
    case 0x00F7:
      yofontAppendChar(out, outSize, pos, '/'); return;
    default:
      break;
  }
  yofontAppendChar(out, outSize, pos, '?');
}

char* yofontConvertUtf8(const char* str, bool uppercase, char* out, size_t outSize) {
  size_t pos = 0;
  if (!str || !out || outSize == 0) return out;
  const uint8_t* p = (const uint8_t*)str;
  while (*p && pos < outSize - 1) {
    uint32_t cp = 0xFFFD;
    uint8_t c = *p;
    if (c < 0x80) {
      cp = c;
      p++;
    } else if ((c & 0xE0) == 0xC0 && p[1]) {
      cp = ((uint32_t)(c & 0x1F) << 6) | (p[1] & 0x3F);
      p += 2;
    } else if ((c & 0xF0) == 0xE0 && p[1] && p[2]) {
      cp = ((uint32_t)(c & 0x0F) << 12) | ((uint32_t)(p[1] & 0x3F) << 6) | (p[2] & 0x3F);
      p += 3;
    } else if ((c & 0xF8) == 0xF0 && p[1] && p[2] && p[3]) {
      cp = ((uint32_t)(c & 0x07) << 18) | ((uint32_t)(p[1] & 0x3F) << 12) |
           ((uint32_t)(p[2] & 0x3F) << 6) | (p[3] & 0x3F);
      p += 4;
    } else {
      p++;
    }

    if (cp < 0x80) {
      char ch = (char)cp;
      if (uppercase && ch >= 'a' && ch <= 'z') ch = (char)(ch - 32);
      out[pos++] = ch;
      continue;
    }
    if (cp <= 0xFFFF) {
      int mapped = yofontMapCodepoint((uint16_t)cp);
      if (mapped >= 0) {
        uint8_t b = (uint8_t)mapped;
        if (uppercase) b = pgm_read_byte(&yofont_upper[b]);
        out[pos++] = (char)b;
        continue;
      }
    }
    yofontAppendFallback((cp <= 0xFFFF) ? (uint16_t)cp : 0xFFFD, uppercase, out, outSize, pos);
  }
  out[pos] = 0;
  return out;
}
