// Just enough of Arduino to run the Teensy sketch on a PC
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>

typedef uint8_t byte;
typedef uint8_t fract8;

unsigned long millis();
inline void delay(unsigned long) {} // only used for the start-up pause

class Stream {
public:
  virtual int available() { return 0; }
  virtual int read() { return -1; }
  void begin(long) {}
  virtual void emit(const std::string &) {}
  void print(const char *s) { pending += s; }
  void println(const char *s) { emit(pending + s); pending.clear(); }
  void println(int v) { println(std::to_string(v).c_str()); }
private:
  std::string pending;
};

// The USB port: only used for diagnostics, shown on stderr
class UsbSerial : public Stream {
  void emit(const std::string &s) override { fprintf(stderr, "teensy: %s\n", s.c_str()); }
};

// The link to the WiFi module: connected to this program's stdin and stdout
class LinkSerial : public Stream {
public:
  int available() override;
  int read() override;
  void emit(const std::string &s) override { printf("R %s\n", s.c_str()); fflush(stdout); }
};

extern UsbSerial Serial;
extern LinkSerial Serial1;
