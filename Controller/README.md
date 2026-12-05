# Controller
D1 mini WiFi to serial interface for the [LED Matrix sign](../README.md)

Provides a web server at http://matrixsign.local/ with a live clock, the versions
of both boards, and:
 - Custom scrolling message
 - A brightness slider that acts as you move it
 - Turning the sign on or off until the next scheduled change
 - Buttons for each pattern, showing the current and next ones
 - Re-sending the last five messages; these and the brightness survive a power cut

![image](https://user-images.githubusercontent.com/1058493/205345115-5524b5ef-33e5-4ca7-98e3-5336eaf934be.png)

Syncs to NTP to determine the time (UK time zone), and turns the display on at
sunset and off at 1.00am. Until the time is known the display stays on. Set your
location in `secrets.h` and the off time in [schedule.h](schedule.h).

Sends a greeting for the date, such as the number of sleeps until Christmas, and
starts a countdown in the last minute of the year. Add occasions in
[calendar.h](calendar.h); changes there only need the D1 updating.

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
| `N` | Resume the rotation and skip to the next |
| `R<id>[:<seconds>],...` | Set the rotation: patterns 0-10, each shown for 20 s unless it says otherwise (1-600) |
| `G<greeting>` | Greeting to include in the rotation (up to 80 characters, scrolling if too wide); `G` alone removes it |
| `C<1-99>` | Count down this many seconds, then celebrate the New Year |
| `S<0-13>` | Hold one pattern; `N` resumes the rotation |
| `W` | Full white |
| `F` | Flash colours |
| `Z` | Clear |
| `Y0` / `Y1` | Original / proportional font |
| `U<0-100>` | Show upload progress |
| `Hhang` | Freeze, to test that the watchdog resets the board after 8 s |
| `#...` | Log line, ignored |

Every two seconds, and whenever the rotation moves on, the Teensy reports
`!<version> <mode> <current> <next> <seconds since reset> <w or ->` on its
hardware serial port; `w` means the watchdog caused that reset. This needs its
TX wired to the D1's RX.

The rotation alternates text with effects. The Teensy has a built-in list
([rotation.h](../Display/rotation.h)), which `R` replaces. When there is more
than one greeting for the day, the D1 moves to the next each time one has been
shown.
