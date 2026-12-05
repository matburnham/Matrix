#include <assert.h>
#include <stdio.h>
#include <string>
#include "../MatrixWiFiSerial/ui.h"
#include "../Matrix/protocol.h"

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

  Report r;
  assert(parseReport("!e430b9a r 0 1", r) && r.mode == 'r' && r.current == 0 && r.next == 1);
  assert(parseReport("!e430b9a-dirty t -1 3", r) && std::string(r.version) == "e430b9a-dirty");
  assert(!parseReport("HWSERIAL init", r));
  assert(!parseReport("!abc x 0 1", r));
  assert(!parseReport("!abc r 12 1", r));
  assert(!parseReport("!abc r 0 4", r));
  assert(!parseReport("!abc r 0", r));

  std::string j;
  addJson(j, "say \"hi\" \\ \x01");
  assert(j == "\"say \\\"hi\\\" \\\\ \\u0001\"");

  assert(parsePattern("0") == 0 && parsePattern("11") == 11);
  assert(parsePattern("12") == -1 && parsePattern("") == -1 && parsePattern("1x") == -1);
  puts("ui: all tests passed");
}
