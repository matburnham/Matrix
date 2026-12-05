// Data behind the web page. Plain C++ so it can be tested on a PC (see tests/).
#pragma once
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

// The most recent messages, newest first
struct History {
  char item[HISTORY_SIZE][MESSAGE_SIZE];
  int count = 0;

  void add(const char *msg) {
    if (!*msg) return;
    char copy[MESSAGE_SIZE];
    snprintf(copy, sizeof(copy), "%s", msg); // msg may point into item
    int at = 0;
    while (at < count && strcmp(item[at], copy) != 0) at++;
    if (at == count) { // new message
      if (count < HISTORY_SIZE) count++;
      at = count - 1;
    }
    for (; at > 0; at--) memcpy(item[at], item[at - 1], MESSAGE_SIZE);
    memcpy(item[0], copy, MESSAGE_SIZE);
  }
};

// What the Teensy says it is doing:
// "!<version> <mode> <current> <next> <seconds since reset> <cause of reset>"
struct Report {
  char version[24];
  char mode;     // r rotating, h held, t message, c countdown, o off
  int current;   // pattern number, or -1
  int next;      // pattern that follows in the rotation
  unsigned long uptime; // seconds since it started
  bool watchdog; // its last reset was the watchdog's doing
};

inline bool parseReport(const char *line, Report &out) {
  Report r;
  char cause = '-';
  r.uptime = 0;
  int fields = sscanf(line, "!%23[0-9A-Za-z.-] %c %d %d %lu %c", r.version, &r.mode,
                      &r.current, &r.next, &r.uptime, &cause);
  if (fields < 4) return false; // older firmware sends only the first four
  r.watchdog = cause == 'w';
  if (!r.mode || !strchr("rhtco", r.mode)) return false;
  if (r.current < -1 || r.current >= PATTERNS || r.next < 0 || r.next >= ROTATING) return false;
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
