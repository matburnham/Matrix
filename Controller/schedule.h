// Display hours. Plain C++ so it can be tested on a PC (see tests/).
#pragma once
#include <math.h>

#define OFF_TIME (1 * 60)   // 1:00am, in minutes after midnight

// Where the sign is, for working out sunset. Central England by default;
// define these in secrets.h to be more exact.
#ifndef LATITUDE
#define LATITUDE  52.5
#endif
#ifndef LONGITUDE
#define LONGITUDE -1.9     // east is positive
#endif

// Sunset in minutes after midnight UTC, good to within a few minutes
// (NOAA's approximation). dayOfYear counts from 0. Not for polar latitudes.
inline int sunsetUtc(int dayOfYear, double latitude, double longitude) {
  const double rad = 3.14159265358979323846 / 180;
  double g = 360 * rad / 365 * (dayOfYear + 0.5);
  double eqTime = 229.18 * (0.000075 + 0.001868 * cos(g) - 0.032077 * sin(g)
                  - 0.014615 * cos(2 * g) - 0.040849 * sin(2 * g));
  double decl = 0.006918 - 0.399912 * cos(g) + 0.070257 * sin(g)
                - 0.006758 * cos(2 * g) + 0.000907 * sin(2 * g)
                - 0.002697 * cos(3 * g) + 0.00148 * sin(3 * g);
  double hourAngle = acos(cos(90.833 * rad) / (cos(latitude * rad) * cos(decl))
                          - tan(latitude * rad) * tan(decl)) / rad;
  return (int)lround(720 - 4 * (longitude - hourAngle) - eqTime);
}

// On from sunset until OFF_TIME. Times are local, in minutes after midnight.
inline bool scheduledOn(int now, int onTime) {
  return now >= onTime || now < OFF_TIME; // the window spans midnight
}

// Combines the schedule with a manual override from the web page. An override
// lasts until the schedule next changes.
struct PowerState {
  bool lastScheduled = true;
  int override_ = -1; // -1 none, 0 off, 1 on

  bool update(bool scheduled) {
    if (scheduled != lastScheduled) override_ = -1;
    lastScheduled = scheduled;
    return isOn();
  }
  void set(bool on) { override_ = on ? 1 : 0; }
  bool isOn() const { return override_ < 0 ? lastScheduled : override_ == 1; }
};
