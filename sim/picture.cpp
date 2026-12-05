// Turns a typed picture, on stdin, into the commands the D1 would send, using
// the D1's own code. Used by the emulator.
#include <iostream>
#include <iterator>
#include <string>
#include "../Controller/pictures.h"

int main(int argc, char **argv) {
  std::string source((std::istreambuf_iterator<char>(std::cin)), std::istreambuf_iterator<char>());
  int slot = argc > 1 ? atoi(argv[1]) : 0;
  static PictureConverter converter;
  PictureInfo info;
  if (!converter.convert(source.c_str(), slot, info, [](const char *line) { puts(line); })) {
    fprintf(stderr, "%s\n", converter.error);
    return 1;
  }
}
