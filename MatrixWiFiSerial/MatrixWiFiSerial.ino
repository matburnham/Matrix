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
#include "secrets.h" // copy secrets.example.h to secrets.h
#include "schedule.h"
#include "calendar.h"

#define HOSTNAME "matrixsign"
#define MAX_MESSAGE (399)

#define TIMEZONE "GMT0BST,M3.5.0/1,M10.5.0" // UK, including summer time
#define NTP_SERVER "europe.pool.ntp.org"

#define SEND_INTERVAL      (30 * 1000UL)     // repeat the state, in case the Teensy restarts
#define GREETING_PERIOD    (80)              // seconds before moving to the next of the day's greetings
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
String greeting;              // today's greeting, empty if none
String sentGreeting;
int onTime = -1;              // today's sunset in local minutes, -1 until the time is known
int countdownYear = 0;        // so the New Year countdown is only started once

// The clock reads 1970 until the first successful NTP sync
bool timeValid(time_t t) {
  return t > 1700000000;
}

void sendState() {
  Serial.println(power.isOn() ? "P1" : "P0");
  sentPower = power.isOn();
  if (timeValid(time(nullptr))) {
    Serial.println("G" + greeting);
    sentGreeting = greeting;
  }
  lastSend = millis();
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
    greeting = g.count ? g.text[(now / GREETING_PERIOD) % g.count] : "";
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

const char PAGE_HEAD[] PROGMEM = R"html(<!DOCTYPE html>
<html lang="en"><head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Matrix sign</title>
<style>
body { font-family: system-ui, sans-serif; background: #0b1d2a; color: #fff; max-width: 30em; margin: auto; padding: 1em; }
h1 { color: #ff5a5f; }
form { background: #16324a; border-radius: .6em; padding: 1em; margin-bottom: 1em; }
input, button { font-size: 1.1em; border-radius: .4em; border: 0; padding: .7em; box-sizing: border-box; }
input[type=text], input[type=range] { width: 100%; margin: .5em 0; }
button { background: #2e8b57; color: #fff; width: 100%; }
.grid { display: grid; grid-template-columns: 1fr 1fr 1fr; gap: .6em; }
</style></head><body>
<h1>Matrix sign</h1>
)html";

const char PAGE_BUTTONS[] PROGMEM = R"html(<form action="/set" method="post" class="grid">
<button name="cmd" value="On">On</button>
<button name="cmd" value="Off">Off</button>
<button name="cmd" value="Next">Next</button>
<button name="cmd" value="Flash">Flash</button>
<button name="cmd" value="White">White</button>
<button name="cmd" value="Clear">Clear</button>
</form>
<form action="/msg" method="post">
<label for="msg">Message</label>
<input type="text" id="msg" name="msg" maxlength="399" required>
<button>Send</button>
</form>
)html";

String twoDigits(int n) {
  return (n < 10 ? "0" : "") + String(n);
}

void handleRoot() {
  digitalWrite(led, 0);
  String page;
  page.reserve(3000);
  page += FPSTR(PAGE_HEAD);

  page += F("<p>Sign is <b>");
  page += power.isOn() ? "on" : "off";
  page += "</b>";
  if (power.override_ >= 0) page += F(" (manual, until the next scheduled change)");
  page += F("</p>");

  time_t now = time(nullptr);
  if (timeValid(now)) {
    struct tm t;
    localtime_r(&now, &t);
    char date[32];
    strftime(date, sizeof(date), "%a %d %b, %H:%M", &t);
    page += "<p>" + String(date) + "<br>Comes on at sunset, " + twoDigits(onTime / 60) + ":" + twoDigits(onTime % 60) + "; off at 01:00";
    if (greeting.length()) page += "<br>Showing: " + greeting; // greetings are our own text, so need no escaping
    page += F("</p>");
  } else {
    page += F("<p>Waiting for the time</p>");
  }

  page += FPSTR(PAGE_BUTTONS);
  page += F("<form action=\"/bright\" method=\"post\"><label for=\"b\">Brightness</label>"
            "<input type=\"range\" id=\"b\" name=\"brightness\" min=\"1\" max=\"255\" value=\"");
  page += String(brightness);
  page += F("\"><button>Set</button></form>");

  unsigned long mins = millis() / 60000;
  page += "<p><small>Up " + String(mins / 1440) + " days " + twoDigits(mins / 60 % 24) + ":" + twoDigits(mins % 60) + "</small></p></body></html>";

  server.send(200, "text/html", page);
  digitalWrite(led, 1);
}

void handleNotFound() {
  server.send(404, "text/plain", "File Not Found");
}

void redirectHome() {
  server.sendHeader("Location", "/", true);
  server.send(302, "text/plain", "");
}

void badRequest() {
  server.send(400, "text/plain", "400: Invalid Request");
}

// Asking to see something turns the sign on, even outside display hours
void turnOn() {
  power.set(true);
  sendState();
}

void handleBrightness() {
  String value = server.arg("brightness");
  value.trim();
  bool valid = value.length() > 0 && value.length() <= 3;
  for (unsigned int i = 0; i < value.length(); i++) {
    valid = valid && isDigit(value[i]);
  }
  if (!valid || value.toInt() > 255) {
    badRequest();
    return;
  }

  brightness = value.toInt();
  Serial.println("B" + value);
  redirectHome();
}

void handleMsg() {
  String msg = server.arg("msg");
  msg.replace('\r', ' ');
  msg.replace('\n', ' '); // a newline would start a new command
  if (msg.length() == 0) {
    badRequest();
    return;
  }
  if (msg.length() > MAX_MESSAGE) {
    msg.remove(MAX_MESSAGE);
  }

  turnOn();
  Serial.println("T" + msg);
  redirectHome();
}

void handleSet() {
  String webCmd = server.arg("cmd");
  const char *cmd = nullptr;
  if (webCmd == "Flash") {
    cmd = "F";
  } else if (webCmd == "White") {
    cmd = "W";
  } else if (webCmd == "Clear") {
    cmd = "Z";
  } else if (webCmd == "Next" || webCmd == "On") {
    cmd = "N";
  } else if (webCmd == "Off") {
    power.set(false);
    sendState();
    redirectHome();
    return;
  } else {
    badRequest();
    return;
  }

  turnOn();
  Serial.println(cmd);
  redirectHome();
}

// Over-the-air updates and the matrixsign.local name
void startServices() {
  ArduinoOTA.setHostname(HOSTNAME);
  ArduinoOTA.setPassword(OTA_PASSWORD);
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
  Serial.begin(115200);
  Serial.println(); // end any boot noise before the first real line

  // Connect in the background so the schedule runs even without Wi-Fi
  WiFi.mode(WIFI_STA);
  WiFi.hostname(HOSTNAME);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  configTime(TIMEZONE, NTP_SERVER);

  server.on("/", handleRoot);
  server.on("/bright", handleBrightness);
  server.on("/msg", handleMsg);
  server.on("/set", handleSet);
  server.onNotFound(handleNotFound);
  server.begin();
  Serial.println("# HTTP server started");
  digitalWrite(led, 1);
}

void loop(void) {
  checkWiFi();
  update();
  server.handleClient();
  if (servicesStarted) {
    ArduinoOTA.handle(); // also keeps mDNS running
  }
}
