// Scrolls a line of text in from the right until all of it has left on the
// left, then starts again. It moves by the clock, so the speed does not depend
// on how long a frame takes to draw. Included by Display.ino.
#pragma once

class Scroller {
public:
  uint8_t hue = 0; // of the bottom row

  void restart() { fresh = true; }

  // Part way through showing the text
  bool midPass() const { return column > 0 && millis() - lastDrawn <= 200; }

  // Draw over what is in leds
  void draw(const char *msg, size_t len, int stepMs) {
    unsigned long now = millis();
    if (fresh || now - lastDrawn > 200) { // new, or something else was showing
      fresh = false;
      column = 0;
      lastStep = now;
      hue = gHue;
    }
    lastDrawn = now;
    if (now - lastStep >= (unsigned long)stepMs) {
      lastStep += stepMs;
      if (now - lastStep >= (unsigned long)stepMs) lastStep = now; // don't rush to catch up
      if (++column >= MATRIX_WIDTH + textWidth(font, msg, len)) {
        column = 0; // the sign is clear again
        hue = gHue;
      }
    }

    bool proportional = font[0] & 0x80;
    int height = font[1];
    int left = MATRIX_WIDTH - column; // where the current character starts
    for (size_t i = 0; i < len && left < MATRIX_WIDTH; i++) {
      const uint8_t *glyph = font + 4 + ((uint8_t)msg[i] - font[2]) * (height + proportional);
      int width = proportional ? *glyph++ : font[0];
      for (int x = 0; x < width; x++) {
        if (left + x < 0 || left + x >= MATRIX_WIDTH) continue;
        for (int row = 0; row < height && row < MATRIX_HEIGHT; row++) { // top first
          if (glyph[row] & (0x80 >> x)) {
            int y = height - 1 - row; // sitting on the bottom row
            uint8_t top = hue + 0xe0; // shade from bottom to top
            matrix(left + x, y) = CHSV(hue + (top - hue) * y / (height + 1), 0xff, 0xff);
          }
        }
      }
      left += width + 1;
    }
  }

private:
  bool fresh = true;
  int column = 0; // how far the text has moved in from the right
  unsigned long lastStep = 0, lastDrawn = 0;
};
