# Volume knob

A wall knob for one AUX master on the M-400, for a room that has its own
speaker feed. It joins the Wi-Fi network and signs in to the M-400 interface
("soundboard") as a musician who is allowed only that mix, exactly like a phone.

**Status:** written and building; not yet tried on the hardware.

## Hardware

| Part | Notes |
|---|---|
| [Elecrow CrowPanel 2.1" ESP32 rotary display](https://www.elecrow.com/crowpanel-2-1inch-hmi-esp32-rotary-display-480-480-ips-round-touch-knob-screen.html) | ESP32-S3R8, 16 MB flash, 8 MB PSRAM, 480×480 round screen, knob with push. 79 × 79 × 30 mm. |
| 5 V supply | 5 V / 1 A through the included MX1.25-to-USB cable. For a long run in a wall, run 12 or 24 V and put a small 5 V converter behind the plate. |

The case has no mounting holes. Ideas: a shallow round pocket in a wood or
acrylic plate (Forstner bit) on a single-gang low-voltage bracket, held with
3M VHB tape or a ring; it is wider than a standard switch plate, so use a jumbo
single-gang or a 2-gang plate.

## Using it

| | |
|---|---|
| **Turn** | The mix level: 1 dB per click near the top, 2 dB below −20 dB, 5 dB below −40 dB, then off. Turning quickly moves 2–3× further. Never above *Max level*. |
| **Push** | Mute / unmute (when you let go). While muted, turning also unmutes, at the same level. |
| **Hold 2 s** | Brightness: turn to change, push to save. Closes itself after 15 s. |
| **Swipe** | Network details: Wi-Fi network and signal, address, name, soundboard connection, firmware. Any swipe, tap, turn or push goes back (or after 20 s). While the screen is off, a swipe only wakes it. |
| **Screen** | Level and an arc; red with MUTED when muted; an amber mark and MAX LEVEL at the limit. |
| **Mixer off** | After a minute without the M-400 (or the soundboard) answering, the screen turns off. A touch lights it for 12 s ("Sound system is off") and changes nothing. |

The loudest the room can get is best set on the M-400 itself, by attenuating
that AUX's output: the knob moves the AUX master, which is separate. *Max level*
on the knob is an extra limit.

## Setting up

1. **On the soundboard** (Users page): add a musician, e.g. `Foyer`, allowed
   only that AUX. No need to sign in with it: the knob sets the account's
   password to the one in its own settings the first time (and again after a
   password reset on the Users page).
2. **Flash the knob** with `volume_knob-elecrow-rotary-2in1-<version>-usb.bin`
   at `0x0` ([ESP Tool](https://espressif.github.io/esptool-js/) in Chrome or
   Edge, over the board's USB cable). Later updates: the `-ota.bin` on the
   knob's Update page.
3. **First start:** the screen shows the hotspot `VolumeKnob-XXXX`. Join it and
   open `192.168.4.1`:
   - **create the admin password** (at least 8 characters),
   - **Network** tab: *Scan for networks*, pick yours, *Save & connect*,
   - **Settings** tab: the soundboard's address (`soundboard.local`), the
     account name and a new password for it, and the AUX.
4. The knob joins the network and shows the level. Its pages are then at
   `http://volume-knob.local/`.

The pages look and work like the soundboard's: **Status** (level, mute, connection),
**Settings** (soundboard link, max level, brightness, screen, knob direction,
accent colour, admin password, restart, factory reset), **Network** (scan,
join, device name, pin the connection line to the top) and **Update**
(install, switch back to the previous version, backup and restore).

If it can't join the Wi-Fi for 90 s, the setup hotspot opens again until it
can. **Forgot the admin password?** Hold the push while the knob starts and keep
holding 10 s.

## How it talks to the soundboard

It signs in with `POST /api/login` (if its password is refused, it tries the
account's name, which is the password of a new or reset account, and then sets
its own with `/api/me/password`), checks `/api/me`, opens the mix page's
websocket `/ws`, and sends `w:<aux>` to follow that mix. Level changes go out as
`m:<aux>,<tenths of a dB>` (at most every 40 ms) and mutes as `u:<aux>,0|1`
(needs the soundboard firmware with the aux mute). It reads `aux` messages for
the level and mute, and the `link` messages (once a second) for whether the
M-400 is answering.

## Building

```sh
scripts/build.sh firmware/volume_knob elecrow-rotary-2in1
```

ESP32-S3, 16 MB flash, octal PSRAM, two 3 MB app slots
(`app3M_fat9M_16MB`). Libraries: GFX Library for Arduino, PCF8574 library
(the knob's push button and the screen's power lines are on a PCF8574), and
U8g2 (fonts only). The board's pins and screen set-up come from Elecrow's
examples.
