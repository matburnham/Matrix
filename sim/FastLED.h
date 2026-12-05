// A stand-in for the parts of FastLED that the sketch and text libraries use.
// Colours and timing are close to, but not exactly, the real library's.
#pragma once
#include <math.h>
#include <algorithm>
#include "Arduino.h"
using std::min;
using std::max;

inline uint8_t qadd(int a, int b) { return a + b > 255 ? 255 : a + b; }

struct CHSV {
  uint8_t h, s, v;
  CHSV(uint8_t h, uint8_t s, uint8_t v) : h(h), s(s), v(v) {}
};

struct CRGB {
  uint8_t r, g, b;
  enum Colour : uint32_t {
    Black = 0, White = 0xFFFFFF, Red = 0xFF0000, Green = 0x008000,
    GhostWhite = 0xF8F8FF, Gray = 0x808080, DimGray = 0x696969
  };
  CRGB() : r(0), g(0), b(0) {}
  CRGB(uint8_t r, uint8_t g, uint8_t b) : r(r), g(g), b(b) {}
  CRGB(Colour c) : r(c >> 16), g(c >> 8), b(c) {}
  CRGB(const CHSV &c) { // FastLED's "rainbow" hues, which give yellow more room
    static const uint8_t hue[9][3] = {{255,0,0},{171,85,0},{171,171,0},{0,255,0},
      {0,171,85},{0,0,255},{85,0,171},{171,0,85},{255,0,0}};
    int i = c.h / 32, f = c.h % 32;
    int rgb[3];
    for (int k = 0; k < 3; k++) {
      int full = hue[i][k] + (hue[i + 1][k] - hue[i][k]) * f / 32;
      int washed = 255 - (255 - full) * c.s / 255;
      rgb[k] = washed * c.v / 255;
    }
    r = rgb[0]; g = rgb[1]; b = rgb[2];
  }
  CRGB &operator+=(const CRGB &o) { r = qadd(r, o.r); g = qadd(g, o.g); b = qadd(b, o.b); return *this; }
  CRGB &operator|=(const CRGB &o) { r = max(r, o.r); g = max(g, o.g); b = max(b, o.b); return *this; }
  CRGB &nscale8(uint8_t s) { r = r * (s + 1) >> 8; g = g * (s + 1) >> 8; b = b * (s + 1) >> 8; return *this; }
};

inline void fill_solid(CRGB *l, int n, const CRGB &c) { for (int i = 0; i < n; i++) l[i] = c; }
inline void fill_rainbow(CRGB *l, int n, uint8_t hue, uint8_t step) { for (int i = 0; i < n; i++, hue += step) l[i] = CHSV(hue, 240, 255); }
inline void fadeToBlackBy(CRGB *l, int n, uint8_t by) { for (int i = 0; i < n; i++) l[i].nscale8(255 - by); }

inline uint8_t random8() { return rand() & 255; }
inline uint8_t random8(int lim) { return rand() % lim; }
inline uint16_t random16(int lim) { return rand() % lim; }
inline int beatsin(int bpm, int lo, int hi) { double p = millis() / 60000.0 * bpm * 2 * M_PI; return lo + (int)((sin(p) + 1) / 2 * (hi - lo)); }
inline uint16_t beatsin16(int bpm, int lo, int hi) { return beatsin(bpm, lo, hi); }
inline uint8_t beatsin8(int bpm, int lo, int hi) { return beatsin(bpm, lo, hi); }
inline uint16_t lerp16by16(uint16_t a, uint16_t b, uint16_t f) { return a + (((uint32_t)(b - a) * f) >> 16); }

struct CRGBPalette16 { int unused; CRGBPalette16(int u) : unused(u) {} };
static const int PartyColors_p = 0;
inline CRGB ColorFromPalette(const CRGBPalette16 &, uint8_t index, uint8_t v) { return CHSV(index, 255, v); }

enum { OCTOWS2811 };
class CFastLED {
public:
  template <int T> void addLeds(CRGB *l, int perStrip) { leds = l; count = perStrip * 8; }
  void setBrightness(uint8_t b) { brightness = b; }
  uint8_t getBrightness() { return brightness; }
  void show();
  void delay(unsigned long ms);
private:
  CRGB *leds = nullptr;
  int count = 0;
  uint8_t brightness = 255;
};
extern CFastLED FastLED;

#define FASTLED_USING_NAMESPACE
#define EVERY_N_JOIN2(a, b) a##b
#define EVERY_N_JOIN(a, b) EVERY_N_JOIN2(a, b)
#define EVERY_N_MILLISECONDS(n) static unsigned long EVERY_N_JOIN(every, __LINE__) = 0; \
  if (millis() - EVERY_N_JOIN(every, __LINE__) >= (n) && (EVERY_N_JOIN(every, __LINE__) = millis(), true))
#define EVERY_N_SECONDS(n) EVERY_N_MILLISECONDS((n) * 1000UL)
