// What to say on which date. Plain C++ so it can be tested on a PC (see tests/).
// Greetings of up to about 17 characters sit in the middle of the sign; longer
// ones, up to 80, scroll.
#pragma once
#include <stdio.h>

#define MAX_GREETINGS (3)
#define GREETING_SIZE (81)

struct Greetings {
  char text[MAX_GREETINGS][GREETING_SIZE];
  int count = 0;

  void add(const char *s) {
    if (count < MAX_GREETINGS) snprintf(text[count++], GREETING_SIZE, "%s", s);
  }
};

// month is 1-12
inline Greetings greetingsFor(int month, int day) {
  Greetings g;
  char buf[32];

  if (month == 12 && day == 5) g.add("Fijne Sinterklaas");

  if (month == 12 && day <= 23) {
    snprintf(buf, sizeof(buf), "%d sleeps to Xmas", 25 - day);
    g.add(buf);
  }
  if (month == 12 && day == 24) {
    g.add("Christmas Eve!");
    g.add("1 sleep to Xmas");
  }
  if (month == 12 && day == 25) g.add("Happy Christmas!");
  if (month == 12 && day == 26) g.add("Happy Boxing Day");
  if (month == 12 && day == 31) g.add("New Year's Eve!");
  if (month == 1 && day == 1) g.add("Happy New Year!");

  // The twelve days of Christmas: 25 December to 5 January
  int nth = 0;
  if (month == 12 && day >= 25) nth = day - 24;
  if (month == 1 && day <= 5) nth = day + 7;
  if (nth) {
    const char *suffix = nth == 1 ? "st" : nth == 2 ? "nd" : nth == 3 ? "rd" : "th";
    snprintf(buf, sizeof(buf), "%d%s day of Xmas", nth, suffix);
    g.add(buf);
  }
  return g;
}

// Seconds left to count down if this is the last minute of the year, else 0
inline int newYearCountdown(int month, int day, int hour, int minute, int second) {
  if (month != 12 || day != 31 || hour != 23 || minute != 59) return 0;
  int left = 60 - second;
  return left > 0 && left <= 60 ? left : 0;
}
