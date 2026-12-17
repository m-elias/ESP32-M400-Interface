// Volume knob defaults.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#ifndef FW_VERSION
#define FW_VERSION "dev"
#endif

#include "app_config.h"

#define KNOB_DEFAULT_NAME  APP_HOSTNAME         // volume-knob.local
#define KNOB_DEFAULT_HOST  "soundboard.local"   // the M-400 interface
#define KNOB_DEFAULT_USER  "Foyer"              // musician account on the soundboard
#define KNOB_DEFAULT_AUX   13
#define KNOB_HOTSPOT_PREFIX APP_HOTSPOT_PREFIX

// Screen off this long after the M-400 (or the soundboard) stops answering.
#define KNOB_OFF_AFTER_MS  60000UL
// A touch while it's off lights it this long.
#define KNOB_WAKE_MS       12000UL
// Hold the push this long for the brightness setting; it closes itself after KNOB_SETUP_IDLE_MS.
#define KNOB_LONG_PRESS_MS 2000UL
#define KNOB_SETUP_IDLE_MS 15000UL
// A swipe shows the network details; they close themselves after this.
#define KNOB_INFO_MS       20000UL
