#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "../MatrixWiFiSerial/schedule.h"

static bool near(int got, int hour, int minute) {
  return abs(got - (hour * 60 + minute)) <= 4;
}

int main() {
  // London sunsets (UTC), from published tables; day of year counts from 0
  assert(near(sunsetUtc(354, 51.5, -0.13), 15, 53)); // 21 December
  assert(near(sunsetUtc(171, 51.5, -0.13), 20, 21)); // 21 June
  assert(near(sunsetUtc(79, 51.5, -0.13), 18, 14));  // 21 March
  assert(near(sunsetUtc(304, 51.5, -0.13), 16, 35)); // 1 November
  // default location in December
  for (int d = 334; d < 365; d++) {
    int s = sunsetUtc(d, LATITUDE, LONGITUDE);
    assert(s >= 15 * 60 + 50 && s <= 16 * 60 + 8);
  }

  const int on = 15 * 60 + 55;
  assert(!scheduledOn(on - 1, on));
  assert(scheduledOn(on, on));
  assert(scheduledOn(23 * 60 + 59, on));
  assert(scheduledOn(0, on));
  assert(scheduledOn(59, on));
  assert(!scheduledOn(60, on));
  assert(!scheduledOn(12 * 60, on));

  PowerState p;
  assert(p.isOn());              // on until we know the time
  assert(!p.update(false));
  p.set(true);                   // manual on during the day
  assert(p.update(false));
  assert(p.update(true));        // evening: override dropped
  p.set(false);                  // manual off in the evening
  assert(!p.update(true));
  assert(!p.update(false));      // 1am
  assert(p.update(true));        // back on next evening
  puts("schedule: all tests passed");
}
