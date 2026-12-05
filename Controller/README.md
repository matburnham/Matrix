# Controller
D1 mini WiFi to serial interface for the [LED Matrix sign](../README.md)

Provides a web server at http://matrixsign.local/ with a live clock, the versions
of both boards, and:
 - Custom scrolling message
 - A brightness slider that acts as you move it, and one for scrolling speed
 - Turning the sign on or off until the next scheduled change
 - Buttons for each pattern, in the order of the rotation and showing the current
   and next ones, with the test patterns kept apart
 - Adding [pictures](#pictures), without reprogramming the Teensy
 - Re-sending or deleting the last five messages; these and the brightness
   survive a power cut

![image](https://user-images.githubusercontent.com/1058493/205345115-5524b5ef-33e5-4ca7-98e3-5336eaf934be.png)

Syncs to NTP to determine the time (UK time zone), and turns the display on at
sunset and off at 1.00am. Until the time is known the display stays on. Set your
location in `secrets.h` and the off time in [schedule.h](schedule.h).

Sends a greeting for the date, such as the number of sleeps until Christmas, and
starts a countdown in the last minute of the year. Add occasions in
[calendar.h](calendar.h); changes there only need the D1 updating.

## Pictures
Type or paste a picture into the web page. The D1 stores it and sends it to the
Teensy, and again whenever the Teensy has restarted. Try them out first in the
[emulator](../README.md#emulator).

```
name Tree
move still
background snow
colour G 00a000
colour Y ffaa00 twinkle
frame
....Y....
....G....
...GGG...
..GGGGG..
..GYGGG..
.GGGGYGG.
GGGGGGGGG
....G....
```

Settings come first, one per line; lines starting `//` are ignored. Each `frame`
is followed by exactly 8 rows, in which `.` is clear and every other character
needs a `colour`. Rows of different lengths are padded on the right.

| Setting | Values | If left out |
|---|---|---|
| `name` | Up to 23 characters; saving the same name replaces the picture | Picture |
| `colour` | A character, then `rrggbb`, then optionally `twinkle`, `flicker`, `hue` (changing rainbow), `blink` or `blink2` (blinks alternately with `blink`) | |
| `move` | `still`, `left`, `right`, `up`, `down`, `bounce` | still |
| `speed` | Milliseconds to move one pixel, 10-10000 | 50 |
| `animate` | Milliseconds per frame, 0-60000; 0 shows only the first | 500 |
| `tile` | `yes` repeats the picture across the sign | no |
| `gap` | Clear columns between repeats | 0 |
| `x` | Columns from the left, when still, tiled, or moving up or down | Centred (0 if tiled) |
| `background` | `none`, `snow`, `stars`, `trail` (sparkles behind, moving left or right), `fireworks` | none |
| `rotate` | `yes` or `no`: whether to join the rotation | yes |
| `seconds` | 1-600, for each turn in the rotation | About 20, in whole passes if crossing |

The sign has room for 16 pictures and 16384 pixels altogether (width x 8 x
frames, summed). A typed picture can be up to 8000 characters.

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
| `R<id>[:<seconds>],...` | Set the rotation: patterns 0-10 and pictures 20-35, each shown for 20 s unless it says otherwise (1-600) |
| `G<greeting>` | Greeting to include in the rotation (up to 80 characters, scrolling if too wide); `G` alone removes it |
| `C<1-99>` | Count down this many seconds, then celebrate the New Year |
| `S<number>` | Hold one pattern (0-13) or picture (20-35); `N` resumes the rotation |
| `V<10-100>` | Milliseconds for scrolling text to move one column (25 unless set) |
| `I...` | Pictures, [below](#picture-commands) |
| `W` | Full white |
| `F` | Flash colours |
| `Z` | Clear |
| `Y0` / `Y1` | Original / proportional font |
| `U<0-100>` | Show upload progress |
| `Hhang` | Freeze, to test that the watchdog resets the board after 8 s |
| `#...` | Log line, ignored |

Every two seconds, and whenever the rotation moves on, the Teensy reports
`!<version> <mode> <current> <next> <seconds since reset> <w or -> <pictures>` on
its hardware serial port; `w` means the watchdog caused that reset, and
`<pictures>` is `<slot>:<hash>,...` for those held, or `-`. This needs its TX
wired to the D1's RX.

The rotation alternates text with effects. The Teensy has a built-in list
([rotation.h](../Display/rotation.h)), which `R` replaces. When there is more
than one greeting for the day, the D1 moves to the next each time one has been
shown.

### Picture commands
Slots are 0-15; a picture in slot n is number 20+n. A picture is sent as:

| Command | Meaning |
|---|---|
| `I<slot> <width> <frames> <motion> <tile> <speed> <animate> <background> <x> <gap>` | Start; motion is one of `slrudb`, tile 0 or 1, background one of `nstrf` |
| `IC<slot> <c><rrggbb><effect> ...` | Colours, up to 32; effect is one of `-tfhbc` |
| `ID<slot> <frame> <row> <column> <pixels>` | Part of a row, top row 0; anything not sent is clear |
| `IE<slot> <hash>` | Finish; the 32-bit FNV-1a hash, in hex, of the lines above, each followed by a newline |
| `IX<slot>` or `IX*` | Delete one or all |

Starting a picture removes whatever was in its slot. One with the wrong hash is
discarded, and the D1 sends it again.
