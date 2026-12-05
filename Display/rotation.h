// What the sign rotates through. The WiFi module can send a different list, so
// order and timing can be changed without touching the Teensy. Plain C++ so it
// can be tested on a PC (see tests/).
#pragma once
#include <stdint.h>
#include <string.h>

#define PLAYLIST_MAX (96)
#define ENTRY_SECONDS (20)      // unless an entry says otherwise
#define ENTRY_SECONDS_MAX (600)
// Text and effects alternate, so a greeting is never far away
#define DEFAULT_PLAYLIST "1,2,0,3,1,4,0,5,1,6,0,7,1,8,0,9,1,10"

struct Playlist {
  struct Entry { uint8_t id; uint16_t seconds; };
  Entry item[PLAYLIST_MAX];
  int count = 0;
  int at = 0; // current entry

  // "<id>[:<seconds>],..." where valid() accepts each id. Leaves out untouched
  // if the list is not good.
  template <class Valid>
  static bool parse(const char *s, Playlist &out, Valid valid) {
    Playlist p;
    for (;;) {
      int id = number(s), seconds = ENTRY_SECONDS;
      if (*s == ':') {
        s++;
        seconds = number(s);
      }
      if (id < 0 || id > 255 || !valid(id) || seconds < 1 || seconds > ENTRY_SECONDS_MAX) return false;
      if (p.count == PLAYLIST_MAX) return false;
      p.item[p.count].id = (uint8_t)id;
      p.item[p.count++].seconds = (uint16_t)seconds;
      if (!*s) break;
      if (*s++ != ',') return false;
    }
    out = p;
    return true;
  }

  int id() const { return item[at].id; }
  unsigned long duration() const { return item[at].seconds * 1000UL; }

  // Move to the next entry which can be shown. Stays put if none can.
  template <class Usable>
  void advance(Usable usable) { at = following(usable); }

  template <class Usable>
  int following(Usable usable) const {
    for (int n = 1; n <= count; n++) {
      int i = (at + n) % count;
      if (usable(item[i].id)) return i;
    }
    return at;
  }

  // Move to the first entry for this id, looking forwards from the current one
  bool seek(int wanted) {
    for (int n = 0; n < count; n++) {
      int i = (at + n) % count;
      if (item[i].id == wanted) { at = i; return true; }
    }
    return false;
  }

  // Take on a new list, carrying on from what is showing if it is still there.
  // Returns true if what is showing changed.
  bool replace(const Playlist &p) {
    if (p.count == count) {
      bool same = true;
      for (int i = 0; i < count; i++)
        same = same && p.item[i].id == item[i].id && p.item[i].seconds == item[i].seconds;
      if (same) return false; // it is repeated regularly
    }
    int showing = count ? id() : -1;
    int was = at;
    *this = p;
    at = was < count ? was : 0;
    return !seek(showing);
  }

private:
  // Read a number of up to 4 digits, or -1
  static int number(const char *&s) {
    int v = 0, digits = 0;
    while (*s >= '0' && *s <= '9' && digits < 4) {
      v = v * 10 + (*s++ - '0');
      digits++;
    }
    return digits ? v : -1;
  }
};
