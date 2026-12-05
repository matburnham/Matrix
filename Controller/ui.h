// Data behind the web page. Plain C++ so it can be tested on a PC (see tests/).
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define HISTORY_SIZE (5)
#define MESSAGE_SIZE (400)

// In the same order as the Teensy's table. The first ROTATING ones can rotate.
static const char *const PATTERN_NAMES[] = {
  "Merry Christmas", "Greeting", "Santa", "Snow", "Fireworks",
  "Confetti", "Rainbow", "Glitter", "Sweep", "Juggle", "Pulse",
  "Flash", "White", "Clear"
};
#define PATTERNS ((int)(sizeof(PATTERN_NAMES) / sizeof(PATTERN_NAMES[0])))
#define ROTATING (11)
#define GREETING_PATTERN (1)
#define PICTURES_MAX (16)      // pictures the Teensy can hold
#define PICTURE_ID (20)        // the pattern number of the first of them
#define PICTURE_SPACE (16 * 1024L) // bytes of pixels the Teensy can hold

inline bool isPictureId(int id) { return id >= PICTURE_ID && id < PICTURE_ID + PICTURES_MAX; }

// The command setting the rotation: text alternating with the patterns that can
// rotate and then the pictures. seconds[slot] is 0 for pictures left out. With
// no pictures this matches the Teensy's own list.
template <class S>
void addPlaylist(S &out, const int seconds[PICTURES_MAX]) {
  out += 'R';
  char entry[24];
  int text = GREETING_PATTERN;
  const char *separator = "";
  for (int i = 2; i < ROTATING + PICTURES_MAX; i++) {
    if (i < ROTATING) {
      snprintf(entry, sizeof(entry), "%s%d,%d", separator, text, i);
    } else if (seconds[i - ROTATING]) {
      snprintf(entry, sizeof(entry), "%s%d,%d:%d", separator, text, PICTURE_ID + i - ROTATING,
               seconds[i - ROTATING]);
    } else {
      continue;
    }
    out += entry;
    separator = ",";
    text = text == GREETING_PATTERN ? 0 : GREETING_PATTERN;
  }
}

// The pattern numbers in a command from addPlaylist(), each once, in the order
// the rotation first shows them. Returns how many; ids needs room for
// ROTATING + PICTURES_MAX.
inline int playlistOrder(const char *playlist, int *ids) {
  int count = 0;
  const char *s = playlist + 1; // after the 'R'
  while (*s) {
    char *end;
    int id = (int)strtol(s, &end, 10);
    if (end == s) break;
    int i = 0;
    while (i < count && ids[i] != id) i++;
    if (i == count && count < ROTATING + PICTURES_MAX) ids[count++] = id;
    s = end;
    while (*s && *s != ',') s++; // past any ":<seconds>"
    if (*s) s++;
  }
  return count;
}

// Remove any UTF-8 character cut short at the end of s, which the web page
// could not send back unchanged
inline void trimPartial(char *s) {
  size_t len = strlen(s), at = len;
  while (at > 0 && len - at < 3 && ((unsigned char)s[at - 1] & 0xc0) == 0x80) at--;
  if (at == 0) return;
  unsigned char lead = s[at - 1];
  size_t need = lead >= 0xf0 ? 4 : lead >= 0xe0 ? 3 : lead >= 0xc0 ? 2 : 1;
  if (need > len - at + 1) s[at - 1] = '\0';
}

// The most recent messages, newest first
struct History {
  char item[HISTORY_SIZE][MESSAGE_SIZE];
  int count = 0;

  void add(const char *msg) {
    if (!*msg) return;
    char copy[MESSAGE_SIZE];
    snprintf(copy, sizeof(copy), "%s", msg); // msg may point into item
    trimPartial(copy);
    if (!*copy) return;
    int at = 0;
    while (at < count && strcmp(item[at], copy) != 0) at++;
    if (at == count) { // new message
      if (count < HISTORY_SIZE) count++;
      at = count - 1;
    }
    for (; at > 0; at--) memcpy(item[at], item[at - 1], MESSAGE_SIZE);
    memcpy(item[0], copy, MESSAGE_SIZE);
  }

  // Forget a message. Returns false if it was not there.
  bool remove(const char *msg) {
    int at = 0;
    while (at < count && strcmp(item[at], msg) != 0) at++;
    if (at == count) return false;
    for (count--; at < count; at++) memcpy(item[at], item[at + 1], MESSAGE_SIZE);
    return true;
  }
};

// What the Teensy says it is doing:
// "!<version> <mode> <current> <next> <seconds since reset> <cause of reset>
//  <slot>:<hash>,..." where the last lists the pictures it holds, or is "-"
struct Report {
  char version[24];
  char mode;     // r rotating, h held, t message, c countdown, o off
  int current;   // pattern number, or -1
  int next;      // pattern that follows in the rotation
  unsigned long uptime; // seconds since it started
  bool watchdog; // its last reset was the watchdog's doing
  bool holds[PICTURES_MAX];      // which pictures it has
  uint32_t hash[PICTURES_MAX];   // and which version of each
};

inline bool parseReport(const char *line, Report &out) {
  Report r;
  char cause = '-';
  r.uptime = 0;
  int pictures = 0; // where their list starts
  int fields = sscanf(line, "!%23[0-9A-Za-z.-] %c %d %d %lu %c %n", r.version, &r.mode,
                      &r.current, &r.next, &r.uptime, &cause, &pictures);
  if (fields < 4) return false; // older firmware sends only the first four
  r.watchdog = cause == 'w';
  if (!r.mode || !strchr("rhtco", r.mode)) return false;
  if (r.current < -1 || (r.current >= PATTERNS && !isPictureId(r.current))) return false;
  if ((r.next < 0 || r.next >= ROTATING) && !isPictureId(r.next)) return false;
  memset(r.holds, 0, sizeof(r.holds));
  memset(r.hash, 0, sizeof(r.hash));
  const char *s = pictures ? line + pictures : "-";
  while (*s && strcmp(s, "-") != 0) {
    int slot, len = 0;
    unsigned long hash;
    if (sscanf(s, "%d:%8lx%n", &slot, &hash, &len) != 2 || slot < 0 || slot >= PICTURES_MAX) return false;
    r.holds[slot] = true;
    r.hash[slot] = (uint32_t)hash;
    s += len;
    if (*s == ',') s++;
    else if (*s) return false;
  }
  out = r;
  return true;
}

// Gives each of the day's greetings its turn: move on whenever the sign finishes
// showing one while rotating
struct GreetingTurn {
  unsigned int index = 0;
  bool showing = false;

  void saw(const Report &r) {
    bool now = r.mode == 'r' && r.current == GREETING_PATTERN;
    if (showing && !now) index++;
    showing = now;
  }
};

// Append s to a String (or std::string) as a quoted JSON string
template <class S>
void addJson(S &out, const char *s) {
  out += '"';
  for (; *s; s++) {
    unsigned char c = (unsigned char)*s;
    if (c == '"' || c == '\\') {
      out += '\\';
      out += (char)c;
    } else if (c < 0x20) {
      char esc[8];
      snprintf(esc, sizeof(esc), "\\u%04x", c);
      out += esc;
    } else {
      out += (char)c;
    }
  }
  out += '"';
}
