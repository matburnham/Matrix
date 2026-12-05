// Runs the sketch, writing each frame to stdout and reading commands from stdin
#include <poll.h>
#include <time.h>
#include <unistd.h>
#include "FastLED.h"

void setup();
void loop();

UsbSerial Serial;
LinkSerial Serial1;
CFastLED FastLED;

unsigned long millis() {
  static time_t start = 0;
  timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  if (!start) start = t.tv_sec;
  return (t.tv_sec - start) * 1000UL + t.tv_nsec / 1000000;
}

static int held = -1;

int LinkSerial::available() {
  if (held >= 0) return 1;
  pollfd p = {0, POLLIN, 0};
  if (poll(&p, 1, 0) <= 0) return 0;
  unsigned char c;
  if (::read(0, &c, 1) != 1) exit(0); // the server has gone
  held = c;
  return 1;
}

int LinkSerial::read() {
  if (!available()) return -1;
  int c = held;
  held = -1;
  return c;
}

void CFastLED::show() {
  static unsigned long last = 0;
  if (millis() - last < 33) return;
  last = millis();
  printf("F %d ", brightness);
  for (int i = 0; i < count; i++) printf("%02x%02x%02x", leds[i].r, leds[i].g, leds[i].b);
  putchar('\n');
  fflush(stdout);
}

void CFastLED::delay(unsigned long ms) {
  show();
  usleep(ms * 1000);
}

int main() {
  setvbuf(stdin, nullptr, _IONBF, 0);
  setup();
  for (;;) loop();
}
