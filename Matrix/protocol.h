// Serial protocol helpers. Plain C++ so they can be tested on a PC (see tests/).
#pragma once
#include <stddef.h>
#include <string.h>

#define LINE_LEN (800) // longest serial line, before text is converted to ASCII
#define TEXT_LEN (400) // longest scrolling message
#define PATTERN_COUNT (12) // patterns that can be selected
#define ROTATION_COUNT (4) // the first of these rotate
#define GREETING_LEN (17) // longest greeting that fits across the sign without scrolling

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

// Parse a pattern number. Returns -1 if invalid.
inline int parsePattern(const char *s) {
  if (s[0] < '0' || s[0] > '9') return -1;
  int v = s[0] - '0';
  if (s[1]) {
    if (s[1] < '0' || s[1] > '9' || s[2]) return -1;
    v = v * 10 + (s[1] - '0');
  }
  return v < PATTERN_COUNT ? v : -1;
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
