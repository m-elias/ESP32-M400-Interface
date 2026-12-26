#!/usr/bin/env python3
"""Screenshot the firmware's web pages with made-up device data.

usage: preview.py [page ...]   (page = mix diag settings network firmware users login setup)
Writes shots/<page>-desktop.png and shots/<page>-phone.png.
Options via env: SIM=1|0  STATE=ok|noreply  MODE=ethernet|connected|hotspot  PIN=1
                 ROLE=admin|user  MUST=1 (musician must choose a password)
"""
import json, os, sys, pathlib
from playwright.sync_api import sync_playwright

HERE = pathlib.Path(__file__).parent
OUT = HERE / "out"
SHOTS = HERE / "shots"
SIM = os.environ.get("SIM", "1") == "1"
STATE = os.environ.get("STATE", "ok")
MODE = os.environ.get("MODE", "ethernet")

IN = ["KICK", "SNARE", "HI-HAT", "TOM 1", "TOM 2", "OH L", "OH R", "BASS", "E.GTR", "AC.GTR", "KEYS L", "KEYS R",
      "PIANO", "VOX 1", "VOX 2", "VOX 3", "VOX 4", "VOX 5", "VOX 6", "CHOIR", "PULPIT", "LECTRN", "HH MIC1", "HH MIC2"]
IN += ["CH %d" % i for i in range(25, 49)]
AUX = ["IEM1 L", "IEM1 R", "IEM2 L", "IEM2 R", "IEM3 L", "IEM3 R", "IEM4 L", "IEM4 R",
       "WEDGE1", "WEDGE2", "WEDGE3", "SIDEFL", "", "", "REC L", "REC R"]
SHOWN = list(range(1, 25))
LEVELS = [-35, -120, "INF", -200, -200, -150, -150, 0, -60, -45, -80, -80, -100, 25, -30, -30,
          "INF", "INF", "INF", -250, "INF", "INF", -180, None]
NAMES = {"t": "names", "v": 3, "in": IN, "aux": AUX, "shown": SHOWN, "scene": 0, "sceneName": "SERVICE"}
AUXMSG = {"t": "aux", "a": 1, "v": 9, "m": -30, "mu": int(os.environ.get("MUTE", "0")), "s": LEVELS}
LINK = {"t": "link", "sim": SIM, "state": STATE, "version": "1.700,1.700,1.700" if STATE == "ok" else "",
        "lastOk": 120 if STATE == "ok" else 41000, "baud": 115200, "tx": 32, "rx": 35, "xoff": False,
        "scene": 0, "sceneName": "SERVICE", "queue": 0, "rate": 38.5, "names": 64,
        "c": {"tx": 18342, "ack": 211, "rep": 18090, "err0": 1, "err2": 3, "err5": 0, "err6": 0, "tmo": 2 if STATE == "ok" else 14,
              "retry": 5, "fail": 1, "unexp": 0},
        "rtt": {"last": 4, "avg": 4.6, "max": 31}, "watch": [1, 3]}
LOG = {"t": "log", "e": [
    [101, 61230, 0, 0, 0, "VRQ"], [102, 61234, 1, 0, 4, "VRS:1.700,1.700,1.700"],
    [103, 61300, 0, 0, 0, "AXC:I14,AX1,2.5,C"], [104, 61303, 1, 0, 3, "ack"],
    [105, 61400, 0, 0, 0, "XYZ"], [106, 61403, 3, 0, 3, "ERR:0 (syntax)"],
    [107, 61500, 0, 1, 0, "AXQ:I1,AX1"], [108, 61504, 1, 1, 4, "AXS:I1,AX1,-3.5,0"],
    [109, 62000, 3, 0, 300, "no reply to AXQ:I2,AX1 after 300 ms"], [110, 62050, 0, 0, 0, "(retry) AXQ:I2,AX1"],
    [111, 62054, 1, 0, 4, "AXS:I2,AX1,-12.0,0"], [112, 63000, 2, 0, 0, "scene 000 \"SERVICE\" recalled: reading again"]]}

STATUS = {"fw": "preview", "board": "LilyGO T-Internet-POE", "mode": MODE, "ssid": "example-wifi",
          "hotspot": "M400-Mix-8B48", "host": "m400-mix", "ip": "192.168.12.40" if MODE == "ethernet" else "192.168.12.214",
          "linked": MODE == "connected", "rssi": -62 if MODE == "connected" else 0, "closesIn": -1, "uptime": 3725, "heap": 190000,
          "eth": {"ok": True, "link": MODE == "ethernet", "ip": "192.168.12.40" if MODE == "ethernet" else "", "speed": 100 if MODE == "ethernet" else 0,
                  "full": True, "mac": "A8:42:E3:12:34:56"}}
if MODE == "connected":
    STATUS.update({"bssid": "4E:D9:E7:F3:43:EE", "channel": 11})
ROLE = os.environ.get("ROLE", "admin")
SAVED = {"at": 1765150000, "aux": 1, "m": "-3.0", "s": [[1, "-3.5"], [2, "-12.0"]]}
MUSICIANS = [
    {"id": 0, "name": "Sam", "on": True, "must": False, "aux": [1], "mix": SAVED},
    {"id": 1, "name": "Ann", "on": True, "must": True, "aux": [3, 4], "mix": None},
    {"id": 2, "name": "Guest Bass", "on": False, "must": False, "aux": [5, 6, 7, 8], "mix": None},
]
ME = {"role": "admin", "adminSet": True, "button": True, "sessions": 3}
if ROLE == "user":
    ME = {"role": "user", "adminSet": True, "button": True,
          "user": {"name": "Sam", "mustChange": os.environ.get("MUST") == "1", "auxes": [1, 2], "saved": SAVED}}
API = {
    "/api/status": STATUS,
    "/api/me": ME,
    "/api/login/names": ["Ann", "Guest Bass", "Sam"],
    "/api/users": {"max": 24, "users": MUSICIANS},
    "/api/mixer/names": {k: v for k, v in NAMES.items() if k != "t"},
    "/api/settings/ui": {"accent": "#4a8fcc", "default": "#4a8fcc"},
    "/api/mixer/settings": {"sim": SIM, "baud": 115200, "timeout": 300, "gap": 20, "shown": "1-24", "simLatency": 3,
                            "simDrop": 0, "simBusy": 0, "simActivity": 0, "tx": 32, "rx": 35},
    "/api/mixer/test": {"total": 50, "ok": 50, "fail": 0, "min": 3, "max": 9, "avg": 4.4, "done": True, "ms": 260,
                        "sweep": {"aux": 1, "left": 0, "fail": 0, "ms": 131}},
    "/api/fw": {"version": "preview", "built": "Dec 8 2026 20:00:00", "chip": "ESP32-D0WD-V3", "pendingVerify": False,
                "running": {"label": "app0", "version": "preview", "state": "valid"},
                "other": {"label": "app1", "size": 1966080, "hasImage": True, "version": "v0.1.0",
                          "built": "Dec 8 2026 18:00:00", "state": "valid"}},
    "/api/schedule": {"tz": "CST6CDT,M3.2.0,M11.1.0", "clock": "Sun 9:58 AM", "powerUp": 4096, "cycle": 30,
                      "last": "Fri Dec 25 11:40: the M-400 powered up after 75 s off: muted AUX 13",
                      "times": [{"days": 1, "minute": 585, "auxes": 4096}]},
    "/api/scan": {"networks": [{"ssid": "example-wifi", "rssi": -59, "ch": 11, "aps": 2, "open": False}]},
}
PAGES = {"mix": "/", "diag": "/diag", "settings": "/settings", "network": "/network", "firmware": "/update",
         "users": "/users", "login": "/login", "setup": "/setup", "card": "/card"}
FILES = {**{v: k + ".html" for k, v in PAGES.items()},
         "/touch.css": "touch.css", "/strips.js": "strips.js", "/restore.js": "restore.js", "/nav.js": "nav.js", "/webui.js": "webui.js"}


LOG = []


def handle(route):
    path = "/" + route.request.url.split("/", 3)[3].split("?")[0].split("#")[0]
    if path in API:
        if os.environ.get("LOGREQ"): print("GET", path, flush=True)
        return route.fulfill(status=200, content_type="application/json", body=json.dumps(API[path]))
    if path in FILES:
        name = FILES[path]
        ctype = "text/css" if name.endswith(".css") else "text/javascript" if name.endswith(".js") else "text/html"
        return route.fulfill(status=200, content_type=ctype, body=(OUT / name).read_text())
    if path == "/api/qr.svg":   # stand-in pattern; the device draws the real code
        cells = "".join(f"<rect x='{x}' y='{y}' width='1' height='1'/>" for y in range(25) for x in range(25)
                        if (x * 7 + y * 13 + x * y) % 3 == 0 or (x < 7 and y < 7) or (x > 17 and y < 7) or (x < 7 and y > 17))
        return route.fulfill(status=200, content_type="image/svg+xml",
                             body=f"<svg xmlns='http://www.w3.org/2000/svg' width='264' height='264' viewBox='-4 -4 33 33'><rect x='-4' y='-4' width='33' height='33' fill='#fff'/>{cells}</svg>")
    if path.startswith("/icon-"):
        return route.fulfill(status=200, content_type="image/png", body=(HERE / "../../build/icon.png").read_bytes() if (HERE / "../../build/icon.png").exists() else b"")
    if path == "/theme.css":
        return route.fulfill(status=200, content_type="text/css", body="")
    return route.fulfill(status=404, body="")


def on_ws(ws):
    for m in (NAMES, LINK, AUXMSG, LOG):
        ws.send(json.dumps(m))


def main():
    pages = sys.argv[1:] or list(PAGES)
    SHOTS.mkdir(exist_ok=True)
    with sync_playwright() as p:
        browser = p.chromium.launch(executable_path="/usr/bin/google-chrome")
        for label, vp, dpr in (("desktop", {"width": 1280, "height": 900}, 1), ("phone", {"width": 390, "height": 844}, 2)):
            ua = ("Mozilla/5.0 (Linux; Android 14; Pixel 8) AppleWebKit/537.36 (KHTML, like Gecko) "
                  "Chrome/131.0 Mobile Safari/537.36") if label == "phone" else None
            ctx = browser.new_context(viewport=vp, device_scale_factor=dpr, **({"user_agent": ua} if ua else {}))
            ctx.route("http://m400-mix.local/**", handle)
            for name in pages:
                page = ctx.new_page()
                errors = []
                page.on("pageerror", lambda e: errors.append(str(e)))
                if os.environ.get("PIN") == "1":
                    page.add_init_script("localStorage.setItem('pinNet','1')")
                page.route_web_socket("**/ws", on_ws)
                page.goto("http://m400-mix.local" + PAGES[name])
                page.wait_for_timeout(900)
                out = SHOTS / f"{name}-{label}{os.environ.get('SUFFIX', '')}.png"
                page.screenshot(path=str(out), full_page=True)
                print(out, ("JS ERRORS: " + "; ".join(errors)) if errors else "")
                page.close()
            ctx.close()
        browser.close()


if __name__ == "__main__":
    main()
