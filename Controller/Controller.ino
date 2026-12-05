/*
   Copyright (c) 2015, Majenko Technologies
   Copyright (c) 2020, Mat Burnham (modifications)
   All rights reserved.

   Redistribution and use in source and binary forms, with or without modification,
   are permitted provided that the following conditions are met:

 * * Redistributions of source code must retain the above copyright notice, this
     list of conditions and the following disclaimer.

 * * Redistributions in binary form must reproduce the above copyright notice, this
     list of conditions and the following disclaimer in the documentation and/or
     other materials provided with the distribution.

 * * Neither the name of Majenko Technologies nor the names of its
     contributors may be used to endorse or promote products derived from
     this software without specific prior written permission.

   THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND
   ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
   WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
   DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR
   ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
   (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
   LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON
   ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
   (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
   SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
*/

#include <ESP8266WiFi.h>
#include <WiFiClient.h>
#include <ESP8266WebServer.h>
#include <ESP8266mDNS.h>
#include <ArduinoOTA.h>
#include <time.h>
#include <LittleFS.h>
#include "secrets.h" // copy secrets.example.h to secrets.h
#include "schedule.h"
#include "calendar.h"
#include "ui.h"
#include "pictures.h"
#include "page.h"

#if __has_include("version.h")
#include "version.h" // written by tools/version.py when building
#endif
#ifndef GIT_VERSION
#define GIT_VERSION "unknown"
#endif
#define SETTINGS_FILE "/settings.txt"
#define SAVE_DELAY    (3000UL)       // wait for changes to stop, to spare the flash
#define PICTURE_RETRY (10 * 1000UL)  // before trying again to send a picture
#define PICTURE_TEMP  "/pic.new"
#define REPORT_TIMEOUT (10 * 1000UL)

#define HOSTNAME "matrixsign"
#define MAX_MESSAGE (399)
#define SPEED_MIN (10)  // scrolling, in columns a second
#define SPEED_MAX (100)

#define TIMEZONE "GMT0BST,M3.5.0/1,M10.5.0" // UK, including summer time
#define NTP_SERVER "europe.pool.ntp.org"

#define SEND_INTERVAL      (30 * 1000UL)     // repeat the state, in case the Teensy restarts
#define GREETING_PERIOD    (80)              // seconds per greeting if the Teensy is not heard: one rotation slot in four
#define RECONNECT_INTERVAL (5 * 60 * 1000UL)

ESP8266WebServer server(80);

const int led = LED_BUILTIN;

PowerState power;
bool sentPower = true;        // the Teensy starts switched on
unsigned long lastSend = 0;
unsigned long lastConnected = 0;
bool wasConnected = false;
bool servicesStarted = false;
int brightness = 32;          // as last set from the web page
int fontChoice = 0;           // 0 original, 1 proportional
int scrollSpeed = 40;         // columns a second for scrolling text
String greeting;              // today's greeting, empty if none
String sentGreeting;
int onTime = -1;              // today's sunset in local minutes, -1 until the time is known
int countdownYear = 0;        // so the New Year countdown is only started once
History history;              // recent messages
Report report;                // last heard from the Teensy
unsigned long lastReport = 0;
bool haveReport = false;
GreetingTurn greetingTurn;    // which of the day's greetings is next
unsigned long teensyResets = 0; // watchdog resets seen since this module started
unsigned long changedAt = 0;  // when unsaved settings last changed, 0 if saved
PictureInfo pictureInfo[PICTURES_MAX];
bool havePicture[PICTURES_MAX];       // stored here, to be held by the Teensy
unsigned long triedAt[PICTURES_MAX];  // when each was last sent or deleted, 0 if not
File sending;                         // the picture being sent, if any
unsigned long sentAt = 0;             // when the last one finished
bool awaitingReport = false;          // until the Teensy has had time to act on it

// The clock reads 1970 until the first successful NTP sync
bool timeValid(time_t t) {
  return t > 1700000000;
}

String pictureFile(int slot) {
  return "/pic" + String(slot);
}

String playlist() {
  int seconds[PICTURES_MAX];
  for (int i = 0; i < PICTURES_MAX; i++) {
    seconds[i] = havePicture[i] && pictureInfo[i].rotate ? pictureInfo[i].seconds : 0;
  }
  String line;
  line.reserve(400);
  addPlaylist(line, seconds);
  return line;
}

void sendPlaylist() {
  Serial.println(playlist());
}

void sendSpeed() {
  Serial.println("V" + String(1000 / scrollSpeed)); // as milliseconds a column
}

void sendState() {
  Serial.println(power.isOn() ? "P1" : "P0");
  sentPower = power.isOn();
  Serial.println("B" + String(brightness));
  Serial.println("Y" + String(fontChoice));
  sendSpeed();
  sendPlaylist();
  if (timeValid(time(nullptr))) {
    Serial.println("G" + greeting);
    sentGreeting = greeting;
  }
  lastSend = millis();
}

bool teensyHeard() {
  return haveReport && millis() - lastReport < REPORT_TIMEOUT;
}

// Local time minus UTC, in minutes
int utcOffset(const struct tm &local, time_t now) {
  struct tm utc;
  gmtime_r(&now, &utc);
  int diff = (local.tm_hour - utc.tm_hour) * 60 + local.tm_min - utc.tm_min;
  if (diff > 720) diff -= 1440;
  if (diff < -720) diff += 1440;
  return diff;
}

void update() {
  time_t now = time(nullptr);
  bool valid = timeValid(now);
  bool scheduled = true; // stay on until we know the time
  struct tm t;
  if (valid) {
    localtime_r(&now, &t);
    onTime = (sunsetUtc(t.tm_yday, LATITUDE, LONGITUDE) + utcOffset(t, now) + 1440) % 1440;
    scheduled = scheduledOn(t.tm_hour * 60 + t.tm_min, onTime);

    Greetings g = greetingsFor(t.tm_mon + 1, t.tm_mday);
    // follow the rotation if we can see it, otherwise go by the clock
    bool follow = teensyHeard() && report.mode != 'h';
    unsigned long turn = follow ? greetingTurn.index : (unsigned long)now / GREETING_PERIOD;
    greeting = g.count ? g.text[turn % g.count] : "";
  }

  bool wasScheduled = power.lastScheduled;
  bool on = power.update(scheduled);

  if (on != sentPower) {
    sendState();
    if (on && scheduled && !wasScheduled) {
      Serial.println("N"); // start each evening with the rotating patterns
    }
  } else if (greeting != sentGreeting || millis() - lastSend >= SEND_INTERVAL) {
    sendState();
  }

  if (valid && on && countdownYear != t.tm_year) {
    int left = newYearCountdown(t.tm_mon + 1, t.tm_mday, t.tm_hour, t.tm_min, t.tm_sec);
    if (left) {
      Serial.println("C" + String(left));
      countdownYear = t.tm_year;
    }
  }
}

// Brightness and message history survive a power cut
void loadSettings() {
  File f = LittleFS.open(SETTINGS_FILE, "r");
  if (!f) return;
  String first = f.readStringUntil('\n'); // "<brightness> <font> <speed>"
  int value = 0, fontSaved = 0, speed = 0;
  sscanf(first.c_str(), "%d %d %d", &value, &fontSaved, &speed);
  if (value > 0 && value <= 255) brightness = value;
  fontChoice = fontSaved == 1 ? 1 : 0;
  if (speed >= SPEED_MIN && speed <= SPEED_MAX) scrollSpeed = speed;
  static History saved; // stored newest first, so add in reverse
  while (f.available() && saved.count < HISTORY_SIZE) {
    String line = f.readStringUntil('\n');
    snprintf(saved.item[saved.count++], MESSAGE_SIZE, "%s", line.c_str());
  }
  f.close();
  for (int i = saved.count - 1; i >= 0; i--) history.add(saved.item[i]);
}

void settingsChanged() {
  changedAt = millis() | 1; // never 0
}

void saveSettings() {
  if (!changedAt || millis() - changedAt < SAVE_DELAY) return;
  changedAt = 0;
  File f = LittleFS.open(SETTINGS_FILE, "w");
  if (!f) {
    Serial.println("# Cannot save settings");
    return;
  }
  f.print(String(brightness) + " " + String(fontChoice) + " " + String(scrollSpeed) + "\n");
  for (int i = 0; i < history.count; i++) {
    f.print(history.item[i]);
    f.print('\n');
  }
  f.close();
}

// Listen for the Teensy's reports of what it is showing
void readTeensy() {
  static char line[320];
  static size_t len = 0;
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n') {
      line[len] = '\0';
      len = 0;
      Report r;
      if (parseReport(line, r)) {
        bool restarted = haveReport && r.uptime < report.uptime;
        report = r;
        haveReport = true;
        lastReport = millis();
        greetingTurn.saw(report);
        if (millis() - sentAt >= 500) awaitingReport = false;
        if (restarted) { // it has forgotten everything
          if (report.watchdog) teensyResets++;
          memset(triedAt, 0, sizeof(triedAt));
          sendState();
        }
      }
    } else if (c == '!') {
      line[0] = c; // start of a report, discarding any noise before it
      len = 1;
    } else if (c != '\r' && len < sizeof(line) - 1) {
      line[len++] = c;
    }
  }
}

void loadPictures() {
  for (int i = 0; i < PICTURES_MAX; i++) {
    File f = LittleFS.open(pictureFile(i), "r");
    if (!f) continue;
    String first = f.readStringUntil('\n');
    havePicture[i] = parsePictureHeader(first.c_str(), pictureInfo[i]);
    f.close();
  }
}

// Make the Teensy's pictures match ours. One command is sent each time round
// the loop, so that the web page and updates carry on meanwhile.
void syncPictures() {
  if (sending) {
    if (sending.available()) {
      String line = sending.readStringUntil('\n');
      Serial.println(line);
    } else {
      sending.close();
      sentAt = millis();
      awaitingReport = true;
    }
    return;
  }
  // only go by a report made since the last thing was sent
  if (!teensyHeard() || awaitingReport) return;
  // deletions first, to make room
  for (int pass = 0; pass < 2; pass++) {
    for (int i = 0; i < PICTURES_MAX; i++) {
      bool wanted = pass == 0 ? (!havePicture[i] && report.holds[i])
                              : (havePicture[i] && (!report.holds[i] || report.hash[i] != pictureInfo[i].hash));
      if (!wanted || (triedAt[i] && millis() - triedAt[i] < PICTURE_RETRY)) continue;
      triedAt[i] = millis() | 1;
      if (pass == 0) {
        Serial.println("IX" + String(i));
        sentAt = millis();
        awaitingReport = true;
      } else {
        sending = LittleFS.open(pictureFile(i), "r");
      }
      return;
    }
  }
}

String twoDigits(int n) {
  return (n < 10 ? "0" : "") + String(n);
}

void handleRoot() {
  server.send_P(200, "text/html", PAGE);
}

void handleStatus() {
  String json;
  json.reserve(2900);
  json += "{\"on\":";
  json += power.isOn() ? "true" : "false";
  json += ",\"manual\":";
  json += power.override_ >= 0 ? "true" : "false";
  time_t now = time(nullptr);
  if (timeValid(now)) {
    struct tm t;
    localtime_r(&now, &t);
    char text[32];
    strftime(text, sizeof(text), "%H:%M:%S", &t);
    json += ",\"time\":";
    addJson(json, text);
    strftime(text, sizeof(text), "%A %d %B", &t);
    json += ",\"date\":";
    addJson(json, text);
    if (onTime >= 0) json += ",\"sunset\":\"" + twoDigits(onTime / 60) + ":" + twoDigits(onTime % 60) + "\"";
  }
  json += ",\"greeting\":";
  addJson(json, greeting.c_str());
  json += ",\"brightness\":" + String(brightness);
  unsigned long mins = millis() / 60000;
  json += ",\"font\":" + String(fontChoice);
  json += ",\"speed\":" + String(scrollSpeed);
  json += ",\"uptime\":\"" + String(mins / 1440) + "d " + twoDigits(mins / 60 % 24) + ":" + twoDigits(mins % 60) + "\"";
  json += ",\"version\":";
  addJson(json, GIT_VERSION);
  json += ",\"resets\":" + String(teensyResets);
  if (teensyHeard()) {
    json += ",\"teensy\":{\"version\":";
    addJson(json, report.version);
    json += ",\"mode\":\"";
    json += report.mode;
    json += "\",\"current\":" + String(report.current) + ",\"next\":" + String(report.next) + "}";
  }
  json += ",\"patterns\":[";
  for (int i = 0; i < PATTERNS; i++) {
    if (i) json += ',';
    addJson(json, PATTERN_NAMES[i]);
  }
  json += "],\"order\":["; // the rotation, to lay out the buttons
  int order[ROTATING + PICTURES_MAX];
  int ordered = playlistOrder(playlist().c_str(), order);
  for (int i = 0; i < ordered; i++) {
    if (i) json += ',';
    json += String(order[i]);
  }
  json += "],\"pictures\":[";
  bool first = true;
  for (int i = 0; i < PICTURES_MAX; i++) {
    if (!havePicture[i]) continue;
    if (!first) json += ',';
    first = false;
    json += "{\"id\":" + String(PICTURE_ID + i) + ",\"name\":";
    addJson(json, pictureInfo[i].name);
    json += ",\"rotate\":";
    json += pictureInfo[i].rotate ? "true" : "false";
    json += ",\"held\":";
    json += teensyHeard() && report.holds[i] && report.hash[i] == pictureInfo[i].hash ? "true}" : "false}";
  }
  json += "],\"history\":[";
  for (int i = 0; i < history.count; i++) {
    if (i) json += ',';
    addJson(json, history.item[i]);
  }
  json += "]}";
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", json);
}

void handleNotFound() {
  server.send(404, "text/plain", "File Not Found");
}

void done() {
  server.send(204);
}

void badRequest() {
  server.send(400, "text/plain", "400: Invalid Request");
}

// Asking to see something turns the sign on, even outside display hours
void turnOn() {
  power.set(true);
  sendState();
}

// A whole number from 0 to max, or -1
int numberArg(const char *name, int max) {
  String value = server.arg(name);
  if (value.length() == 0 || value.length() > 3) return -1;
  for (unsigned int i = 0; i < value.length(); i++) {
    if (!isDigit(value[i])) return -1;
  }
  return value.toInt() <= max ? value.toInt() : -1;
}

void handleBrightness() {
  int value = numberArg("brightness", 255);
  if (value < 0) {
    badRequest();
    return;
  }
  brightness = value;
  Serial.println("B" + String(brightness));
  settingsChanged();
  done();
}

void handleMsg() {
  String msg = server.arg("msg");
  msg.replace('\r', ' ');
  msg.replace('\n', ' '); // a newline would start a new command
  if (msg.length() == 0) {
    badRequest();
    return;
  }
  if (msg.length() >= MESSAGE_SIZE) {
    msg.remove(MESSAGE_SIZE - 1);
  }

  history.add(msg.c_str());
  settingsChanged();
  turnOn();
  Serial.println("T" + msg);
  done();
}

void handleDeleteMsg() {
  if (history.remove(server.arg("msg").c_str())) settingsChanged();
  done(); // already gone is fine, for instance after deleting from two phones
}

void handlePower() {
  int on = numberArg("on", 1);
  if (on < 0) {
    badRequest();
    return;
  }
  power.set(on);
  sendState();
  done();
}

void handleNext() {
  turnOn();
  Serial.println("N");
  done();
}

void handleFont() {
  int value = numberArg("font", 1);
  if (value < 0) {
    badRequest();
    return;
  }
  fontChoice = value;
  Serial.println("Y" + String(fontChoice));
  settingsChanged();
  done();
}

// Store a picture typed into the web page. One with the same name is replaced.
void handlePicture() {
  const String &source = server.arg("source");
  static PictureConverter converter;
  PictureInfo info;
  if (!converter.convert(source.c_str(), 0, info, [](const char *) {})) { // check it first
    server.send(400, "text/plain", converter.error);
    return;
  }
  int slot = -1;
  long total = info.size();
  for (int i = PICTURES_MAX - 1; i >= 0; i--) {
    if (!havePicture[i] && (slot < 0 || !havePicture[slot])) slot = i;
    if (havePicture[i] && strcmp(pictureInfo[i].name, info.name) == 0) slot = i;
  }
  for (int i = 0; i < PICTURES_MAX; i++) {
    if (havePicture[i] && i != slot) total += pictureInfo[i].size();
  }
  if (slot < 0 || total > PICTURE_SPACE) {
    server.send(400, "text/plain", "The sign has no room: delete a picture first");
    return;
  }

  // The hash covers the slot number, so work it out afresh before writing
  converter.convert(source.c_str(), slot, info, [](const char *) {});
  File f = LittleFS.open(PICTURE_TEMP, "w");
  bool good = f;
  if (good) {
    char header[80];
    pictureHeader(info, header, sizeof(header));
    f.print(header);
    f.print('\n');
    converter.convert(source.c_str(), slot, info, [&](const char *line) {
      size_t len = strlen(line);
      good = good && f.write((const uint8_t *)line, len) == len && f.write('\n') == 1;
    });
    f.close();
  }
  if (sending) sending.close(); // it may be the one being replaced
  if (!good || !LittleFS.rename(PICTURE_TEMP, pictureFile(slot))) {
    server.send(500, "text/plain", "Cannot save the picture");
    return;
  }
  pictureInfo[slot] = info;
  havePicture[slot] = true;
  triedAt[slot] = 0;
  sendPlaylist();
  done();
}

void handleDeletePicture() {
  int id = numberArg("id", PICTURE_ID + PICTURES_MAX - 1);
  if (!isPictureId(id) || !havePicture[id - PICTURE_ID]) {
    badRequest();
    return;
  }
  int slot = id - PICTURE_ID;
  if (sending) sending.close();
  LittleFS.remove(pictureFile(slot));
  havePicture[slot] = false;
  triedAt[slot] = 0;
  sendPlaylist();
  done();
}

void handleSpeed() {
  int value = numberArg("speed", SPEED_MAX);
  if (value < SPEED_MIN) {
    badRequest();
    return;
  }
  scrollSpeed = value;
  sendSpeed();
  settingsChanged();
  done();
}

void handlePattern() {
  int id = numberArg("id", PICTURE_ID + PICTURES_MAX - 1);
  if (id < 0 || (id >= PATTERNS && !(isPictureId(id) && havePicture[id - PICTURE_ID]))) {
    badRequest();
    return;
  }
  turnOn();
  String name = id < PATTERNS ? PATTERN_NAMES[id] : "";
  if (name == "Flash") {         // these three have their own commands,
    Serial.println("F");         // which older Teensy firmware also knows
  } else if (name == "White") {
    Serial.println("W");
  } else if (name == "Clear") {
    Serial.println("Z");
  } else {
    Serial.println("S" + String(id));
  }
  done();
}

// Over-the-air updates and the matrixsign.local name
void startServices() {
  ArduinoOTA.setHostname(HOSTNAME);
  ArduinoOTA.setPassword(OTA_PASSWORD);
  // Show progress on the sign. The web page does not respond during an upload.
  ArduinoOTA.onStart([]() {
    if (changedAt) changedAt = millis() - SAVE_DELAY; // save before restarting
    saveSettings();
    Serial.println("U0");
  });
  ArduinoOTA.onProgress([](unsigned int sent, unsigned int total) {
    static int last = -1;
    int percent = total ? sent / (total / 100 + 1) : 0;
    if (percent / 5 != last / 5) Serial.println("U" + String(percent));
    last = percent;
  });
  ArduinoOTA.onEnd([]() {
    Serial.println("U100");
  });
  ArduinoOTA.begin(); // also starts mDNS
  MDNS.addService("http", "tcp", 80);
  servicesStarted = true;
}

// Report Wi-Fi changes and nudge the connection if it has been down a while.
// Lines starting '#' are ignored by the Teensy.
void checkWiFi() {
  bool connected = WiFi.status() == WL_CONNECTED;
  if (connected != wasConnected) {
    wasConnected = connected;
    if (connected) {
      Serial.print("# Connected, IP address: ");
      Serial.println(WiFi.localIP());
      if (!servicesStarted) {
        startServices();
      }
    } else {
      Serial.println("# Wi-Fi lost");
    }
    lastConnected = millis();
  }
  if (connected) {
    lastConnected = millis();
  } else if (millis() - lastConnected >= RECONNECT_INTERVAL) {
    // Reconnect rather than reboot, which would lose the time
    Serial.println("# Retrying Wi-Fi");
    WiFi.disconnect();
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    lastConnected = millis();
  }
}

void setup(void) {
  pinMode(led, OUTPUT);
  digitalWrite(led, 0);
  Serial.setRxBufferSize(1024); // reports are long when there are many pictures
  Serial.begin(115200);
  Serial.println(); // end any boot noise before the first real line

  // Connect in the background so the schedule runs even without Wi-Fi
  WiFi.mode(WIFI_STA);
  WiFi.hostname(HOSTNAME);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  configTime(TIMEZONE, NTP_SERVER);

  if (LittleFS.begin()) {
    loadSettings();
    loadPictures();
  } else {
    Serial.println("# No file system; settings will not be saved");
  }

  server.on("/", handleRoot);
  server.on("/status", handleStatus);
  server.on("/bright", HTTP_POST, handleBrightness);
  server.on("/msg", HTTP_POST, handleMsg);
  server.on("/msg/delete", HTTP_POST, handleDeleteMsg);
  server.on("/power", HTTP_POST, handlePower);
  server.on("/next", HTTP_POST, handleNext);
  server.on("/font", HTTP_POST, handleFont);
  server.on("/speed", HTTP_POST, handleSpeed);
  server.on("/pattern", HTTP_POST, handlePattern);
  server.on("/picture", HTTP_POST, handlePicture);
  server.on("/picture/delete", HTTP_POST, handleDeletePicture);
  server.onNotFound(handleNotFound);
  server.begin();
  Serial.println("# HTTP server started");
  digitalWrite(led, 1);
}

void loop(void) {
  readTeensy();
  checkWiFi();
  update();
  saveSettings();
  syncPictures();
  server.handleClient();
  if (servicesStarted) {
    ArduinoOTA.handle(); // also keeps mDNS running
  }
}
