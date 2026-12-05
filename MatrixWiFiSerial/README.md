# MatrixWiFiSerial
D1 mini WiFi to serial interface for the [LED Matrix sign](../README.md)

Provides a web server at http://matrixsign.local/ to allow:
 - Custom scrolling message
 - Brightness control (0-255)
 - Turning the sign on or off until the next scheduled change
 - Test functions for flashing colour, full white, clear display and skip to next display

![image](https://user-images.githubusercontent.com/1058493/205345115-5524b5ef-33e5-4ca7-98e3-5336eaf934be.png)

Syncs to NTP to determine the time (UK time zone), and turns the display on at
4.00pm and off at 1.00am. Until the time is known the display stays on. Change
the hours in [schedule.h](schedule.h).

## Setup
1. Copy `secrets.example.h` to `secrets.h` and fill in the Wi-Fi details and an
   update password.
2. Install by USB: `pio run -e d1_mini -t upload`, or use the Arduino IDE.
3. Later updates can go over Wi-Fi: `OTA_PASSWORD=... pio run -e d1_mini_ota -t upload`,
   or pick the network port in the Arduino IDE.

## Serial protocol
One command per line, at 115200 baud. The Teensy accepts these on either its
USB or hardware serial port.

| Command | Action |
|---|---|
| `T<message>` | Scroll a message (up to 399 characters) |
| `B<0-255>` | Set brightness |
| `P1` / `P0` | Display on / off |
| `X` | Same as `P0` |
| `N` | Resume rotating patterns and skip to the next |
| `W` | Full white |
| `F` | Flash colours |
| `Z` | Clear |
| `#...` | Log line, ignored |
