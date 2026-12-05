#include <assert.h>
#include <stdio.h>
#include "../MatrixWiFiSerial/schedule.h"

int main() {
  assert(!scheduledOn(15, 59));
  assert(scheduledOn(16, 0));
  assert(scheduledOn(23, 59));
  assert(scheduledOn(0, 0));
  assert(scheduledOn(0, 59));
  assert(!scheduledOn(1, 0));
  assert(!scheduledOn(12, 0));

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
