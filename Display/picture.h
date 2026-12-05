// Pictures sent by the WiFi module, so new graphics need nothing new here.
// Plain C++ so it can be tested on a PC (see tests/). See Controller/README.md
// for the commands.
#pragma once
#include <stdio.h>
#include <string.h>
#include "protocol.h"

#define PICTURE_POOL    (16 * 1024) // bytes of pixels shared by all pictures
#define PICTURE_ROWS    (8)
#define PICTURE_WIDTH   (2048)
#define PICTURE_FRAMES  (32)
#define PICTURE_COLOURS (32)

struct PictureColour {
  char key;    // the character which stands for it in the pixels
  uint8_t r, g, b;
  char effect; // - steady, t twinkle, f flicker, h changing hue, b blink, c blink alternately
};

struct Picture {
  bool used;        // has space in the pool
  bool ready;       // has arrived complete
  uint16_t width;
  uint8_t frames;
  char motion;      // s still, l left, r right, u up, d down, b bounce
  uint8_t tile;     // repeat across the sign
  uint16_t speed;   // milliseconds to move one pixel
  uint16_t animate; // milliseconds per frame, 0 to stay on the first
  char background;  // n none, s snow, t stars, r sparkle trail, f fireworks
  int16_t x;        // position from the left, when not moving across
  uint16_t gap;     // space between repeats when tiled
  uint8_t colours;
  PictureColour colour[PICTURE_COLOURS];
  uint32_t offset;  // start of the pixels in the pool
  uint32_t hash;    // of the commands which sent it

  uint32_t size() const { return (uint32_t)width * PICTURE_ROWS * frames; }
};

// FNV-1a, over each line and its end
inline uint32_t pictureHash(uint32_t h, const char *line) {
  for (; *line; line++) h = (h ^ (uint8_t)*line) * 16777619u;
  return (h ^ '\n') * 16777619u;
}
#define PICTURE_HASH_START (2166136261u)

class PictureStore {
public:
  Picture slot[PICTURE_SLOTS] = {};

  bool ready(int n) const { return n >= 0 && n < PICTURE_SLOTS && slot[n].ready; }

  // The characters of one row of one frame
  const char *row(int n, int frame, int y) const {
    const Picture &p = slot[n];
    return pool + p.offset + ((uint32_t)frame * PICTURE_ROWS + y) * p.width;
  }

  const PictureColour *find(int n, char key) const {
    const Picture &p = slot[n];
    for (int i = 0; i < p.colours; i++)
      if (p.colour[i].key == key) return &p.colour[i];
    return NULL;
  }

  void remove(int n) {
    Picture &p = slot[n];
    if (n == pending) pending = -1;
    if (!p.used) return;
    uint32_t size = p.size(), end = p.offset + size;
    memmove(pool + p.offset, pool + end, used - end); // close the gap
    used -= size;
    for (int i = 0; i < PICTURE_SLOTS; i++)
      if (slot[i].used && slot[i].offset > p.offset) slot[i].offset -= size;
    memset(&p, 0, sizeof(p));
  }

  // Obey a line starting 'I'. Returns false if it is no good. changed is set
  // when the pictures held are different afterwards.
  bool command(const char *line, bool &changed) {
    changed = false;
    if (line[0] != 'I') return false;
    char kind = line[1];
    const char *s = line + 2;
    if (kind >= '0' && kind <= '9') return begin(line, changed);
    if (kind == 'X') {
      if (strcmp(s, "*") == 0) {
        for (int i = 0; i < PICTURE_SLOTS; i++) remove(i);
      } else {
        int n, len = 0;
        if (sscanf(s, "%d%n", &n, &len) != 1 || s[len] || n < 0 || n >= PICTURE_SLOTS) return false;
        remove(n);
      }
      changed = true;
      return true;
    }
    int n, len = 0;
    if (sscanf(s, "%d%n", &n, &len) != 1 || n != pending || n < 0 || s[len] != ' ') return false;
    s += len + 1;
    if (kind == 'C') return colours(line, s);
    if (kind == 'D') return data(line, s);
    if (kind == 'E') return finish(s, changed);
    return false;
  }

private:
  char pool[PICTURE_POOL];
  uint32_t used = 0;
  int pending = -1;   // slot still arriving
  uint32_t running = 0; // its hash so far

  // I<slot> <width> <frames> <motion> <tile> <speed> <animate> <background> <x> <gap>
  bool begin(const char *line, bool &changed) {
    int n, width, frames, tile, speed, animate, x, gap, len = 0;
    char motion, background;
    if (sscanf(line + 1, "%d %d %d %c %d %d %d %c %d %d%n", &n, &width, &frames, &motion,
               &tile, &speed, &animate, &background, &x, &gap, &len) != 10 || line[1 + len]) return false;
    if (n < 0 || n >= PICTURE_SLOTS || width < 1 || width > PICTURE_WIDTH ||
        frames < 1 || frames > PICTURE_FRAMES || !strchr("slrudb", motion) || tile < 0 || tile > 1 ||
        speed < 10 || speed > 10000 || animate < 0 || animate > 60000 ||
        !strchr("nstrf", background) || x < -PICTURE_WIDTH || x > PICTURE_WIDTH ||
        gap < 0 || gap > PICTURE_WIDTH) return false;
    if (pending >= 0) remove(pending); // one at a time
    changed = slot[n].ready;
    remove(n);
    uint32_t size = (uint32_t)width * PICTURE_ROWS * frames;
    if (size > PICTURE_POOL - used) return false;

    Picture &p = slot[n];
    p.used = true;
    p.width = width;
    p.frames = frames;
    p.motion = motion;
    p.tile = tile;
    p.speed = speed;
    p.animate = animate;
    p.background = background;
    p.x = x;
    p.gap = gap;
    p.offset = used;
    memset(pool + used, '.', size);
    used += size;
    pending = n;
    running = pictureHash(PICTURE_HASH_START, line);
    return true;
  }

  // IC<slot> <key><rrggbb><effect> ...
  bool colours(const char *line, const char *s) {
    Picture &p = slot[pending];
    for (;;) {
      PictureColour c;
      unsigned int rgb;
      int len = 0;
      c.key = s[0];
      if (c.key <= ' ' || c.key > '~' || c.key == '.') return false;
      // exactly six digits: some of the effect letters look like more
      if (strspn(s + 1, "0123456789abcdefABCDEF") < 6 || sscanf(s + 1, "%6x%n", &rgb, &len) != 1) return false;
      c.r = rgb >> 16;
      c.g = rgb >> 8;
      c.b = rgb;
      c.effect = s[7];
      if (!c.effect || !strchr("-tfhbc", c.effect) || p.colours == PICTURE_COLOURS) return false;
      p.colour[p.colours++] = c;
      s += 8;
      if (!*s) break;
      if (*s++ != ' ') return false;
    }
    running = pictureHash(running, line);
    return true;
  }

  // ID<slot> <frame> <row> <column> <pixels>
  bool data(const char *line, const char *s) {
    Picture &p = slot[pending];
    int frame, y, x, len = 0;
    if (sscanf(s, "%d %d %d %n", &frame, &y, &x, &len) != 3 || !len) return false;
    size_t count = strlen(s + len);
    if (frame < 0 || frame >= p.frames || y < 0 || y >= PICTURE_ROWS ||
        x < 0 || x >= p.width || count > (size_t)(p.width - x)) return false;
    memcpy(pool + p.offset + ((uint32_t)frame * PICTURE_ROWS + y) * p.width + x, s + len, count);
    running = pictureHash(running, line);
    return true;
  }

  // IE<slot> <hash>. Anything lost or damaged on the way shows up here.
  bool finish(const char *s, bool &changed) {
    unsigned int hash;
    int len = 0, n = pending;
    changed = true;
    if (sscanf(s, "%8x%n", &hash, &len) != 1 || s[len] || hash != running) {
      remove(n);
      return false;
    }
    slot[n].hash = hash;
    slot[n].ready = true;
    pending = -1;
    return true;
  }
};
