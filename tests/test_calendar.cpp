#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../MatrixWiFiSerial/calendar.h"
#include "../Matrix/protocol.h"

static bool has(int month, int day, const char *s) {
  Greetings g = greetingsFor(month, day);
  for (int i = 0; i < g.count; i++)
    if (strcmp(g.text[i], s) == 0) return true;
  return false;
}

int main() {
  assert(has(12, 5, "Fijne Sinterklaas"));
  assert(has(12, 5, "20 sleeps to Xmas"));
  assert(has(12, 1, "24 sleeps to Xmas"));
  assert(has(12, 23, "2 sleeps to Xmas"));
  assert(has(12, 24, "Christmas Eve!"));
  assert(has(12, 25, "Happy Christmas!"));
  assert(has(12, 25, "1st day of Xmas"));
  assert(has(12, 26, "Happy Boxing Day"));
  assert(has(12, 26, "2nd day of Xmas"));
  assert(has(12, 27, "3rd day of Xmas"));
  assert(has(12, 31, "7th day of Xmas"));
  assert(has(1, 1, "Happy New Year!"));
  assert(has(1, 5, "12th day of Xmas"));
  assert(greetingsFor(1, 6).count == 0);
  assert(greetingsFor(6, 1).count == 0);

  // everything must fit on the sign
  for (int m = 1; m <= 12; m++)
    for (int d = 1; d <= 31; d++) {
      Greetings g = greetingsFor(m, d);
      for (int i = 0; i < g.count; i++) assert(strlen(g.text[i]) <= GREETING_LEN);
    }
  assert(strlen("Fijne Sinterklaas") == 17); // longest, and not truncated

  assert(newYearCountdown(12, 31, 23, 59, 0) == 60);
  assert(newYearCountdown(12, 31, 23, 59, 59) == 1);
  assert(newYearCountdown(12, 31, 23, 58, 59) == 0);
  assert(newYearCountdown(1, 1, 0, 0, 0) == 0);

  assert(parseSeconds("60") == 60);
  assert(parseSeconds("1") == 1);
  assert(parseSeconds("0") == -1);
  assert(parseSeconds("100") == -1);
  assert(parseSeconds("") == -1);
  assert(parseSeconds("5x") == -1);
  puts("calendar: all tests passed");
}
