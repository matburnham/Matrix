// Draws the pictures held in `pictures`. Included by Display.ino.
#pragma once

#define SPARKLE_MS (30)

// A steady stream of numbers that differ from pixel to pixel
inline uint32_t scatter(uint32_t v) {
  v = (v ^ 61) ^ (v >> 16);
  v *= 9;
  v ^= v >> 4;
  v *= 0x27d4eb2d;
  return v ^ (v >> 15);
}

CRGB pictureColour(const PictureColour &c, int col, int y, unsigned long now) {
  CRGB out(c.r, c.g, c.b);
  switch(c.effect) {
    case 't': { // each pixel brightens and fades in its own time
      uint32_t h = scatter(col * 31 + y);
      uint32_t phase = (now / (3 + (h & 3)) + (h >> 8)) & 511;
      out.nscale8(30 + (phase < 256 ? phase : 511 - phase) * 225 / 255);
      break;
    }
    case 'f': // flames and candles
      out.nscale8(110 + (scatter(col * 31 + y + (now / 70) * 7919) % 146));
      break;
    case 'h':
      out = CHSV(gHue + col * 4, 255, 255);
      break;
    case 'b':
    case 'c':
      if(((now / 500) & 1) == (c.effect == 'b' ? 1u : 0u)) out.nscale8(20);
      break;
  }
  return out;
}

/* Stars, or the sparkles left behind something moving across */
void drawSparkles(CRGB *sparkles, char kind, int behind) {
  EVERY_N_MILLISECONDS( SPARKLE_MS ) {
    fadeToBlackBy( sparkles, NUM_LEDS, kind == 't' ? 6 : 24);
    if(kind == 't') {
      if(random8() < 110) sparkles[random16(NUM_LEDS)] = CRGB(120, 120, 140);
    } else {
      int x = behind + random8(4);
      if(x >= 0 && x < MATRIX_WIDTH && random8() < 150) {
        sparkles[random8(MATRIX_HEIGHT) * MATRIX_WIDTH + (MATRIX_WIDTH - 1 - x)] = CRGB(255, 190, 60);
      }
    }
  }
  memcpy(leds, sparkles, NUM_LEDS * sizeof(CRGB));
}

void drawPicture(int n) {
  static CRGB sparkles[NUM_LEDS];
  static unsigned long started = 0, lastDrawn = 0;
  static uint32_t shown = 0;

  const Picture &p = pictures.slot[n];
  unsigned long now = millis();
  if(now - lastDrawn > 200 || p.hash != shown) { // newly on show: start again
    started = now;
    shown = p.hash;
    fill_solid( sparkles, NUM_LEDS, CRGB::Black);
  }
  lastDrawn = now;

  long steps = (now - started) / p.speed;
  long period = p.width + p.gap;    // from one repeat to the next
  long across = MATRIX_WIDTH + p.width; // a whole pass over the sign
  long left = p.x, top = 0;         // top row of the picture, counted downwards
  switch(p.motion) {
    case 'l': left = p.tile ? p.x - steps % period : MATRIX_WIDTH - steps % across; break;
    case 'r': left = p.tile ? p.x + steps % period : steps % across - p.width; break;
    case 'u': top = PICTURE_ROWS - steps % (2 * PICTURE_ROWS); break;
    case 'd': top = steps % (2 * PICTURE_ROWS) - PICTURE_ROWS; break;
    case 'b': {
      long span = MATRIX_WIDTH - p.width; // negative for wide pictures
      long reach = span < 0 ? -span : span;
      long at = reach ? steps % (2 * reach) : 0;
      if(at > reach) at = 2 * reach - at;
      left = span < 0 ? -at : at;
      break;
    }
  }

  switch(p.background) {
    case 's': snowBackground(); break;
    case 'f': fireworks(); break;
    case 't': drawSparkles(sparkles, 't', 0); break;
    case 'r': // behind whichever way it is heading
      drawSparkles(sparkles, 'r', p.motion == 'r' ? left - 4 : left + p.width);
      break;
    default: fill_solid( leds, NUM_LEDS, CRGB::Black);
  }

  int frame = p.animate ? ((now - started) / p.animate) % p.frames : 0;
  for(int x = 0; x < MATRIX_WIDTH; x++) {
    long col = x - left;
    if(p.tile) col = ((col % period) + period) % period;
    if(col < 0 || col >= p.width) continue;
    for(int row = 0; row < PICTURE_ROWS; row++) {
      long y = top + row;
      if(y < 0 || y >= MATRIX_HEIGHT) continue;
      const PictureColour *c = pictures.find(n, pictures.row(n, frame, row)[col]);
      if(c) matrix(x, MATRIX_HEIGHT - 1 - y) = pictureColour(*c, col, row, now);
    }
  }
}
