#define USE_OCTOWS2811
#include <OctoWS2811.h>
#include <FastLED.h>
#include <LEDMatrix.h>
#include <LEDText.h>
#include <FontMatrise.h>
#include "FontSign.h"
#include "protocol.h"
#include "santa.h"
#include "watchdog.h"
#include "rotation.h"
#include "picture.h"

#if __has_include("version.h")
#include "version.h" // written by tools/version.py when building
#endif
#ifndef GIT_VERSION
#define GIT_VERSION "unknown"
#endif
#define REPORT_MS  (2 * 1000UL)  // how often to tell the WiFi module what is showing
#define UPLOAD_MS  (5 * 1000UL)  // remove the upload bar if progress stops

#define MATRIX_WIDTH  107
#define MATRIX_HEIGHT 8
#define MATRIX_TYPE   HORIZONTAL_MATRIX

FASTLED_USING_NAMESPACE

// Pin layouts on the teensy 3:
// OctoWS2811: 2,14,7,8,6,20,21,5

#if defined(FASTLED_VERSION) && (FASTLED_VERSION < 3001000)
#warning "Requires FastLED 3.1 or later; check github for latest code."
#endif

#define HWSERIAL Serial1

#define LED_TYPE    WS2811
#define COLOR_ORDER RGB
#define NUM_LEDS    (MATRIX_WIDTH*MATRIX_HEIGHT)

cLEDMatrix<-MATRIX_WIDTH, -MATRIX_HEIGHT, MATRIX_TYPE> matrix;
CRGB *leds = matrix[0];
cLEDText ScrollingMsg;

#include "fireworks.h"
Fireworks fireworkShow;

#define DEFAULT_BRIGHTNESS  32
#define FRAMES_PER_SECOND  120
#define DEFAULT_SLOW         5

unsigned char TxtScreen[TEXT_LEN] = {
  EFFECT_FRAME_RATE "\x00"
  EFFECT_SCROLL_LEFT
  "               "
  "               "
  "Merry Christmas"
  "               "
  "               "
};
int txtScreenLen = 78;
LineReader usbLine;  // one buffer per port, so input cannot get mixed up
LineReader wifiLine;

cLEDText CentredMsg;        // text which fits on the sign, drawn over snow
const char *txtChristmas = "Merry Christmas";
char greetingText[GREETING_LEN + 1] = ""; // today's greeting, sent by the WiFi module
cLEDText GreetingScroll;    // for greetings too wide to fit
bool restartGreeting = true;
CRGB snow[NUM_LEDS];        // snow is kept apart so text can be drawn over it

#define NEW_YEAR_MS (5 * 60 * 1000UL) // how long to celebrate after a countdown
bool countingDown = false;
unsigned long countdownEnd = 0;

// List of patterns to cycle through.  Each is defined as a separate function below.
/* No static pattern - rotate */
void off() {}
void text();
void flash();
void white();
void cylon();
void rainbow();
void rainbowWithGlitter();
void confetti();
void sinelon();
void juggle();
void bpm();
void snowfall();
void fireworks();
void christmas();
void greeting();
void santa();
void countdown();
void clear();
void nextPattern();
void sendReport();
void addGlitter(fract8 chanceOfGlitter);
void updateSnow();
void drawCentred(const char *msg, int hue = -1);
void newYear();
void scrollGreeting();
void setupText();
void drawPicture(int slot);
void snowBackground();
void heldPicture();
void drawItem(int id);

typedef void (*SimplePatternList[])();
// The first ROTATION_COUNT can be part of the rotation; the rest only show when
// selected. Keep in the same order as PATTERN_NAMES in the WiFi module's ui.h,
// and add new ones to DEFAULT_PLAYLIST in rotation.h.
SimplePatternList gPatterns = { christmas, greeting, santa, snowfall, fireworks,
                                confetti, rainbow, rainbowWithGlitter, sinelon,
                                juggle, bpm, flash, white, clear };

void (*static_pattern)() = off;

Playlist playlist;         // the rotation, and where it has got to
PictureStore pictures;     // sent by the WiFi module
int heldSlot = 0;          // the picture on show when one is being held
uint8_t gHue = 0; // rotating "base color" used by many of the patterns
bool powered = true; // false outside display hours
unsigned long patternSince = 0; // when the rotating pattern last changed
const uint8_t *font = MatriseFontData;
int uploadPercent = -1;         // WiFi module upload progress, -1 if none
unsigned long uploadAt = 0;

bool isPicture(int id) { return id >= PICTURE_BASE && id < PICTURE_BASE + PICTURE_SLOTS; }
bool canRotate(int id) { return id < ROTATION_COUNT || isPicture(id); }
// pictures stay in the rotation list, but are passed over until they arrive
bool usable(int id) { return !isPicture(id) || pictures.ready(id - PICTURE_BASE); }

void setup() {
  delay(3000); // 3 second delay for recovery

  Serial.begin(115200);
  Serial.println("Serial init");
  HWSERIAL.begin(115200);
  HWSERIAL.println("HWSERIAL init");

  FastLED.addLeds<OCTOWS2811>(leds, MATRIX_WIDTH);
  FastLED.setBrightness(DEFAULT_BRIGHTNESS);

  setupText();
  Playlist::parse(DEFAULT_PLAYLIST, playlist, canRotate);
  patternSince = millis();
  watchdogStart();
}

/* Start the scrolling text afresh in the current font */
void setupText()
{
  ScrollingMsg.SetFont(font);
  ScrollingMsg.Init(&matrix, matrix.Width(), ScrollingMsg.FontHeight() + 1);
  ScrollingMsg.SetText(TxtScreen, txtScreenLen);
  ScrollingMsg.SetTextColrOptions(COLR_HSV | COLR_GRAD_AV, /*0x4*/0, 0xff, 0xff, 0xe0, 0xff, 0xff);
  ScrollingMsg.SetOptionsChangeMode(INSTANT_OPTIONS_MODE);

  CentredMsg.SetFont(font);
}

// Serial protocol: one command per line
#define SERIAL_TEXT   'T' // T<message>
#define SERIAL_BRIGHT 'B' // B<0-255>
#define SERIAL_POWER  'P' // P1 on, P0 off
#define SERIAL_WHITE  'W'
#define SERIAL_CLEAR  'Z'
#define SERIAL_OFF    'X' // same as P0
#define SERIAL_NEXT   'N'
#define SERIAL_SELECT 'S' // S<number> to hold one pattern from gPatterns
#define SERIAL_FLASH  'F'
#define SERIAL_GREET  'G' // G<greeting> to include in the rotation, G alone to remove it
#define SERIAL_COUNT  'C' // C<1-99> seconds to count down to the New Year
#define SERIAL_FONT   'Y' // Y0 original font, Y1 proportional font
#define SERIAL_UPLOAD 'U' // U<0-100> progress of an upload to the WiFi module
#define SERIAL_LOG    '#' // log output from the WiFi module; ignored
#define SERIAL_HANG   'H' // Hhang freezes, to test the watchdog
#define SERIAL_ROTATE 'R' // R<id>[:<seconds>],... sets the rotation
#define SERIAL_IMAGE  'I' // pictures: see picture.h

void setPower(bool on)
{
  if(on == powered) return;
  powered = on;
  fill_solid( leds, NUM_LEDS, CRGB::Black);
}

// Switch to a fixed display. Asking to see something also turns the sign on.
void showStatic(void (*pattern)())
{
  setPower(true);
  countingDown = false;
  static_pattern = pattern;
}

void processLine(const char *line)
{
  char cmd = line[0];
  const char *arg = line + 1;
  bool bare = (*arg == '\0'); // single letter commands must be alone on the line

  if(cmd == SERIAL_LOG) return;

  if(cmd == SERIAL_HANG && strcmp(arg, "hang") == 0) {
    Serial.println("Hanging; the watchdog should reset the board");
    watchdogTest();
  } else if(cmd == SERIAL_TEXT) {
    unsigned char msg[TEXT_LEN];
    size_t len = sanitiseText(arg, msg, TEXT_LEN);
    if(len > 0) {
      memcpy(TxtScreen, msg, len);
      txtScreenLen = len;
      showStatic(text);
      fill_solid( leds, NUM_LEDS, CRGB::Black);
      ScrollingMsg.SetText(TxtScreen, txtScreenLen);
      return;
    }
  } else if(cmd == SERIAL_IMAGE) {
    bool changed;
    bool good = pictures.command(line, changed);
    // stop holding a picture which has been deleted
    if(line[1] == 'X' && static_pattern == heldPicture && !pictures.slot[heldSlot].used) {
      static_pattern = off;
    }
    if(changed) sendReport();
    if(good) return;
  } else if(cmd == SERIAL_ROTATE) {
    Playlist wanted;
    if(Playlist::parse(arg, wanted, canRotate)) {
      if(playlist.replace(wanted)) patternSince = millis();
      return;
    }
  } else if(cmd == SERIAL_FONT) {
    if(strcmp(arg, "0") == 0 || strcmp(arg, "1") == 0) {
      const uint8_t *wanted = (arg[0] == '1') ? SignFontData : MatriseFontData;
      if(wanted != font) { // only on change, as it restarts any scrolling
        font = wanted;
        restartGreeting = true;
        fill_solid( leds, NUM_LEDS, CRGB::Black);
        setupText();
      }
      return;
    }
  } else if(cmd == SERIAL_UPLOAD) {
    int percent = parseBrightness(arg);
    if(percent >= 0 && percent <= 100) {
      uploadPercent = percent;
      uploadAt = millis();
      return;
    }
  } else if(cmd == SERIAL_SELECT) {
    int n = parsePattern(arg);
    if(n >= 0 && usable(n)) {
      playlist.seek(n); // resume from here
      if(isPicture(n)) heldSlot = n - PICTURE_BASE;
      showStatic(isPicture(n) ? heldPicture : gPatterns[n]);
      fill_solid( leds, NUM_LEDS, CRGB::Black);
      return;
    }
  } else if(cmd == SERIAL_GREET) {
    char wanted[GREETING_LEN + 1];
    size_t len = sanitiseText(arg, (unsigned char *)wanted, GREETING_LEN);
    wanted[len] = '\0';
    if(strcmp(wanted, greetingText) != 0) {
      strcpy(greetingText, wanted);
      restartGreeting = true;
    }
    return;
  } else if(cmd == SERIAL_COUNT) {
    int seconds = parseSeconds(arg);
    if(seconds > 0) {
      countingDown = true;
      countdownEnd = millis() + seconds * 1000UL;
      return;
    }
  } else if(cmd == SERIAL_BRIGHT) {
    int val = parseBrightness(arg);
    if(val >= 0) {
      FastLED.setBrightness(val);
      return;
    }
  } else if(cmd == SERIAL_POWER) {
    if(strcmp(arg, "1") == 0) { setPower(true); return; }
    if(strcmp(arg, "0") == 0) { setPower(false); return; }
  } else if(bare) {
    switch(cmd) {
      case SERIAL_NEXT:
        showStatic(off); // continue looping round patterns
        nextPattern();
        return;
      case SERIAL_WHITE: showStatic(white); return;
      case SERIAL_FLASH: showStatic(flash); return;
      case SERIAL_CLEAR: showStatic(clear); return;
      case SERIAL_OFF:   setPower(false); return;
    }
  }

  Serial.print("Unexpected input: ");
  Serial.println(line);
}

/* Tell the WiFi module the version and what is showing:
 * !<version> <mode> <current> <next> <seconds since reset> <w after a watchdog reset, else ->
 *   <slot>:<hash>,... of the pictures held, or -
 */
void sendReport()
{
  char mode = 'r';
  int current = playlist.id();
  if(!powered) {
    mode = 'o';
  } else if(countingDown) {
    mode = 'c';
    current = -1;
  } else if(static_pattern == text) {
    mode = 't';
    current = -1;
  } else if(static_pattern != off) {
    mode = 'h';
    if(static_pattern == heldPicture) {
      current = PICTURE_BASE + heldSlot;
    } else {
      for(current = PATTERN_COUNT - 1; current >= 0 && gPatterns[current] != static_pattern; current--) {}
    }
  }
  char line[80 + PICTURE_SLOTS * 12];
  int len = snprintf(line, sizeof(line), "!%.23s %c %d %d %lu %c ", GIT_VERSION, mode, current,
                     playlist.item[playlist.following(usable)].id, millis() / 1000,
                     watchdogFired() ? 'w' : '-');
  const char *separator = "";
  for(int i = 0; i < PICTURE_SLOTS; i++) {
    if(!pictures.ready(i)) continue;
    len += snprintf(line + len, sizeof(line) - len, "%s%d:%08lx", separator, i,
                    (unsigned long)pictures.slot[i].hash);
    separator = ",";
  }
  if(!*separator) snprintf(line + len, sizeof(line) - len, "-");
  HWSERIAL.println(line);
}

void readPort(Stream &port, LineReader &reader)
{
  while (port.available()) {
    if (reader.push((char)port.read())) {
      processLine(reader.buf);
    }
  }
}

void drawItem(int id) {
  if(!isPicture(id)) {
    gPatterns[id]();
  } else if(pictures.ready(id - PICTURE_BASE)) {
    drawPicture(id - PICTURE_BASE);
  } else {
    christmas(); // while it is being sent again
  }
}

void heldPicture() {
  drawItem(PICTURE_BASE + heldSlot);
}

/* A thin green bar along the bottom while the WiFi module is being updated */
void drawUpload()
{
  if(uploadPercent < 0) return;
  if(millis() - uploadAt >= UPLOAD_MS) {
    uploadPercent = -1;
    fill_solid( leds, NUM_LEDS, CRGB::Black);
    return;
  }
  for(int x = 0; x < MATRIX_WIDTH; x++) {
    matrix(x, 0) = (x * 100 < uploadPercent * MATRIX_WIDTH) ? CRGB::Green : CRGB::Black;
  }
}

void loop()
{
  watchdogFeed();

  readPort(Serial, usbLine);
  readPort(HWSERIAL, wifiLine);

  if(!powered) {
    cylon(); // two blinking red pixels show the sign is still alive
  } else if(countingDown) {
    countdown();
  } else if(static_pattern == off) {
    // Call the current pattern function once, updating the 'leds' array
    if(!usable(playlist.id()) && playlist.following(usable) != playlist.at) nextPattern();
    drawItem(playlist.id());
  } else {
    //FastLED.clear();
    static_pattern();
  }
  
  drawUpload();

  FastLED.show(); // send the 'leds' array out to the actual LED strip
  FastLED.delay(1000/FRAMES_PER_SECOND); // insert a delay to keep the framerate modest

  // do some periodic updates
  EVERY_N_MILLISECONDS( 20 ) { gHue++; } // slowly cycle the "base color" through the rainbow
  if(millis() - patternSince >= playlist.duration()) { nextPattern(); } // change patterns periodically
  EVERY_N_MILLISECONDS( REPORT_MS ) { sendReport(); }
}

static_assert(sizeof(gPatterns) / sizeof(gPatterns[0]) == PATTERN_COUNT, "update PATTERN_COUNT");

void nextPattern()
{
  playlist.advance(usable);
  patternSince = millis();
  sendReport(); // so the WiFi module can follow along
}

void flash()
{
  static byte slow = 0;
  if(slow--) {
    return;
  } else {
    slow = DEFAULT_SLOW * 4;
    
    if(leds[0].r > 0)
    {
      fill_solid( leds, NUM_LEDS, CRGB::Black);
    } else {
      fill_rainbow( leds, NUM_LEDS, gHue, 7);
    }
  }
}

void white()
{
  fill_solid( leds, NUM_LEDS, CRGB::White);
}

void clear()
{
  fill_solid( leds, NUM_LEDS, CRGB::Black);
}

void cylon()
{
  static byte slow = 0;
  if(slow--) {
    return;
  } else {
    slow = DEFAULT_SLOW * 8;
    
    if(leds[0].r > 0)
    {
      leds[0] = CRGB::Black;
      leds[1] = CRGB::Red;
    } else {
      leds[0] = CRGB::Red;
      leds[1] = CRGB::Black;
    }
  }
}

void rainbow() 
{
  // FastLED's built-in rainbow generator
  fill_rainbow( leds, NUM_LEDS, gHue, 7);
}

void rainbowWithGlitter() 
{
  // built-in FastLED rainbow, plus some random sparkly glitter
  rainbow();
  addGlitter(80);
}

void addGlitter( fract8 chanceOfGlitter) 
{
  if( random8() < chanceOfGlitter) {
    leds[ random16(NUM_LEDS) ] += CRGB::White;
  }
}

void confetti() 
{
  // random colored speckles that blink in and fade smoothly
  fadeToBlackBy( leds, NUM_LEDS, 10);
  int pos = random16(NUM_LEDS);
  leds[pos] += CHSV( gHue + random8(64), 200, 255);
}

void sinelon()
{
  // a coloured bar sweeping back and forth, with a fading trail
  static int last = 0;
  fadeToBlackBy( leds, NUM_LEDS, 20);
  int x = beatsin16( 13, 0, MATRIX_WIDTH-1 );
  if(abs(x - last) > 8) last = x; // another pattern was showing
  for( int col = min(last, x); col <= max(last, x); col++) { // leave no gaps
    for( int y = 0; y < MATRIX_HEIGHT; y++) matrix(col, y) = CHSV( gHue + y * 6, 255, 192);
  }
  last = x;
}

void bpm()
{
  // colored stripes pulsing at a defined Beats-Per-Minute (BPM)
  uint8_t BeatsPerMinute = 62;
  CRGBPalette16 palette = PartyColors_p;
  uint8_t beat = beatsin8( BeatsPerMinute, 64, 255);
  for( int i = 0; i < NUM_LEDS; i++) { //9948
    leds[i] = ColorFromPalette(palette, gHue+(i*2), beat-gHue+(i*10));
  }
}

void juggle() {
  // a coloured dot on each row, weaving in and out of sync with each other
  static int last[MATRIX_HEIGHT];
  fadeToBlackBy( leds, NUM_LEDS, 20);
  for( int y = 0; y < MATRIX_HEIGHT; y++) {
    int x = beatsin16( y+7, 0, MATRIX_WIDTH-1 );
    if(abs(x - last[y]) > 8) last[y] = x;
    for( int col = min(last[y], x); col <= max(last[y], x); col++) {
      matrix(col, y) |= CHSV( y * 32, 200, 255);
    }
    last[y] = x;
  }
}

/* Create snowfall effect
 * 
 *  [ ] Black
 *  [+] Gray
 *  [*] GhostWhite
 *  [-] DimGray
 *  [ ] Black
*/
void updateSnow() {
  static byte slow = 0;
  if(slow--) {
    return;
  } else {
    slow = DEFAULT_SLOW;
  }
  
  // move everything down a row
  for (byte col = 0; col < MATRIX_WIDTH; col++) {
    for (byte row = MATRIX_HEIGHT-1; row > 0; row--) {
      snow[row * MATRIX_WIDTH + col] = snow[(row-1) * MATRIX_WIDTH + col];
    }

    // Yes, it's a bit of a hack hanging off just the red value but it works
    switch (snow[1 * MATRIX_WIDTH + col].r) {
      case 0x69: // DimGray
        snow[col] = CRGB::GhostWhite;
        break;
      case 0xF8: // GhostWhite
        snow[col] = CRGB::Gray;
        break;
      case 0x80: // Gray
      default:
        snow[col] = CRGB::Black;
    }
  }

  // fill in (new) top row 60% of the time
  if(random8()<60) {
    snow[random8(MATRIX_WIDTH)] = CRGB::DimGray;
    snow[random8(MATRIX_WIDTH)] = CRGB::DimGray;
    snow[random8(MATRIX_WIDTH)] = CRGB::DimGray;
    snow[random8(MATRIX_WIDTH)] = CRGB::DimGray;
  }
  if(random8()<40) {
    snow[random8(MATRIX_WIDTH)] = CRGB::DimGray;
    snow[random8(MATRIX_WIDTH)] = CRGB::DimGray;
    snow[random8(MATRIX_WIDTH)] = CRGB::DimGray;
  }
  if(random8()<20) {
    snow[random8(MATRIX_WIDTH)] = CRGB::DimGray;
    snow[random8(MATRIX_WIDTH)] = CRGB::DimGray;
    snow[random8(MATRIX_WIDTH)] = CRGB::DimGray;
  }
}

void snowfall() {
  updateSnow();
  memcpy(leds, snow, sizeof(snow));
}

void fireworks() {
  fireworkShow.draw();
}

/* Draw short text in the middle of the sign, leaving the background alone */
void drawCentred(const char *msg, int hue)
{
  static unsigned char buf[GREETING_LEN];
  size_t len = strlen(msg);
  if(len > GREETING_LEN) len = GREETING_LEN;
  if(len == 0) return;
  memcpy(buf, msg, len);

  int width = textWidth(font, msg, len);
  int left = (MATRIX_WIDTH - width + 1) / 2;
  if(left < 0) left = 0;

  CentredMsg.Init(&matrix, MATRIX_WIDTH - left, CentredMsg.FontHeight() + 1, left, 0);
  CentredMsg.SetBackgroundMode(BACKGND_LEAVE);
  if(hue < 0) { // the usual slowly changing rainbow
    CentredMsg.SetTextColrOptions(COLR_HSV | COLR_GRAD_AV, gHue, 0xff, 0xff, gHue + 0xe0, 0xff, 0xff);
  } else {
    CentredMsg.SetTextColrOptions(COLR_HSV | COLR_SINGLE, hue, 0xd0, 0xff);
  }
  CentredMsg.SetText(buf, len);
  CentredMsg.UpdateText();
}

/* Snow, dimmed at higher brightness so that text stands out in front of it */
void snowBackground()
{
  snowfall();
  fadeToBlackBy( leds, NUM_LEDS, snowDimming(FastLED.getBrightness()));
}

/* Static Merry Christmas */
void christmas() {
  snowBackground();
  drawCentred(txtChristmas);
}

/* Scroll a long greeting in from the right, over the background */
void scrollGreeting()
{
  static unsigned char buf[MATRIX_WIDTH / 4 + 1 + GREETING_LEN];
  static unsigned long lastDrawn = 0;

  if(millis() - lastDrawn > 200) restartGreeting = true; // another pattern was showing
  lastDrawn = millis();

  GreetingScroll.SetTextColrOptions(COLR_HSV | COLR_GRAD_AV, gHue, 0xff, 0xff, gHue + 0xe0, 0xff, 0xff);
  if(!restartGreeting && GreetingScroll.UpdateText() != -1) return;
  restartGreeting = false;

  // lead in with enough spaces to start off the right hand edge
  size_t pad = MATRIX_WIDTH / (textWidth(font, " ", 1) + 1) + 1;
  size_t len = strlen(greetingText);
  memset(buf, ' ', pad);
  memcpy(buf + pad, greetingText, len);
  GreetingScroll.SetFont(font);
  GreetingScroll.Init(&matrix, MATRIX_WIDTH, GreetingScroll.FontHeight() + 1);
  GreetingScroll.SetBackgroundMode(BACKGND_LEAVE);
  GreetingScroll.SetFrameRate(1); // move every other frame
  GreetingScroll.SetText(buf, pad + len);
  GreetingScroll.UpdateText();
}

#define SANTA_STEP_MS (50) // time to move one pixel

CRGB santaColour(char c)
{
  switch(c) {
    case 'R': return CRGB(255, 0, 0);
    case 'W': return CRGB(200, 200, 200);
    case 'P': return CRGB(255, 120, 70);
    case 'G': return CRGB(0, 160, 0);
    case 'Y': return CRGB(255, 170, 0);
    case 'B': return CRGB(110, 45, 0);
    case 'A': return CRGB(150, 110, 50);
    case 'N': return CRGB(255, 0, 0);
    case 'K': return CRGB(60, 20, 20);
  }
  return CRGB::Black;
}

/* Santa flies across from the right, leaving a trail of sparkles */
void santa()
{
  static unsigned long started = 0, lastDrawn = 0;
  static CRGB sparkles[NUM_LEDS];
  unsigned long now = millis();

  if(now - lastDrawn > 200) { // another pattern was showing: start again
    started = now;
    fill_solid( sparkles, NUM_LEDS, CRGB::Black);
  }
  lastDrawn = now;

  int step = ((now - started) / SANTA_STEP_MS) % (MATRIX_WIDTH + SANTA_WIDTH);
  int left = MATRIX_WIDTH - step;
  int frame = (step / 3) % SANTA_FRAMES;

  EVERY_N_MILLISECONDS( 30 ) {
    fadeToBlackBy( sparkles, NUM_LEDS, 24);
    int x = left + SANTA_WIDTH + random8(4); // behind the sleigh
    if(x >= 0 && x < MATRIX_WIDTH && random8() < 150) {
      sparkles[random8(MATRIX_HEIGHT) * MATRIX_WIDTH + (MATRIX_WIDTH - 1 - x)] = CRGB(255, 190, 60);
    }
  }
  memcpy(leds, sparkles, sizeof(sparkles));

  for(int row = 0; row < MATRIX_HEIGHT; row++) {
    for(int i = 0; i < SANTA_WIDTH; i++) {
      char c = SANTA[frame][row][i];
      int x = left + i;
      if(c != '.' && x >= 0 && x < MATRIX_WIDTH) {
        matrix(x, MATRIX_HEIGHT - 1 - row) = santaColour(c);
      }
    }
  }
}

/* Today's greeting, such as the number of sleeps to go */
void greeting() {
  if(greetingText[0] == '\0') {
    christmas();
    return;
  }
  snowBackground();
  if(textWidth(font, greetingText, strlen(greetingText)) <= MATRIX_WIDTH) {
    drawCentred(greetingText);
  } else {
    scrollGreeting();
  }
}

#define GOLD_HUE (48)

/* "Happy New Year!" in gold, with fireworks dimmed around the lettering */
void newYear() {
  static bool nearText[NUM_LEDS];
  const char *msg = "Happy New Year!";

  fill_solid( leds, NUM_LEDS, CRGB::Black);
  drawCentred(msg, GOLD_HUE); // once on its own, to find where it falls
  memset(nearText, 0, sizeof(nearText));
  for(int i = 0; i < NUM_LEDS; i++) {
    if(!leds[i].r && !leds[i].g && !leds[i].b) continue;
    int row = i / MATRIX_WIDTH, col = i % MATRIX_WIDTH;
    for(int r = max(row - 1, 0); r <= min(row + 1, MATRIX_HEIGHT - 1); r++) {
      for(int c = max(col - 1, 0); c <= min(col + 1, MATRIX_WIDTH - 1); c++) {
        nearText[r * MATRIX_WIDTH + c] = true;
      }
    }
  }

  fireworks();
  for(int i = 0; i < NUM_LEDS; i++) leds[i].nscale8(nearText[i] ? 45 : 200);
  drawCentred(msg, GOLD_HUE);
}

#include "picturedraw.h"

/* Count down the last seconds of the year, then celebrate */
void countdown() {
  long remaining = (long)(countdownEnd - millis());
  if(remaining > 0) {
    char number[8];
    snprintf(number, sizeof(number), "%ld", (remaining + 999) / 1000);
    fill_solid( leds, NUM_LEDS, CRGB::Black);
    drawCentred(number);
  } else if((unsigned long)-remaining < NEW_YEAR_MS) {
    newYear();
  } else {
    countingDown = false;
    fill_solid( leds, NUM_LEDS, CRGB::Black);
  }
}

void text() {
  if (ScrollingMsg.UpdateText() == -1)
  {
    ScrollingMsg.SetTextColrOptions(COLR_HSV | COLR_GRAD_AV, gHue, 0xff, 0xff, gHue + 0xe0, 0xff, 0xff);
    ScrollingMsg.SetText(TxtScreen, txtScreenLen);
  }
}
