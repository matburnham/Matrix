// Display hours. Plain C++ so it can be tested on a PC (see tests/).
#pragma once

#define ON_TIME  (16 * 60)  // 4:00pm, in minutes after midnight
#define OFF_TIME (1 * 60)   // 1:00am

inline bool scheduledOn(int hour, int minute) {
  int now = hour * 60 + minute;
  return now >= ON_TIME || now < OFF_TIME; // the window spans midnight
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
