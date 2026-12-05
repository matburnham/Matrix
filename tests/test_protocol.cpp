#include <assert.h>
#include <stdio.h>
#include <string>
#include "../Display/protocol.h"
#include "../Display/rotation.h"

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
  auto valid = [](int id) { return id < 10; };
  auto all = [](int) { return true; };
  Playlist a, b;
  assert(Playlist::parse("1,2:45,1,3", a, valid) && a.count == 4);
  assert(a.item[1].seconds == 45 && a.item[0].seconds == ENTRY_SECONDS);
  const char *bad[] = {"", ",", "1,", "10", "1:0", "1:601", "1:", "x", "1 2", "99999"};
  for (const char *s : bad) assert(!Playlist::parse(s, a, valid) && a.count == 4);
  std::string many = "1";
  for (int i = 1; i <= PLAYLIST_MAX; i++) many += ",1";
  assert(!Playlist::parse(many.c_str(), a, valid));
  a.advance(all);
  assert(a.id() == 2 && a.following(all) == 2);
  a.advance([](int id) { return id != 1; }); // skips what cannot be shown
  assert(a.id() == 3);
  a.advance([](int) { return false; });
  assert(a.id() == 3);
  assert(a.seek(2) && a.at == 1 && !a.seek(7));
  assert(Playlist::parse("1,2:45,1,3", b, valid) && !a.replace(b) && a.at == 1);
  assert(Playlist::parse("4,1,2,5", b, valid) && !a.replace(b) && a.id() == 2);
  assert(Playlist::parse("6,7", b, valid) && a.replace(b) && a.count == 2);

  assert(parseScroll("10") == 10 && parseScroll("25") == 25 && parseScroll("100") == 100);
  assert(parseScroll("9") == -1 && parseScroll("101") == -1 && parseScroll("") == -1);
  assert(parseScroll("2x") == -1 && parseScroll("00025") == -1);

  puts("protocol: all tests passed");
}
