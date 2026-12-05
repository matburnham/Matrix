# Matrix
Teensy 3.2-based LED matrix sign

![image](https://user-images.githubusercontent.com/1058493/205346087-ccd63625-8efa-4e3e-bb0c-18db915ec596.png)

![image](https://user-images.githubusercontent.com/1058493/205345946-09c51927-3937-4bb8-a48f-28f4958f053e.png)

![image](https://user-images.githubusercontent.com/1058493/205346235-882ea2ac-6799-47c0-a02d-baf6b99df9e0.png)

![image](https://user-images.githubusercontent.com/1058493/205346378-04ebad17-d5c5-4213-8cda-22edbfd23717.png)

![image](https://user-images.githubusercontent.com/1058493/205346557-eb6f875f-759b-44d1-99c7-d255edf26500.png)

WiFi control via an [additional D1 Mini](MatrixWiFiSerial/README.md).

## Which board does what
The sign has two processors, joined by a serial link (115200 baud, one command
per line; see the [protocol](MatrixWiFiSerial/README.md#serial-protocol)).

| | Teensy 3.2 ([Matrix/](Matrix/)) | D1 mini, ESP8266 ([MatrixWiFiSerial/](MatrixWiFiSerial/)) |
|---|---|---|
| Role | Draws everything on the LEDs | Decides what should be shown |
| Contains | Patterns, snow, fonts, scrolling, countdown display, upload bar | Wi-Fi, web page, clock, sunset and display hours, greetings and dates, message history |
| Remembers through a power cut | Nothing | Brightness, font and recent messages |
| Update by | USB only | USB, or over Wi-Fi |

The pattern rotation runs on the Teensy, so the sign keeps going if the D1 is
busy or restarting. The pattern list is in both: `gPatterns` in
`Matrix/Matrix.ino` and `PATTERN_NAMES` in `MatrixWiFiSerial/ui.h`.

## Layout
 - [Matrix/](Matrix/): Teensy sketch, which drives the LEDs
 - [MatrixWiFiSerial/](MatrixWiFiSerial/): D1 mini sketch, with the web page and schedule
 - [tests/](tests/): tests that run on a PC with `sh tests/run.sh`
 - [sim/](sim/): sign emulator
 - [fonts/](fonts/): the proportional font

## Emulator
`sh sim/run.sh` builds the real Teensy sketch for a PC and shows the sign at
http://localhost:8000/, with buttons for sending it commands. It accepts
connections from other computers on your network. Build the Teensy
sketch once first, to fetch the libraries. Colours and timing are approximate,
and the D1 mini is not emulated.

## Font
Edit [fonts/sign.txt](fonts/sign.txt) and run the emulator again, which
regenerates `Matrix/FontSign.h` (or run `python3 tools/makefont.py`). Choose the
font from the sign's web page.

## Building
Each sketch folder opens in the Arduino IDE, or builds with `pio run` using its
`platformio.ini`. The Teensy sketch needs FastLED 3.5.0 (newer versions break LEDMatrix), OctoWS2811,
[LEDMatrix](https://github.com/AaronLiddiment/LEDMatrix) and
[LEDText](https://github.com/AaronLiddiment/LEDText). Update both boards
together, as they share a serial protocol.

Reference:
* https://www.reddit.com/r/FastLED/wiki/index/user_examples

Inspiration:
* https://wokwi.com/arduino/libraries/FastLED

Useful online tools for testing out new patterns:
* https://wokwi.com/arduino/libraries/FastLED/XYMatrix
* https://editor.soulmatelights.com/
