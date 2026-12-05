// Fireworks: rockets climb from the bottom of the sign and burst into stars
// which spread, droop and fade. The sign is long and low, so they spread much
// further sideways than up and down. Included by Display.ino.
#pragma once
#include <math.h>

#define FW_ROCKETS (4)
#define FW_STARS   (160)
#define FW_STEP_MS (25)

struct FireworkRocket { bool live; float x, y, vy, top; };
struct FireworkStar { float x, y, vx, vy; uint8_t life, hue, sat; };

class Fireworks {
public:
  void reset() {
    memset(rocket, 0, sizeof(rocket));
    memset(star, 0, sizeof(star));
    fill_solid(canvas, NUM_LEDS, CRGB::Black);
    wait = 0;
  }

  // Draw into leds, moving on by as many steps as time requires
  void draw() {
    unsigned long now = millis();
    if (now - lastDrawn > 200) { // another pattern was showing
      reset();
      lastStep = now - FW_STEP_MS;
    }
    lastDrawn = now;
    for (int n = 0; n < 4 && now - lastStep >= FW_STEP_MS; n++) {
      lastStep += FW_STEP_MS;
      step();
    }
    if (now - lastStep >= FW_STEP_MS) lastStep = now;
    memcpy(leds, canvas, sizeof(canvas));
  }

private:
  FireworkRocket rocket[FW_ROCKETS];
  FireworkStar star[FW_STARS];
  CRGB canvas[NUM_LEDS]; // keeps the trails
  unsigned long lastStep = 0, lastDrawn = 0;
  int wait = 0;          // steps until the next launch

  void plot(float x, float y, const CRGB &c) {
    int col = (int)(x + 0.5f), up = (int)(y + 0.5f); // up from the bottom
    if (x < 0 || y < 0 || col >= MATRIX_WIDTH || up >= MATRIX_HEIGHT) return;
    canvas[(MATRIX_HEIGHT - 1 - up) * MATRIX_WIDTH + (MATRIX_WIDTH - 1 - col)] |= c;
  }

  void launch() {
    for (int i = 0; i < FW_ROCKETS; i++) {
      if (rocket[i].live) continue;
      rocket[i].live = true;
      rocket[i].x = 6 + random16(MATRIX_WIDTH - 12);
      rocket[i].y = 0;
      rocket[i].top = 3 + random8(4);
      rocket[i].vy = 0.3f;
      return;
    }
  }

  void burst(float x, float y) {
    uint8_t hue = random8();
    uint8_t second = random8() < 100 ? hue + 96 : hue; // some are two colours
    int wanted = 22 + random8(10);
    for (int i = 0; i < FW_STARS && wanted > 0; i++) {
      FireworkStar &s = star[i];
      if (s.life) continue;
      wanted--;
      float angle = random8() * (6.2831853f / 256);
      float speed = 0.35f + random8() / 350.0f;
      s.x = x;
      s.y = y;
      s.vx = cosf(angle) * speed * 1.8f;
      s.vy = sinf(angle) * speed * 0.55f;
      s.life = 28 + random8(24);
      s.hue = (wanted & 1) ? hue : second;
      s.sat = random8() < 25 ? 0 : 240; // a few white ones
    }
    for (int dx = -1; dx <= 1; dx++) plot(x + dx, y, CRGB(255, 255, 255)); // flash
  }

  void step() {
    fadeToBlackBy(canvas, NUM_LEDS, 105);
    if (wait-- <= 0) {
      launch();
      wait = 8 + random8(24);
    }
    for (int i = 0; i < FW_ROCKETS; i++) {
      FireworkRocket &r = rocket[i];
      if (!r.live) continue;
      r.y += r.vy;
      if (r.y >= r.top) {
        r.live = false;
        burst(r.x, r.top);
      } else {
        plot(r.x, r.y, CRGB(180, 110, 40));
      }
    }
    for (int i = 0; i < FW_STARS; i++) {
      FireworkStar &s = star[i];
      if (!s.life) continue;
      s.life--;
      s.x += s.vx;
      s.y += s.vy;
      s.vx *= 0.94f;
      s.vy = s.vy * 0.94f - 0.008f;
      if (s.life > 20 || random8() < s.life * 12) { // crackle as they die
        plot(s.x, s.y, CRGB(CHSV(s.hue, s.sat, s.life >= 32 ? 255 : s.life * 8)));
      }
    }
  }
};
