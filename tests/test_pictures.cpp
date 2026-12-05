// A picture typed into the web page, through the D1 and into the Teensy
#include <assert.h>
#include <stdio.h>
#include <string>
#include <vector>
#include "../Controller/pictures.h"
#include "../Display/picture.h"
#include "../Display/rotation.h"

static PictureConverter converter;
static PictureStore store;

static std::vector<std::string> lines(const std::string &source, int slot, PictureInfo &info) {
  std::vector<std::string> out;
  bool good = converter.convert(source.c_str(), slot, info, [&](const char *l) { out.push_back(l); });
  if (!good) printf("%s\n", converter.error);
  assert(good);
  for (const std::string &l : out) assert(l.size() <= LINE_LEN);
  return out;
}

static bool obey(const std::vector<std::string> &all) {
  bool good = true, changed;
  for (const std::string &l : all) good = store.command(l.c_str(), changed) && good;
  return good;
}

static std::string refused(const std::string &source) {
  PictureInfo info;
  int emitted = 0;
  assert(!converter.convert(source.c_str(), 0, info, [&](const char *) { emitted++; }));
  assert(emitted == 0);
  return converter.error;
}

static std::string frame(const std::string &row) {
  std::string f = "frame\n";
  for (int i = 0; i < 8; i++) f += row + "\n";
  return f;
}

int main() {
  static_assert(PICTURES_MAX == PICTURE_SLOTS && PICTURE_ID == PICTURE_BASE, "boards disagree");
  static_assert(PICTURE_SPACE == PICTURE_POOL && PICTURE_KEYS == PICTURE_COLOURS, "boards disagree");
  static_assert(PICTURE_ANIMATION == PICTURE_FRAMES && PICTURE_LONGEST == PICTURE_WIDTH, "boards disagree");
  static_assert(PICTURE_ROWS == 8, "rows");
  static_assert(PICTURE_LINE <= LINE_LEN, "commands must fit a line");

  PictureInfo a, b, c;
  std::string tree = "// a comment\r\nname Tree\r\nmove left\r\nbackground snow\r\nrotate no\r\n"
                     "colour G 00A000\r\ncolour Y ffaa00 twinkle\r\n\r\n"
                     "frame\r\n..Y\r\n.G\r\nGGG\r\n...\r\n\r\n.G.\r\n.G\r\nGYG  \r\n" + frame("G.Y");
  std::vector<std::string> first = lines(tree, 3, a);
  assert(strcmp(a.name, "Tree") == 0 && a.width == 3 && a.frames == 2 && !a.rotate);
  assert(a.seconds == 22); // four passes of 110 columns at 50ms
  assert(obey(first) && store.ready(3) && store.slot[3].hash == a.hash);
  assert(store.slot[3].motion == 'l' && store.slot[3].background == 's' && store.slot[3].x == 52);
  assert(std::string(store.row(3, 0, 0), 3) == "..Y");
  assert(std::string(store.row(3, 0, 1), 3) == ".G.");
  assert(std::string(store.row(3, 0, 4), 3) == "..."); // a blank row
  assert(std::string(store.row(3, 1, 7), 3) == "G.Y");
  assert(store.find(3, 'Y')->effect == 't' && store.find(3, 'Y')->g == 0xaa && !store.find(3, '.'));

  // a wide picture arrives in pieces, and others survive its neighbours going
  std::string wide = "name Train\ntile yes\ncolour x 102030\ncolour y 405060\n" +
                     frame(std::string(350, 'x') + std::string(350, 'y'));
  std::vector<std::string> second = lines(wide, 0, b);
  assert(obey(second) && store.ready(0) && store.slot[0].tile && store.slot[0].x == 0 && b.seconds == 20);
  assert(std::string(store.row(0, 0, 7) + 349, 2) == "xy");
  std::string small = "name Dot\ncolour o ffffff blink2\nseconds 5\n" + frame("o");
  assert(obey(lines(small, 1, c)) && c.seconds == 5);
  bool changed;
  assert(store.command("IX3", changed) && changed && !store.ready(3));
  assert(std::string(store.row(0, 0, 7) + 349, 2) == "xy" && store.row(1, 0, 0)[0] == 'o');

  // anything lost or damaged on the way is noticed
  std::vector<std::string> lost = first;
  lost.erase(lost.begin() + 3);
  assert(!obey(lost) && !store.ready(3));
  std::vector<std::string> damaged = first;
  assert(damaged[2].back() == 'Y');
  damaged[2].back() = 'G';
  assert(!obey(damaged) && !store.ready(3));
  assert(obey(first) && store.ready(3) && store.ready(0) && store.ready(1));

  // every effect, including those whose letter is also a hex digit
  std::string effects = "colour a 111111\ncolour b 222222 twinkle\ncolour c 333333 flicker\n"
                        "colour d 444444 hue\ncolour e 555555 blink\ncolour f 666666 blink2\n" + frame("abcdef");
  PictureInfo e;
  assert(obey(lines(effects, 5, e)));
  for (int i = 0; i < 6; i++) assert(store.find(5, 'a' + i)->effect == "-tfhbc"[i]);

  // nonsense is refused without harm
  const char *bad[] = {"I", "I16 1 1 s 0 50 0 n 0 0", "I2 0 1 s 0 50 0 n 0 0", "I2 2049 1 s 0 50 0 n 0 0",
                       "I2 2048 2 s 0 50 0 n 0 0", "I2 1 1 q 0 50 0 n 0 0", "I2 1 1 s 0 5 0 n 0 0",
                       "I2 1 1 s 0 50 0 n 0 0 junk", "IC2 x000000-", "ID2 0 0 0 x", "IE2 0", "IX16", "IX", "IQ"};
  for (const char *l : bad) assert(!store.command(l, changed));
  assert(store.command("I2 4 1 s 0 50 0 n 0 0", changed));
  assert(!store.command("ID2 0 0 2 xxx", changed) && !store.command("ID2 0 8 0 x", changed));
  assert(!store.command("ID2 1 0 0 x", changed) && !store.command("IC2 .000000-", changed));
  assert(!store.command("IC2 x00000-", changed) && !store.command("IC2 x000000q", changed));
  assert(store.command("IX*", changed) && !store.ready(0) && !store.ready(1));

  assert(refused("").find("frame") != std::string::npos);
  assert(refused("frame\nx\n").find("8 rows") != std::string::npos);
  assert(refused(frame("x")) == "No colour given for 'x'");
  assert(refused("colour x ffffff\nmove sideways\n" + frame("x")).find("Line 2") == 0);
  assert(refused("colour x ffffff\n" + frame("x x")).find("spaces") != std::string::npos);
  assert(refused("colour x ffffff\n" + frame("x") + "x\n").find("Line 11") == 0);
  assert(refused("colour x fff\n" + frame("x")).find("Line 1") == 0);
  assert(refused(frame("")).find("empty") != std::string::npos);
  PictureInfo blank; // all clear is fine, to show just a background
  assert(obey(lines("background stars\n" + frame("."), 6, blank)));
  std::string huge = "colour x ffffff\n";
  for (int i = 0; i < 3; i++) huge += frame(std::string(700, 'x'));
  assert(refused(huge).find("too long") != std::string::npos);

  // the header of a stored picture reads back
  char header[80];
  pictureHeader(a, header, sizeof(header));
  PictureInfo again;
  assert(parsePictureHeader(header, again) && again.hash == a.hash && again.width == 3 &&
         again.frames == 2 && !again.rotate && again.seconds == 22 && strcmp(again.name, "Tree") == 0);

  // rotating pictures take their turn between text; both boards agree
  int seconds[PICTURES_MAX] = {};
  std::string r;
  addPlaylist(r, seconds);
  assert(r == std::string("R") + DEFAULT_PLAYLIST);
  for (int i = 0; i < PICTURES_MAX; i++) seconds[i] = 600;
  r.clear();
  addPlaylist(r, seconds);
  Playlist list;
  auto valid = [](int id) { return id < ROTATION_COUNT || (id >= PICTURE_BASE && id < PICTURE_BASE + PICTURE_SLOTS); };
  assert(r.size() <= LINE_LEN && Playlist::parse(r.c_str() + 1, list, valid));
  assert(list.count == 2 * (ROTATION_COUNT - 2 + PICTURE_SLOTS) && list.item[list.count - 1].id == 35);

  // and the D1 understands what the Teensy says it holds
  Report report;
  assert(parseReport("!abc h 35 20 9 - 0:0000abcd,15:ffffffff", report));
  assert(report.holds[0] && report.hash[0] == 0xabcd && report.holds[15] && report.hash[15] == 0xffffffffu);
  assert(!report.holds[1]);
  assert(parseReport("!abc r 1 2 9 - -", report) && !report.holds[0]);
  assert(!parseReport("!abc r 1 2 9 - 16:1", report));
  assert(!parseReport("!abc r 36 2 9 - -", report));
  puts("pictures: all tests passed");
}
