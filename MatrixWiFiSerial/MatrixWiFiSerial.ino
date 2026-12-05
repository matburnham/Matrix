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
#include "schedule.h"
#include "secrets.h" // copy secrets.example.h to secrets.h

#define HOSTNAME "matrixsign"
#define BUFFER_SIZE (2000)
#define MAX_MESSAGE (399)

#define TIMEZONE "GMT0BST,M3.5.0/1,M10.5.0" // UK, including summer time
#define NTP_SERVER "europe.pool.ntp.org"

#define SEND_INTERVAL      (30 * 1000UL)     // repeat power state, in case the Teensy restarts
#define RECONNECT_INTERVAL (5 * 60 * 1000UL)

ESP8266WebServer server(80);

const int led = LED_BUILTIN;

PowerState power;
bool sentPower = true;        // the Teensy starts switched on
unsigned long lastSend = 0;
unsigned long lastConnected = 0;
bool wasConnected = false;
bool servicesStarted = false;

// The clock reads 1970 until the first successful NTP sync
bool timeValid(time_t t) {
  return t > 1700000000;
}

void sendPower() {
  Serial.println(power.isOn() ? "P1" : "P0");
  sentPower = power.isOn();
  lastSend = millis();
}

void updatePower() {
  time_t now = time(nullptr);
  bool scheduled = true; // stay on until we know the time
  if (timeValid(now)) {
    struct tm t;
    localtime_r(&now, &t);
    scheduled = scheduledOn(t.tm_hour, t.tm_min);
  }

  bool wasScheduled = power.lastScheduled;
  bool on = power.update(scheduled);

  if (on != sentPower) {
    sendPower();
    if (on && scheduled && !wasScheduled) {
      Serial.println("N"); // start each evening with the rotating patterns
    }
  } else if (millis() - lastSend >= SEND_INTERVAL) {
    sendPower();
  }
}

void handleRoot() {
  digitalWrite(led, 0);
  static char temp[BUFFER_SIZE];
  char date[32] = "not yet synchronised";
  time_t now = time(nullptr);
  if (timeValid(now)) {
    struct tm t;
    localtime_r(&now, &t);
    strftime(date, sizeof(date), "%d/%m/%Y %H:%M:%S", &t);
  }
  int sec = millis() / 1000;
  int min = sec / 60;
  int hr = min / 60;

  snprintf(temp, BUFFER_SIZE,
    "<html>\n\
      <head>\n\
        <title>Matrix sign</title>\n\
        <style>\n\
          body { background-color: #cccccc; font-family: Arial, Helvetica, Sans-Serif; Color: #000088; }\n\
        </style>\n\
      </head>\n\
      <body>\n\
        <h1>Matrix sign</h1>\n\
        <p>Date: %s</p>\n\
        <p>Sign is %s%s</p>\n\
        <p>Uptime: %02d:%02d:%02d</p>\n\
        <form action='/msg' method='post'>\n\
          <label for='fname'>Message:</label><br>\n\
          <input type='text' id='msg' name='msg' maxlength='399'><br>\n\
          <input type='submit' value='Send'>\n\
        </form>\n\
        <form action='/bright' method='post'>\n\
          <label for='fname'>Brightness:</label><br>\n\
          <input type='text' id='msg' name='brightness' value='32'><br>\n\
          <input type='submit' value='Set'>\n\
        </form>\n\
        <form action='/set' method='post'>\n\
          <input type='submit' name='cmd' value='On'>\n\
          <input type='submit' name='cmd' value='Flash'>\n\
          <input type='submit' name='cmd' value='White'>\n\
          <input type='submit' name='cmd' value='Clear'>\n\
          <input type='submit' name='cmd' value='Off'>\n\
          <input type='submit' name='cmd' value='Next'>\n\
        </form>\n\
      </body>\n\
    </html>",
    date,
    power.isOn() ? "on" : "off", power.override_ < 0 ? "" : " (manual)",
    hr, min % 60, sec % 60
  );
  server.send(200, "text/html", temp);
  digitalWrite(led, 1);
}

void handleNotFound() {
  String message = "File Not Found\n\n";
  message += "URI: ";
  message += server.uri();
  message += "\nMethod: ";
  message += (server.method() == HTTP_GET) ? "GET" : "POST";
  message += "\nArguments: ";
  message += server.args();
  message += "\n";

  for (uint8_t i = 0; i < server.args(); i++) {
    message += " " + server.argName(i) + ": " + server.arg(i) + "\n";
  }

  server.send(404, "text/plain", message);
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
  sendPower();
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
    sendPower();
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
  updatePower();
  server.handleClient();
  if (servicesStarted) {
    ArduinoOTA.handle(); // also keeps mDNS running
  }
}
