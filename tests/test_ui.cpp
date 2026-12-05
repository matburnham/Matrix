#include <assert.h>
#include <stdio.h>
#include <string>
#include "../Controller/ui.h"
#include "../Display/protocol.h"
#include "../Controller/calendar.h"
#define FONT_PROPORTIONAL 0x80
#include "../Display/FontSign.h"
#include "../Display/santa.h"
#include "../Display/rotation.h"

int main() {
  static_assert(PATTERNS == PATTERN_COUNT, "both boards must list the same patterns");
  static_assert(ROTATING == ROTATION_COUNT, "both boards must rotate the same patterns");

  static History h;
  h.add("");
  assert(h.count == 0);
  h.add("a"); h.add("b"); h.add("c");
  assert(h.count == 3 && std::string(h.item[0]) == "c" && std::string(h.item[2]) == "a");
  h.add(h.item[2]); // re-sending moves to the top without duplicating
  assert(h.count == 3 && std::string(h.item[0]) == "a" && std::string(h.item[1]) == "c" && std::string(h.item[2]) == "b");
  h.add("d"); h.add("e"); h.add("f");
  assert(h.count == HISTORY_SIZE && std::string(h.item[0]) == "f" && std::string(h.item[4]) == "c");
  h.add(std::string(1000, 'x').c_str());
  assert(std::string(h.item[0]).size() == MESSAGE_SIZE - 1);

  assert(h.remove("e") && h.count == HISTORY_SIZE - 1 && std::string(h.item[2]) == "d");
  assert(!h.remove("e") && h.count == HISTORY_SIZE - 1);
  while (h.count) assert(h.remove(h.item[h.count - 1]));
  h.add((std::string(MESSAGE_SIZE - 2, 'x') + "\xc3\xa9").c_str()); // no half characters
  assert(std::string(h.item[0]) == std::string(MESSAGE_SIZE - 2, 'x'));
  h.add("caf\xc3\xa9");
  assert(std::string(h.item[0]) == "caf\xc3\xa9");

  int seconds[PICTURES_MAX] = {};
  seconds[3] = 30;
  std::string command;
  addPlaylist(command, seconds);
  int order[ROTATING + PICTURES_MAX];
  const int expected[] = {1, 2, 0, 3, 4, 5, 6, 7, 8, 9, 10, PICTURE_ID + 3};
  assert(playlistOrder(command.c_str(), order) == 12);
  assert(memcmp(order, expected, sizeof(expected)) == 0);

  Report r;
  assert(parseReport("!e430b9a r 0 1", r) && r.mode == 'r' && r.current == 0 && r.next == 1);
  assert(parseReport("!e430b9a-dirty t -1 3", r) && std::string(r.version) == "e430b9a-dirty");
  assert(!parseReport("HWSERIAL init", r));
  assert(!parseReport("!abc x 0 1", r));
  assert(!parseReport("!abc r 14 1", r));
  assert(!parseReport("!abc r 0 11", r));
  assert(parseReport("!abc r 4 5 123 w", r) && r.uptime == 123 && r.watchdog);
  assert(parseReport("!abc r 4 5 7 -", r) && r.uptime == 7 && !r.watchdog);
  assert(!parseReport("!abc r 0", r));

  // each showing of the greeting is followed by a move to the next one
  GreetingTurn turn;
  const char *seen[] = {"!a r 1 2", "!a r 1 2", "!a r 2 0", "!a r 0 3", "!a r 1 4", "!a t -1 3", "!a h 1 3"};
  for (const char *s : seen) { assert(parseReport(s, r)); turn.saw(r); }
  assert(turn.index == 2);

  // the default rotation holds every pattern that can rotate, alternating with text
  Playlist list;
  assert(Playlist::parse(DEFAULT_PLAYLIST, list, [](int id) { return id < ROTATION_COUNT; }));
  bool found[ROTATION_COUNT] = {};
  for (int i = 0; i < list.count; i++) {
    found[list.item[i].id] = true;
    assert((list.item[i].id <= GREETING_PATTERN) == (i % 2 == 0));
  }
  for (bool f : found) assert(f);

  std::string j;
  addJson(j, "say \"hi\" \\ \x01");
  assert(j == "\"say \\\"hi\\\" \\\\ \\u0001\"");

  assert(parsePattern("0") == 0 && parsePattern("13") == 13);
  assert(parsePattern("14") == -1 && parsePattern("") == -1 && parsePattern("1x") == -1);
  assert(snowDimming(1) == 0 && snowDimming(DIM_FROM) == 0);
  assert(snowDimming(140) == 80);
  assert(snowDimming(255) == DIM_MOST);

  assert(textWidth(SignFontData, "", 0) == 0);
  assert(textWidth(SignFontData, "i", 1) == 1);
  assert(textWidth(SignFontData, "ii", 2) == 3);

  // the built-in greetings are short enough not to scroll in the new font
  const char *fixed[] = {"Merry Christmas", "Happy New Year!"};
  for (const char *s : fixed) assert(textWidth(SignFontData, s, strlen(s)) <= 107);
  for (int m = 1; m <= 12; m++)
    for (int d = 1; d <= 31; d++) {
      Greetings g = greetingsFor(m, d);
      for (int i = 0; i < g.count; i++) {
        int w = textWidth(SignFontData, g.text[i], strlen(g.text[i]));
        if (w > 107) printf("too wide (%d): %s\n", w, g.text[i]);
        assert(w <= 107);
      }
    }
  for (int f = 0; f < SANTA_FRAMES; f++)
    for (int row = 0; row < 8; row++) assert(strlen(SANTA[f][row]) == SANTA_WIDTH);
  puts("ui: all tests passed");
}
