# leds_20x20gridLights_rpico — 20×20 Christmas Light Grid (Raspberry Pi Pico W)

A 400-pixel (20×20) addressable LED grid driven by a Raspberry Pi Pico W. Patterns are selected over Wi-Fi with plain-text UDP commands, and firmware can be updated over the air (OTA).

This project starts from `20251126_RPICO_djoLightsGrid_v001` (copied on 2026-11-21). The known v001 issues have been fixed; see the [Changelog](#changelog).

---

## Hardware

| Item | Value |
|---|---|
| MCU | Raspberry Pi Pico W (RP2040 + CYW43 Wi-Fi) |
| LEDs | 400 pixels, one strip, arranged 20 × 20 |
| Data pin | GPIO 16 |
| Protocol | 800 kHz WS281x-style (`NEO_KHZ800`) |
| Color order | `NEO_RGB` (verified on hardware 2026-11-21) |
| Default brightness | `strip.setBrightness(60)` (about 24% of full) |
| Status LED | Onboard `LED_BUILTIN` blinks at 1 Hz (heartbeat), so you can see the loop is running |

**Wiring tips** (from the Adafruit NeoPixel guidance in the source):
- Put a 1000 µF capacitor across the pixel power leads.
- Put a 300–500 Ω resistor in series with the first pixel's data input.
- Keep the wire from the Pico to the first pixel short.
- Connect GND first if you have to connect while powered.

**Power budget.** WS281x pixels draw about 60 mA each at full white, so 400 pixels can draw up to about **24 A**. At brightness 60/255 the worst case is about 5.6 A. Size the supply and power injection before raising brightness. "Test with high brightness" is still on the to-do list.

---

## Build & Upload

**Toolchain:** Arduino IDE with the **Earle Philhower `arduino-pico`** core.

**Libraries:**
- `Adafruit_NeoPixel`
- `WiFi`, `WiFiUdp`, `ArduinoOTA`, `SimpleMDNS` (all included with arduino-pico)

**Required Tools menu settings:**
| Setting | Value | Why |
|---|---|---|
| Board | Raspberry Pi Pico W | Wi-Fi |
| Flash Size | 2MB (Sketch: 1MB, FS: 1MB) | OTA stages the new image in the FS area; with "no FS" or a smaller FS, OTA uploads fail. This setting is stored in the IDE, not the sketch, so check it on every new PC |
| IP/Bluetooth Stack | IPv4 Only | UDP control |

**Credentials:** Wi-Fi and OTA passwords live in `secrets.h`, which is git-ignored and not committed. On a fresh checkout, copy `secrets.h.example` to `secrets.h` and fill in your values. The sketch won't compile without it.

**Command-line compile check** (arduino-cli comes with Arduino IDE 2):
```bash
"/c/Program Files/Arduino IDE/resources/app/lib/backend/resources/arduino-cli.exe" compile --fqbn rp2040:rp2040:rpipicow:flash=2097152_1048576,ipbtstack=ipv4only .
```

**First flash:** over USB. **Later flashes:** over OTA. In the Arduino IDE, choose *Port → Network → `djoLightsGrid`*. The OTA password is in the sketch (`ota_password`).

| Network setting | Value |
|---|---|
| Wi-Fi | STA mode, SSID/password from `secrets.h` |
| OTA hostname | `djoLightsGrid` |
| OTA port | 2040 (default) |
| UDP control port | **5005** |

If Wi-Fi does not connect, the board prints `Connection Failed! Rebooting...`, waits 5 s and restarts, and keeps retrying. When it connects, it prints its IP address to Serial at 115200 baud.

---

## UDP Control Protocol

Send one UDP datagram that holds a command string. The board stores the whole payload as the **current mode**, and the mode stays active until the next packet arrives. Every packet gets an echo reply: `OK: <payload>`.

> The board trims leading and trailing whitespace (spaces, tabs, CR, LF), so `echo hb | nc -u ...` works. Matching is still **case-sensitive**, and any unrecognized command **turns the grid off**.

| Command | Effect |
|---|---|
| `santaHat` | **Boot default.** Red/green striped background, a 14×14 Santa hat drawn at (3,3), and falling snowflakes. |
| `tree` | Christmas tree with a pulsing gold star, twinkling ornaments, a red pot, and snow falling behind it onto a white ground row. |
| `hb` | Scrolls "HAPPY CHRISTMAS!" in warm yellow across a gold/cranberry banded background. |
| `redgrn` | Static: red and green alternate pixel by pixel along the strip. |
| `cchk` | Solid fill with the default color (90, 5, 10). |
| `cchkRRRGGGBBB` | Solid fill with a custom color. Each channel is **exactly 3 digits**, 000–255. Example: `cchk255000000` = red. A malformed value (wrong length, non-digits, over 255) falls back to the default color. |
| `loc` | Debug mode: one blue pixel walks the strip in index order, one step per frame (about 32 s per lap). Use it to work out the physical wiring order. |
| *(anything else)* | All pixels off. `off` works as an off command. |

### Sending commands

PowerShell:
```powershell
$u = New-Object System.Net.Sockets.UdpClient; $b = [Text.Encoding]::ASCII.GetBytes("hb"); $u.Send($b, $b.Length, "djoLightsGrid.local", 5005); $u.Close()
```

Python:
```python
import socket; socket.socket(socket.AF_INET, socket.SOCK_DGRAM).sendto(b"santaHat", ("djoLightsGrid.local", 5005))
```

If `djoLightsGrid.local` does not resolve, use the IP address printed on Serial. (`C:\Repos\leds_winC_UDP_CLIprog` may also work as a client.)

---

## Pixel Coordinate Mapping

All drawing goes through `setPixel(x, y, color)`. It ignores coordinates outside the grid, so shapes can be drawn partly off-screen. It then calls `XY(x, y)` to get the strip index.

The current mapping is **column-major with no zig-zag**:

```
index = x * HEIGHT + y        // (0,0) = top-left, y increases downward
```

```
        x=0   x=1   x=2  ...  x=19
y=0      0     20    40        380
y=1      1     21    41        381
...
y=19    19     39    59        399
```

Two earlier mappings are kept as comments in the sketch: a mirrored column-major version starting at the upper right, and a row-serpentine version. The current mapping was **verified on hardware with `loc` on 2026-11-21**. The `#define PIN 16 // Bottom RIGHT` comment is stale.

> Note: `redgrn`, `cchk`, `loc` and the `santaHat` background write to **raw strip indices**, not through `XY()`. Because 20 is divisible by 4, the `santaHat` 2-red/2-green background shows up as **horizontal bands** with the current mapping.

---

## Pattern Details

### Frame timing
`loop()` calls `ArduinoOTA.handle()` and `udpHandler()` on every pass. Pixel updates run only when `FRAME_DELAY` (80 ms, about 12.5 fps) has elapsed. Each frame draws one full image and then calls `strip.show()`. Patterns must not block: they draw one frame per call and keep their state in `static` variables. A blocking pattern starves OTA, which needs `handle()` at least every ~20 ms.

### `santaHat`
- **Palette:** 0 = transparent, 1 = red (220,10,15), 2 = white, 3 = light gray (the pom-pom).
- **Hat bitmap:** 14×14 in `santaHat[][]` (PROGMEM), drawn at offset (3,3). Palette index 0 pixels are skipped, so the background shows through.
- **Snow:** up to 12 flakes (`MAX_FLAKES`). Each empty slot has an 8% chance per frame to spawn a flake at the top row in a random column. Flakes fall one row per frame, drift −1/0/+1 columns at random, stay inside the left/right edges, and are removed when they leave the bottom. Flake color is (180,220,255).

### `tree` — Christmas tree
| Rows | Element | Color |
|---|---|---|
| 0–2 | Star (8 px). Pulses 70–100%, and two side sparkles flash at each pulse peak | gold (255,200,0), sparkle (255,255,200) |
| 3–16 | Three stacked tiers, row widths `TREE_WIDTHS[]` = 2,4,6,8 / 6,8,10,12 / 8…18, centered between columns 9 and 10 | green (0,110,10) |
| 17–18 | Pot, columns 8–11. It's red because brown renders poorly on LEDs | red (150,0,0) |
| 19 | Snowy ground | (110,130,160) |

- **Ornaments:** `initOrnaments()` places them once, at every tree pixel where `(x*7 + y*5) % 9 == 0`, skipping the top row. Colors cycle through red, gold, blue, magenta and white. Each ornament twinkles between 45% and 100% brightness on a sine wave with its own random phase.
- **Snow:** `drawFlakes()` is drawn first, so the tree covers the flakes and they appear to fall behind it. Flake state is shared with `santaHat`.
- **Tuning:** `TREE_WIDTHS[]` sets the tree shape, the `% 9` sets ornament density (a smaller number means more ornaments), and `ORN_COLORS[]` sets the ornament palette.

### `hb` — scrolling message
- **Font:** 5×7 bitmap font in PROGMEM with only 17 glyphs: space, `!`, and `A B C D G H I K M N P R S T Y`. Unknown characters draw as a space. To use new text, add glyphs to `FONT_CHARS` / `FONT_BITMAP` and update `NUM_CHARS`.
- **Message:** `MESSAGE = "HAPPY CHRISTMAS!"`, 16 chars × 6 px = 96 px wide. It is centered vertically (rows 6–12) and scrolls one pixel left per frame. When it has fully left the screen, it restarts at the right edge. One pass takes about 9.3 s.
- **Background:** gold (60,20,0) on rows 0–3 and 16–19, cranberry (60,0,0) on rows 4–15 (symmetric 4/12/4 bands).

---

## Code Map

| Section | Contents |
|---|---|
| Config | Wi-Fi/OTA credentials, UDP port, `rxBuf` (current mode, defaults to `"santaHat"`) |
| Strip setup | `PIN`, `WIDTH`, `HEIGHT`, `NUM_LEDS`, `strip` object |
| Font | `FONT_CHARS`, `FONT_BITMAP`, `getCharIndex`, `drawCharAt`, `messagePixelWidth`, `drawMessage` |
| Snow | `flakeX/Y/Active`, `drawFlakes()` |
| Santa hat | `palette[]`, `santaHat[][]`, `drawSantaHat()` |
| Tree | `TREE_WIDTHS[]`, `ORN_COLORS[]`, `initOrnaments()`, `drawTree(t)`, `scaledColor()` |
| Helpers | `XY()`, `setPixel()`, `parse3Digits()` |
| `setup()` | Serial, Wi-Fi + OTA, UDP, strip init, colors, flakes, RNG seed from `A0` |
| `loop()` | OTA + UDP servicing, 80 ms frame scheduler, `if/else` mode dispatch on `rxBuf`, heartbeat LED |
| `setupWifi()` | Wi-Fi connect/reboot loop, OTA callbacks |
| `udpHandler()` | Reads a packet into `rxBuf`, trims whitespace, logs it to Serial, sends the `OK:` echo |
| Pattern helpers (not yet wired to a command) | `rainbowNF()` (non-blocking rainbow), `cheapSin()` (triangle wave 0..max), `Wheel()` (color wheel) |

---

## Known Issues

- **No brightness or timing control over UDP.** Brightness is fixed at 60 and frame delay at 80 ms.

The v001 issues fixed in v002 are listed in the [Changelog](#changelog).

---

## Roadmap / To-Do

From v001:
- [ ] On/off schedule by time of day (needs NTP time sync)
- [ ] Separate night and day brightness levels
- [ ] Test at high brightness (check power supply and injection)

v002 candidates:
- [x] Christmas tree pattern (`tree`)
- [ ] Northern lights and opening-present patterns (mocked up, not yet ported)
- [x] Fix the v001 known issues
- [ ] Clean up how the mode dispatcher works (pattern table, trimmed and lowercase commands)
- [ ] UDP commands for brightness and speed
- [ ] Map the strip-index patterns to `XY()` so they look the same if the wiring changes

---

## Changelog

### v002 — 2026-11-21 (tree)
- Added the `tree` pattern: pulsing star, twinkling ornaments, red pot, snow falling behind the tree, and a snowy ground row. Ported from the browser mockup. Compiles at 407 KB flash (38%). **Not yet tested on hardware.**

### v002 — 2026-11-21
- New project created from `20251126_RPICO_djoLightsGrid_v001` (first as `20261121_RPICO_djoLightsGrid_v002`, then renamed to `leds_20x20gridLights_rpico` to match the other `leds_` projects). Firmware version: v002. The OTA/mDNS hostname stays `djoLightsGrid`.
- Added this README.
- **Fixes to v001 issues:**
  - `hb`: the background now fills all 20 rows. v001 left row 19 dark because it made only 19 `setPixel` calls. Bands are now a symmetric 4/12/4.
  - Off-by-one loops (`i <= NUMPIXELS`, and `i+1..i+3` writes up to index 403) now stop at `NUMPIXELS`. `cchk` uses `strip.fill()`.
  - The frame timer is now `millis() - lastFrameTime >= FRAME_DELAY`, which keeps working past the ~49.7-day `millis()` rollover.
  - UDP commands are trimmed of leading and trailing whitespace and newlines.
  - `cchk` validates its 9 digits and the 0–255 range, and falls back to the default color when they are bad.
  - `cheapSin()` second half returns `2*max - x` (it was negative) and handles negative input.
  - Colors are stored in `uint32_t` instead of `int`.
  - Wi-Fi and OTA credentials moved to git-ignored `secrets.h`, with a `secrets.h.example` template and `.gitignore` added.
  - Removed leftover code: the blocking `rainbow()`, `redGrnChaseSinNF()` (from a 96-pixel strip), `DECODE_NUM_PIXELS`, the unused `loopFinishTime`, and stale prototypes.
- Compile-checked with arduino-cli (Pico W, 2 MB flash / 1 MB FS, IPv4 only): 405 KB flash (38%), 75 KB RAM (28%).
- Tested on hardware: `cchk` colors, `loc` order, and `hb` (4/12/4 bands) all display as expected. This confirms the `NEO_RGB` color order and the column-major `XY()` mapping.
