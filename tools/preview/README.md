# Web page previews

Screenshots of the firmware's web pages with made-up device data, for checking
UI changes before building or flashing.

```sh
tools/preview/build.sh firmware/m400_interface   # compile the pages out of the sketch
python3 tools/preview/preview.py                  # all pages, or e.g.: preview.py mix diag
SIM=0 STATE=noreply python3 tools/preview/preview.py mix
```

Needs `g++`, Python with Playwright, and Chrome (`/usr/bin/google-chrome`).
Writes `shots/<page>-desktop.png` (1280 px wide) and `shots/<page>-phone.png`
(390 px wide). The pages are the real ones from the sketch's `web_pages.h` and
`web_styles.h`; only the device's API answers and the websocket are faked.
