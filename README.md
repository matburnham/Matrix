# Matrix
Teensy 3.2-based LED matrix sign

![image](https://user-images.githubusercontent.com/1058493/205346087-ccd63625-8efa-4e3e-bb0c-18db915ec596.png)

![image](https://user-images.githubusercontent.com/1058493/205345946-09c51927-3937-4bb8-a48f-28f4958f053e.png)

![image](https://user-images.githubusercontent.com/1058493/205346235-882ea2ac-6799-47c0-a02d-baf6b99df9e0.png)

![image](https://user-images.githubusercontent.com/1058493/205346378-04ebad17-d5c5-4213-8cda-22edbfd23717.png)

![image](https://user-images.githubusercontent.com/1058493/205346557-eb6f875f-759b-44d1-99c7-d255edf26500.png)

WiFi control via an [additional D1 Mini](Controller/README.md).

## Examples
These are drawn by the [emulator](#emulator).

Santa, their sleigh and reindeer flying across the sign, at four moments:

![Santa's sleigh and reindeer crossing the sign](images/santa.png)

From the top: "Merry Christmas" in the original font and then the proportional
one, two greetings, and part of a scrolling message:

![Text on the sign in both fonts](images/fonts.png)

## Web page
The sign's page is at http://matrixsign.local/, shown here on a phone with
example data.

<img src="images/web.png" width="390" alt="The sign's web page on a phone">

### What the pattern buttons mean
| Button looks | Meaning |
|---|---|
| Red, solid gold border | On the sign now |
| Dashed gold border | Next in the rotation |
| Green | Any other pattern or picture; tap to hold it |
| Grey, under "Test patterns" | Flash, White and Clear, for testing the LEDs; red when one is showing |

The line above the buttons says the same in words: "Now", "Holding", "Showing
your message", "Counting down" or "Switched off", then usually what is next.

 - **Rotating** is the normal state. The buttons are in the order the rotation
   first reaches them, but text ("Greeting" and "Merry Christmas", taking turns)
   comes between the other patterns. So the dashed border moves along one button,
   jumps back to a text one, then jumps forward again.
 - **Holding:** tapping a button keeps that pattern on the sign until you tap
   another or "Next / resume rotation". The rotation carries on unseen, so
   nothing is marked as next.
 - **A message** you send keeps coming round until you choose something else. No
   button is red while it shows.

### The rest of the page
 - The top button turns the sign on or off until the next scheduled change.
   Choosing a pattern or sending a message also turns it on.
 - "Send again" repeats an earlier message; ✕ deletes it.
 - At the bottom are the versions on the two boards: "Web module" is the D1 mini
   and "Sign" is the Teensy. They can differ if only one needed updating.

## Which board does what
The sign has two processors, joined by a serial link (115200 baud, one command
per line; see the [protocol](Controller/README.md#serial-protocol)).

| | Teensy 3.2 ([Display/](Display/)) | D1 mini, ESP8266 ([Controller/](Controller/)) |
|---|---|---|
| Role | Draws everything on the LEDs | Decides what should be shown |
| Contains | Patterns, snow, fonts, scrolling, countdown display, upload bar, watchdog | Wi-Fi, web page, clock, sunset and display hours, greetings and dates, message history, pictures |
| Remembers through a power cut | Nothing | Brightness, font, recent messages and pictures |
| Update by | USB only | USB, or over Wi-Fi |

The pattern rotation runs on the Teensy, so the sign keeps going if the D1 is
busy or restarting. New graphics can be added as
[pictures](Controller/README.md#pictures), which only involves the D1. The pattern list is in both: `gPatterns` in
`Display/Display.ino` and `PATTERN_NAMES` in `Controller/ui.h`.

## Layout
 - [Display/](Display/): Teensy sketch, which drives the LEDs
 - [Controller/](Controller/): D1 mini sketch, with the web page and schedule
 - [tests/](tests/): tests that run on a PC with `sh tests/run.sh`
 - [sim/](sim/): sign emulator
 - [fonts/](fonts/): the proportional font
 - [images/](images/): pictures for this page. Those of the sign are redrawn with
   `sh sim/run.sh --build-only && python3 tools/screenshots.py`; `web.png` is a
   browser screenshot

## Emulator
`sh sim/run.sh` builds the real Teensy sketch for a PC and shows the sign at
http://localhost:8000/, with buttons for sending it commands. It accepts
connections from other computers on your network. Build the Teensy
sketch once first, to fetch the libraries. Colours and timing are approximate,
and the D1 mini is not emulated.

## Font
Edit [fonts/sign.txt](fonts/sign.txt) and run the emulator again, which
regenerates `Display/FontSign.h` (or run `python3 tools/makefont.py`). Choose the
font from the sign's web page.

## Building
Both build with `pio run` using their `platformio.ini`. They also open in the
Arduino IDE, but build the Teensy sketch with `pio`, which gives its serial port
the larger buffers it needs. The Teensy sketch needs FastLED 3.5.0 (newer versions break LEDMatrix), OctoWS2811,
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
