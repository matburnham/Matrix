#include <assert.h>
#include <stdio.h>
#include <string>
#include "../Display/protocol.h"

static std::string clean(const std::string &in, size_t cap = TEXT_LEN) {
  unsigned char out[TEXT_LEN];
  size_t n = sanitiseText(in.c_str(), out, cap);
  return std::string((char *)out, n);
}

static int feed(LineReader &r, const std::string &in, std::string &last) {
  int lines = 0;
  for (char c : in)
    if (r.push(c)) { lines++; last = r.buf; }
  return lines;
}

int main() {
  LineReader r;
  std::string last;
  assert(feed(r, "N\r\nTHello\r\n", last) == 2 && last == "THello");
  assert(feed(r, "\r\n\n", last) == 0);
  assert(feed(r, "TPart", last) == 0);
  assert(feed(r, "ial\n", last) == 1 && last == "TPartial");
  assert(feed(r, std::string(2000, 'a') + "\n", last) == 1 && last.size() == LINE_LEN);
  assert(feed(r, "N\n", last) == 1 && last == "N");

  assert(clean("Merry Christmas!") == "Merry Christmas!");
  assert(clean("It\xe2\x80\x99s \xe2\x80\x9chere\xe2\x80\x9d\xe2\x80\xa6") == "It's \"here\"...");
  assert(clean("A \xf0\x9f\x8e\x84 \xc2\xa3") == "A ? ?");
  assert(clean("a\tb\x01\x80" "c") == "abc");
  assert(clean("\xe2\x80") == "?");
  assert(clean(std::string(1000, 'x')).size() == TEXT_LEN);
  assert(clean("ab\xe2\x80\xa6", 3) == "ab.");

  assert(parseBrightness("0") == 0);
  assert(parseBrightness("255") == 255);
  assert(parseBrightness("256") == -1);
  assert(parseBrightness("99999999999999") == -1);
  assert(parseBrightness("") == -1);
  assert(parseBrightness("-1") == -1);
  assert(parseBrightness("3a") == -1);
  puts("protocol: all tests passed");
}
