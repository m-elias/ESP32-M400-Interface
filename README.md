# ESP32-M400-Interface

Phone-friendly monitor mixing for a Roland M-400 V-Mixer over its RS-232C port.
Musicians sign in on their own phone and adjust their in-ear / monitor (AUX)
mix from a web page served by a small ESP32 board next to the mixer.

**Status:** early development.

## Hardware

| Part | Notes |
|---|---|
| LilyGO T-Internet-POE (ESP32, LAN8720 Ethernet) | Main board. Wired Ethernet, Wi-Fi as fallback. Powered from its USB-C port (power only). |
| WT32-ETH01 | Alternative board, same firmware (`wt32-eth01` build). |
| MAX3232 RS-232 level shifter | Powered from the board's **3.3 V** so its logic levels are safe for the ESP32. |
| Null-modem (TX/RX crossed) DB9 cable | To the M-400's rear RS-232C port. |

On the M-400: set the rear **RS-232C/MIDI** switch to **RS-232C**. The mixer
starts at 115200 bps, 8N1, Xon/Xoff.

### Wiring (LilyGO T-Internet-POE)

| LilyGO 2×8 header | MAX3232 board |
|---|---|
| 3V3 | VCC |
| GND | GND |
| IO32 (TX) | TXD (TTL in) |
| IO35 (RX) | RXD (TTL out) |

If the mixer never answers, swap TX and RX (board labels vary).

Avoid IO12 for RX (boot strap; the idle RS-232 line would hold it high) and
IO2/13/14/15 (TF card).

### Wiring (WT32-ETH01)

TX = IO17 (`TXD`), RX = IO5 (`RXD`), 3V3, GND.

### Programming

Neither board has USB programming. Flash the `-usb.bin` image once with a
USB-to-serial adapter (the LilyGO downloader board plugs onto the 6-pin
download header: RX, TX, IO0, EN, GND, 3V3). After that, update from the
web page's **Firmware** tab with the `-ota.bin` file.

## Building

```sh
scripts/build.sh firmware/m400_interface lilygo-poe
scripts/build.sh firmware/m400_interface wt32-eth01
```

Needs `arduino-cli` with the ESP32 core version in `scripts/core-version.txt`
and the libraries in `scripts/libraries.txt`. GitHub Actions builds both boards
on every push and pull request.

## Licence

GPL-3.0-or-later. See [LICENSE](LICENSE).
