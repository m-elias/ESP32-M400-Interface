// ESP32-M400-Interface — names that make this firmware "this project".
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Everything else in the network / firmware-update / sign-in core is generic.
// To reuse it in another project, change these.
#pragma once

#define APP_NAME            "M-400 Monitor Mix"   // page titles and headings
#define APP_BANNER          "ESP32-M400-Interface" // serial start-up banner
#define APP_HOSTNAME        "soundboard"            // default <name>.local
#define APP_HOTSPOT_PREFIX  "M400-Mix-"           // + last 4 hex digits of the MAC
#define APP_FW_MARKER       "M400MIX-FW-VERSION"  // must be in every firmware image
#define APP_COOKIE          "m400mix"             // sign-in cookie name
