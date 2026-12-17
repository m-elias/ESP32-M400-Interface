# ESP32-M400-Interface

<img src="docs/icon.png" alt="" width="96" align="right">

Phone-friendly monitor mixing for a Roland M-400 V-Mixer over its RS-232C port.
Musicians sign in on their own phone and adjust their in-ear / monitor (AUX)
mix from a web page served by a small ESP32 board next to the mixer.

**Status:** tested on a real M-400 (system version 2.321) at 115200 bps:
names, AUX sends from the phones, console changes showing on the phones, and
scene recalls all work, with replies in about 3–4 ms and no errors. Not yet
used by a full band at once.

## Hardware

| Part | Notes |
|---|---|
| [LilyGO T-Internet-POE](https://lilygo.cc/products/t-internet-poe) (ESP32, LAN8720 Ethernet) | Main board. Wired Ethernet, Wi-Fi as fallback. Powered from its USB-C port (power only). Tested on v1.0; the newer V2 is untested. |
| LilyGO downloader board (CH340C) | Programmer for the LilyGO: "Option 2" on the [LilyGO product page](https://lilygo.cc/products/t-internet-poe). Any 3.3 V USB-to-serial adapter also works. |
| [WT32-ETH01](https://en.wireless-tag.com/product-item-2.html) | Alternative board, same firmware (`wt32-eth01` build). Needs a 3.3 V USB-to-serial adapter to program. |
| MAX3232 RS-232 to TTL module, DB9, 4-pin VCC/RXD/TXD/GND (e.g. [ProtoSupplies](https://protosupplies.com/product/max3232-ttl-to-rs-232-interface-module/)) | Generic module sold by many vendors. Powered from the board's **3.3 V** so its logic levels are safe for the ESP32. |
| DB9 cable | To the M-400's rear RS-232C port, which is **male**. With the module above (female DB9, transmits on pin 2) a **straight-through male-to-female DB9 extension** works, and lets the board and module sit in a box. Other modules may need a null-modem cable (see below). |

On the M-400: set the rear **RS-232C/MIDI** switch to **RS-232C**. The mixer
starts at 115200 bps, 8N1, Xon/Xoff.

### Wiring (LilyGO T-Internet-POE)

| LilyGO 2×8 header | MAX3232 board |
|---|---|
| 3V3 | VCC |
| GND | GND |
| IO32 (TX) | TXD (TTL in) |
| IO16 (RX) | RXD (TTL out) |

Seen from the top with the corner mounting hole at the top right, the header
runs down the right-hand edge, 8 rows of 2 (inner column | board-edge column):

```
row 1  IO36 | IO39
row 2  IO34 | IO35
row 3  IO16 | IO32   <- RX | TX
row 4  IO33 | IO12
row 5  IO4  | IO15
row 6  IO2  | IO14
row 7  3V3  | GND    <- VCC | GND
row 8  3V3  | GND
```

Everything used is in rows 3–8, so one 2×6 female plug over rows 3–8 (the end
nearest the USB-C connector) carries all four wires.

If the mixer never answers, swap TX and RX (board labels vary).

**Which DB9 cable:** with the module powered, measure DB9 pins 2 and 3
against pin 5. The module's transmit pin idles at about −5 V; its receive pin
reads near 0 V. The M-400 transmits on pin 3 and receives on pin 2, so if the
module transmits on pin 2 it can plug straight in; if on pin 3, use a
null-modem cable or adapter.

**Loopback test without the mixer:** set the mixer link to Serial, join DB9
pins 2 and 3 with a wire and send `VRQ` from Diagnostics. The command comes
straight back (logged as unexpected bytes), which proves the ESP32 → module →
DB9 wiring in both directions.

Avoid IO12 for RX (boot strap; the idle RS-232 line would hold it high) and
IO2/13/14/15 (TF card).

### Wiring (WT32-ETH01)

TX = IO17 (`TXD`), RX = IO5 (`RXD`), 3V3, GND.

### Programming

Neither board has USB programming. Flash the `-usb.bin` image once with a
USB-to-serial adapter (the LilyGO downloader board plugs onto the 6-pin
download header: RX, TX, IO0, EN, GND, 3V3). After that, update from the
web page's **Update** tab with the `-ota.bin` file.

**First start:** the device is called `soundboard` (`http://soundboard.local/`).
On Ethernet it gets an address from the router (also printed on the serial
log). With no network it opens a Wi-Fi hotspot `M400-Mix-XXXX` after about
10 s; join it and the setup page opens. Set the admin password there, or
restore a backup from another device.

## Web pages

### Musicians

Each musician picks their name on the sign-in page. A new (or reset) musician's password
is their name; the first sign-in asks them to choose their own (4+ letters or
numbers, not their name). The sign-in page doesn't say this, so tell them
when you add or reset them. Their page has:

- a **Mix** list with only the auxes the admin ticked for them (named as on
  the M-400, e.g. `IEM1 L`), the mix level with a **Mute** button, and the
  channel faders;
- **Save my mix** / **Recall my mix**: one saved mix each, which can be put
  back on any of their auxes (handy when they get a different pack);
- **Password** and **Sign out**.

Saved mixes are never put back automatically (not after a scene recall
either): the musician presses Recall. About 12 phones can have the page open
at once (a limit of the ESP32's network stack); phones let go when their
screen locks.

**On the phone's home screen:** "Add to Home Screen" (iPhone: Share menu;
Android: browser menu) opens the page full screen with its own icon (above).
The Mix page shows a small reminder (How / Dismiss; dismissing is remembered
for that musician) and the steps for the phone's browser at the bottom. Add it
**from the Mix page**: over plain HTTP, Chrome's shortcut opens whichever page
it was added from (a shortcut saved on the sign-in page goes to Mix once
signed in). The icon can be replaced in Settings > Home-screen icon with any picture; phones cut
it to their own shape, so keep the subject inside the middle 80%. Browser tabs
always show a small built-in music note instead.

**Sign-in card:** Users > "Print a sign-in card" prints a QR code that opens
the mix page, plus an optional one that joins the phone to the Wi-Fi, or
saves the card as a picture.

**Fader speed:** **Adaptive** (slow finger moves give fine changes, quick ones
go far) or **Slow** (a tenth of the finger's travel). Each phone remembers its
choice.

### Admin

Sign in as admin (set on first start). Tabs (Diagnostics and Network are
shortened on phones):

- **Mix**: pick an AUX, move its channel faders and its level, mute it. Changes made at
  the console show up within about a second. A banner says when the mixer is
  simulated or not answering, with a link to the setting or to Diagnostics.
- **Diagnostics**: link state and counters, a command console with a command
  builder, round-trip and whole-mix read tests, and a live traffic log
  (downloadable).
- **Settings**: serial port or **simulated mixer**, speed, reply wait, poll
  pause, which channels the mix pages show, simulator faults (delay, dropped
  and busy replies, someone moving faders at the console), the **aux mute
  schedule**, accent colour, home-screen icon, factory reset.
- **Network**: Ethernet status, Wi-Fi fallback, device name.
- **Update**: firmware update, switch back, backup / restore (including the
  musicians and their saved mixes).
- **Users**: musicians (add, rename, turn off, tick their auxes by their
  M-400 names, reset password, sign out, delete; up to 24), the sign-in card,
  admin password, sign-outs.

**Aux mute schedule** (Settings): chosen auxes are muted every time the
M-400 powers up, and unmuted at set days and times (up to 8). The M-400 counts
as powered up when it starts answering after 10 s or more of silence, so
restarting the soundboard while the M-400 stays on mutes nothing. The clock
comes from the internet (NTP) in the chosen time zone (including the year-round zones such as Manitoba Standard Time); each mute and unmute is
noted in the Diagnostics log. An unmute time that passes while the M-400 is off
is skipped (it stays muted until the next one).

The pinned network line under the tabs (pin it on the Network page) shows the
connection, address and firmware version on every page.

The built-in simulated M-400 answers like the real one, so everything can be
tried on the bench without the mixer.

## Gotchas (found on the bench)

- **LilyGO USB-C doesn't power the board from a USB-C charger or a C-to-C
  cable.** Its USB-C connector has no CC resistors (the 5.1 kΩ pull-downs
  that ask a USB-C source for 5 V), so USB-C sources never switch on. Use a
  **USB-A to USB-C cable** from any USB-A charger or port.
- **The LilyGO downloader goes on the bottom.** Solder the 6-pin header into
  P1 from the bottom (the side with the big "POE" print), joints on the top.
  The downloader plugs onto it lying across the back of the board, USB ports
  pointing out past the edge. The downloader's female socket doesn't have to
  be soldered: push the header pins through its holes and press the two
  boards together while flashing so the pins make contact. P1 order: 1 RX,
  2 TX, 3 IO0, 4 EN, 5 GND, 6 3V3, same name to same name. Fitted on the wrong side, the pins land in
  reverse order (3V3 on RX, GND on TX).
- **Flashing in the browser** ([ESP Tool](https://espressif.github.io/esptool-js/),
  Chrome/Edge): the `-usb.bin` at `0x0`. Power the board from the downloader
  only (not its own USB-C at the same time). Afterwards click **Disconnect**
  and press **RST**, or the board can stay in programming mode. If the port
  doesn't appear, reload the page (Ctrl+F5).
- **Ethernet and Wi-Fi share one MAC address** (the Wi-Fi station's), so the
  router gives the same IP on either and the `.local` name keeps working after
  a switch. Measured: about 5 s from pulling the cable to back on Wi-Fi, about
  2 s from plugging it in to back on Ethernet.
- **A freshly flashed board is called `soundboard`**, not any other name you
  gave your device. Find it by that name, in the router, on the serial log, or
  through its hotspot. Update it to the current firmware **before** restoring
  a backup: an older firmware skips the parts it doesn't know (such as
  musicians).
- **Two devices with the same name** on one network make the `.local` name
  answer from either. Give a spare a different name.
- **Changed icon not showing:** save it again in Settings, delete the old
  home-screen shortcut and add it again. Firefox on Android has known bugs
  with home-screen icons; Chrome is more reliable.

## Volume knob (optional)

[`firmware/volume_knob`](firmware/volume_knob/README.md) turns an Elecrow
CrowPanel 2.1" rotary display into a wall knob for one AUX master (for example
a foyer or cry-room speaker feed): turn for the level, push to mute, and the
screen follows the console. It signs in to this interface over Wi-Fi as a
musician allowed only that mix.

## Building

The web interface, Wi-Fi, sign-in and firmware updates are shared with other
projects: both sketches hold [esp-webui-core](https://github.com/m-elias/esp-webui-core)
as a git submodule in `src/webui`. Clone with it:

```sh
git clone --recurse-submodules https://github.com/m-elias/ESP32-M400-Interface
# or, in an existing clone:
git submodule update --init
```

Changes to those shared parts are made in esp-webui-core, then both sketches move
their submodule to the new version together (`tests/host/run.sh` checks they match).

```sh
scripts/build.sh firmware/m400_interface lilygo-poe
scripts/build.sh firmware/m400_interface wt32-eth01
scripts/build.sh firmware/volume_knob elecrow-rotary-2in1
```

Needs `arduino-cli` with the ESP32 core version in `scripts/core-version.txt`
and the libraries in `scripts/libraries.txt`. GitHub Actions builds every board
on every push and pull request.

`tests/host/run.sh` runs the mixer link, the simulator and the musician
accounts on a PC (no ESP32) against a scripted serial line: names, polling,
user changes, dropped and busy replies, console moves, scene recalls,
Xon/Xoff, a silent mixer, sign-in and password rules, saved mixes, and
backup import, plus the volume knob's level steps.

`tools/preview/` renders the web pages with made-up data (see its README).

## Licence

GPL-3.0-or-later. See [LICENSE](LICENSE).
