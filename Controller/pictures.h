// Turns a picture, typed as text, into the commands which send it to the
// Teensy. Plain C++ so it can be tested on a PC (see tests/). The format is
// described in README.md.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ui.h"

#define PICTURE_NAME      (23)
#define PICTURE_SOURCE    (8000)  // longest typed picture, to leave the D1 enough memory
#define PICTURE_KEYS      (32)    // colours in one picture
#define PICTURE_ANIMATION (32)    // frames in one picture
#define PICTURE_LONGEST   (2048)  // columns in one picture
#define PICTURE_CHUNK     (600)   // pixels per command
#define PICTURE_LINE      (PICTURE_CHUNK + 40)
#define SIGN_WIDTH        (107)

struct PictureInfo {
  char name[PICTURE_NAME + 1];
  int width, frames;
  bool rotate;   // part of the rotation
  int seconds;   // for how long each time
  uint32_t hash; // as the Teensy reports it

  long size() const { return (long)width * 8 * frames; }
};

// The first line of a stored picture, which the Teensy ignores
inline void pictureHeader(const PictureInfo &p, char *out, size_t cap) {
  snprintf(out, cap, "#pic %08lx %d %d %d %d %s", (unsigned long)p.hash, p.width, p.frames,
           p.rotate ? 1 : 0, p.seconds, p.name);
}

inline bool parsePictureHeader(const char *line, PictureInfo &p) {
  unsigned long hash;
  int rotate, len = 0;
  if (sscanf(line, "#pic %lx %d %d %d %d %n", &hash, &p.width, &p.frames, &rotate, &p.seconds, &len) != 5
      || !len) return false;
  p.hash = (uint32_t)hash;
  p.rotate = rotate != 0;
  snprintf(p.name, sizeof(p.name), "%s", line + len);
  return true;
}

class PictureConverter {
public:
  char error[80];

  // Check source and describe it, then pass each command for the Teensy to
  // emit. Returns false, with a reason in error, if the picture is no good;
  // nothing is emitted in that case.
  template <class Emit>
  bool convert(const char *source, int slot, PictureInfo &info, Emit emit) {
    error[0] = '\0';
    if (strlen(source) > PICTURE_SOURCE) return fail("Picture is too long", 0);
    if (!measure(source)) return false;

    strcpy(info.name, name);
    info.width = width;
    info.frames = frames;
    info.rotate = rotate;
    info.seconds = seconds ? seconds : usualSeconds();
    if (info.size() > PICTURE_SPACE) return fail("Picture is too big for the sign's memory", 0);

    uint32_t hash = 2166136261u;
    auto send = [&]() {
      for (const char *c = line; *c; c++) hash = (hash ^ (uint8_t)*c) * 16777619u;
      hash = (hash ^ '\n') * 16777619u;
      emit((const char *)line);
    };

    snprintf(line, sizeof(line), "I%d %d %d %c %d %d %d %c %d %d", slot, width, frames, motion,
             tile ? 1 : 0, speed, animate, background, haveX ? x : centred(), gap);
    send();

    for (int i = 0; i < keys; ) {
      int len = snprintf(line, sizeof(line), "IC%d", slot);
      for (int n = 0; n < 8 && i < keys; n++, i++) {
        len += snprintf(line + len, sizeof(line) - len, " %c%06lx%c", key[i],
                        (unsigned long)rgb[i], effect[i]);
      }
      send();
    }

    const char *at = source, *text;
    int length, frame = -1, row = 8;
    while (nextLine(at, text, length)) {
      if (row < 8) {
        int used = length;
        while (used > 0 && text[used - 1] == '.') used--; // clear anyway
        for (int from = 0; from < used; from += PICTURE_CHUNK) {
          int count = used - from < PICTURE_CHUNK ? used - from : PICTURE_CHUNK;
          int head = snprintf(line, sizeof(line), "ID%d %d %d %d ", slot, frame, row, from);
          memcpy(line + head, text + from, count);
          line[head + count] = '\0';
          send();
        }
        row++;
      } else if (is(text, length, "frame")) {
        frame++;
        row = 0;
      }
    }

    info.hash = hash;
    snprintf(line, sizeof(line), "IE%d %08lx", slot, (unsigned long)hash);
    emit((const char *)line);
    return true;
  }

private:
  char line[PICTURE_LINE];
  char name[PICTURE_NAME + 1];
  char motion, background;
  bool tile, rotate, haveX;
  int speed, animate, x, gap, seconds, width, frames, keys;
  char key[PICTURE_KEYS], effect[PICTURE_KEYS];
  uint32_t rgb[PICTURE_KEYS];

  bool fail(const char *why, int number) {
    if (number) snprintf(error, sizeof(error), "Line %d: %s", number, why);
    else snprintf(error, sizeof(error), "%s", why);
    return false;
  }

  // The next line, without trailing spaces
  static bool nextLine(const char *&at, const char *&text, int &length) {
    if (!*at) return false;
    text = at;
    while (*at && *at != '\n') at++;
    length = (int)(at - text);
    if (*at) at++;
    while (length > 0 && (text[length - 1] == ' ' || text[length - 1] == '\r' || text[length - 1] == '\t')) length--;
    return true;
  }

  static bool is(const char *text, int length, const char *word) {
    return (int)strlen(word) == length && memcmp(text, word, length) == 0;
  }

  static bool number(const char *s, int low, int high, int &out) {
    char *end;
    long v = strtol(s, &end, 10);
    if (end == s || *end || v < low || v > high) return false;
    out = (int)v;
    return true;
  }

  static bool yesNo(const char *s, bool &out) {
    if (strcmp(s, "yes") != 0 && strcmp(s, "no") != 0) return false;
    out = s[0] == 'y';
    return true;
  }

  // Look up s in a space separated list of words, giving the matching code
  static bool choose(const char *s, const char *words, const char *codes, char &out) {
    size_t len = strlen(s);
    for (int i = 0; *words; i++) {
      size_t n = strcspn(words, " ");
      if (n == len && memcmp(words, s, n) == 0) {
        out = codes[i];
        return true;
      }
      words += n;
      while (*words == ' ') words++;
    }
    return false;
  }

  // First pass: read the settings and colours, and check the pixels
  bool measure(const char *source) {
    strcpy(name, "Picture");
    motion = 's';
    background = 'n';
    tile = haveX = false;
    rotate = true;
    speed = 50;
    animate = 500;
    x = gap = seconds = width = frames = keys = 0;
    bool used[128] = {};

    const char *at = source, *text;
    int length, n = 0, row = 8;
    while (nextLine(at, text, length)) {
      n++;
      if (row < 8) { // pixels
        if (length > PICTURE_LONGEST) return fail("row is too long", n);
        for (int i = 0; i < length; i++) {
          if (text[i] <= ' ' || text[i] > '~') return fail("rows may not contain spaces or accents", n);
          used[(int)text[i]] = true;
        }
        if (length > width) width = length;
        row++;
        continue;
      }
      if (!length || (length > 1 && text[0] == '/' && text[1] == '/')) continue;
      if (is(text, length, "frame")) {
        if (frames == PICTURE_ANIMATION) return fail("too many frames", n);
        frames++;
        row = 0;
        continue;
      }

      char copy[64];
      if (length >= (int)sizeof(copy)) return fail("not understood", n);
      memcpy(copy, text, length);
      copy[length] = '\0';
      char *value = strchr(copy, ' ');
      if (!value) return fail("not understood (is a frame more than 8 rows?)", n);
      *value++ = '\0';
      while (*value == ' ') value++;

      bool good;
      if (strcmp(copy, "name") == 0) {
        int len = 0;
        for (const char *c = value; *c && len < PICTURE_NAME; c++)
          if (*c >= ' ' && *c <= '~') name[len++] = *c;
        name[len] = '\0';
        good = len > 0;
      } else if (strcmp(copy, "move") == 0) {
        good = choose(value, "still left right up down bounce", "slrudb", motion);
      } else if (strcmp(copy, "background") == 0) {
        good = choose(value, "none snow stars trail fireworks", "nstrf", background);
      } else if (strcmp(copy, "tile") == 0) {
        good = yesNo(value, tile);
      } else if (strcmp(copy, "rotate") == 0) {
        good = yesNo(value, rotate);
      } else if (strcmp(copy, "speed") == 0) {
        good = number(value, 10, 10000, speed);
      } else if (strcmp(copy, "animate") == 0) {
        good = number(value, 0, 60000, animate);
      } else if (strcmp(copy, "x") == 0) {
        good = haveX = number(value, -PICTURE_LONGEST, PICTURE_LONGEST, x);
      } else if (strcmp(copy, "gap") == 0) {
        good = number(value, 0, PICTURE_LONGEST, gap);
      } else if (strcmp(copy, "seconds") == 0) {
        good = number(value, 1, 600, seconds);
      } else if (strcmp(copy, "colour") == 0 || strcmp(copy, "color") == 0) {
        good = colour(value);
      } else {
        good = false;
      }
      if (!good) return fail("not understood", n);
    }
    if (!frames) return fail("There is no \"frame\" line", 0);
    if (row < 8) return fail("The last frame needs 8 rows", 0);
    if (!width) return fail("The picture is empty", 0);
    for (int c = '!'; c <= '~'; c++) {
      if (used[c] && c != '.' && !memchr(key, c, keys)) {
        snprintf(error, sizeof(error), "No colour given for '%c'", c);
        return false;
      }
    }
    return true;
  }

  // <key> <rrggbb> [twinkle|flicker|hue|blink|blink2]
  bool colour(const char *s) {
    char c = s[0];
    if (c <= ' ' || c > '~' || c == '.' || s[1] != ' ' || keys == PICTURE_KEYS || memchr(key, c, keys)) return false;
    s += 2;
    while (*s == ' ') s++;
    if (strspn(s, "0123456789abcdefABCDEF") != 6) return false;
    key[keys] = c;
    rgb[keys] = (uint32_t)strtoul(s, NULL, 16);
    effect[keys] = '-';
    s += 6;
    if (*s) {
      if (*s != ' ') return false;
      while (*s == ' ') s++;
      if (!choose(s, "twinkle flicker hue blink blink2", "tfhbc", effect[keys])) return false;
    }
    keys++;
    return true;
  }

  int centred() const { return tile ? 0 : (SIGN_WIDTH - width) / 2; }

  // About 20 seconds, but whole passes for something crossing the sign
  int usualSeconds() const {
    if (tile || (motion != 'l' && motion != 'r')) return 20;
    long pass = (long)(SIGN_WIDTH + width) * speed; // milliseconds
    long passes = (20000 + pass / 2) / pass;
    long total = ((passes < 1 ? 1 : passes) * pass + 999) / 1000;
    return total > 600 ? 600 : (int)total;
  }
};
