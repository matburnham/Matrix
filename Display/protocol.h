// Serial protocol helpers. Plain C++ so they can be tested on a PC (see tests/).
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define LINE_LEN (800) // longest serial line, before text is converted to ASCII
#define TEXT_LEN (400) // longest scrolling message
#define PATTERN_COUNT (14) // patterns that can be selected
#define ROTATION_COUNT (11) // the first of these can be in the rotation
#define PICTURE_SLOTS (16) // pictures sent by the WiFi module
#define PICTURE_BASE (20)  // the pattern number of the first of them
#define SCROLL_MS (25)     // usual time for scrolling text to move one column
#define SCROLL_FASTEST (10)
#define SCROLL_SLOWEST (100)
#define GREETING_LEN (80) // longest greeting; those too wide for the sign scroll

// Collects characters from one serial port into lines.
struct LineReader {
  char buf[LINE_LEN + 1];
  size_t len = 0;

  // Returns true when buf holds a complete, non-empty line.
  // Over-long lines are truncated.
  bool push(char c) {
    if (c == '\r') return false;
    if (c == '\n') {
      buf[len] = '\0';
      bool complete = len > 0;
      len = 0;
      return complete;
    }
    if (len < LINE_LEN) buf[len++] = c;
    return false;
  }
};

// Convert UTF-8 to the printable ASCII the scroller can show. This matters
// because LEDText treats bytes with the top bit set as effect codes.
// Returns the number of bytes written to out (no terminator).
inline size_t sanitiseText(const char *in, unsigned char *out, size_t cap) {
  const unsigned char *p = (const unsigned char *)in;
  size_t n = 0;
  while (*p) {
    const char *add = NULL;
    char single[2] = {0, 0};
    if (*p >= 0x20 && *p <= 0x7e) {
      single[0] = (char)*p++;
      add = single;
    } else if (p[0] == 0xe2 && p[1] == 0x80 && p[2]) {
      // "smart" punctuation, as typed by phone keyboards
      switch (p[2]) {
        case 0x98: case 0x99: add = "'"; break;
        case 0x9c: case 0x9d: add = "\""; break;
        case 0x93: case 0x94: add = "-"; break;
        case 0xa6: add = "..."; break;
        default: add = "?"; break;
      }
      p += 3;
    } else if (*p >= 0xc0) {
      // any other multi-byte character, e.g. emoji
      p++;
      while ((*p & 0xc0) == 0x80) p++;
      add = "?";
    } else {
      p++; // control characters and stray bytes
      continue;
    }
    while (*add && n < cap) out[n++] = (unsigned char)*add++;
  }
  return n;
}

// How much to dim the snow behind text, as a fadeToBlackBy amount. Not at all
// at low brightness, where the flakes would vanish.
#define DIM_FROM (80)   // brightness at which dimming starts
#define DIM_FULL (200)  // brightness at which it reaches DIM_MOST
#define DIM_MOST (160)
inline uint8_t snowDimming(int brightness) {
  if (brightness <= DIM_FROM) return 0;
  if (brightness >= DIM_FULL) return DIM_MOST;
  return (uint8_t)((brightness - DIM_FROM) * DIM_MOST / (DIM_FULL - DIM_FROM));
}

// Width in pixels of text in an LEDText font up to 8 pixels wide, covering
// ASCII from the font's first character
inline int textWidth(const uint8_t *font, const char *s, size_t len) {
  bool proportional = font[0] & 0x80;
  int width = 0;
  for (size_t i = 0; i < len; i++) {
    int w = proportional ? font[4 + ((uint8_t)s[i] - font[2]) * (font[1] + 1)] : font[0];
    width += w + 1; // one column between characters
  }
  return width ? width - 1 : 0;
}

// Parse a pattern or picture number. Returns -1 if invalid.
inline int parsePattern(const char *s) {
  if (s[0] < '0' || s[0] > '9') return -1;
  int v = s[0] - '0';
  if (s[1]) {
    if (s[1] < '0' || s[1] > '9' || s[2]) return -1;
    v = v * 10 + (s[1] - '0');
  }
  bool picture = v >= PICTURE_BASE && v < PICTURE_BASE + PICTURE_SLOTS;
  return (v < PATTERN_COUNT || picture) ? v : -1;
}

// Parse a countdown of 1-99 seconds. Returns -1 if invalid.
inline int parseSeconds(const char *s) {
  if (s[0] < '0' || s[0] > '9') return -1;
  int v = s[0] - '0';
  if (s[1]) {
    if (s[1] < '0' || s[1] > '9' || s[2]) return -1;
    v = v * 10 + (s[1] - '0');
  }
  return v > 0 ? v : -1;
}

// Parse a scrolling time per column in milliseconds. Returns -1 if invalid.
inline int parseScroll(const char *s) {
  int v = 0, digits = 0;
  for (; *s >= '0' && *s <= '9' && digits < 4; s++, digits++) v = v * 10 + (*s - '0');
  return (!*s && v >= SCROLL_FASTEST && v <= SCROLL_SLOWEST) ? v : -1;
}

// Parse a brightness of 0-255. Returns -1 if invalid.
inline int parseBrightness(const char *s) {
  if (!*s) return -1;
  int v = 0;
  for (; *s; s++) {
    if (*s < '0' || *s > '9') return -1;
    v = v * 10 + (*s - '0');
    if (v > 255) return -1;
  }
  return v;
}
