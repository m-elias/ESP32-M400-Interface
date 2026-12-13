// Volume knob defaults.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#ifndef FW_VERSION
#define FW_VERSION "dev"
#endif

#define KNOB_DEFAULT_NAME  "volume-knob"        // volume-knob.local
#define KNOB_DEFAULT_HOST  "soundboard.local"   // the M-400 interface
#define KNOB_DEFAULT_USER  "Foyer"              // musician account on the soundboard
#define KNOB_DEFAULT_AUX   13
#define KNOB_HOTSPOT_PREFIX "VolumeKnob-"       // + last 4 hex digits of the MAC
#define KNOB_FW_MARKER     "M400VOLUMEKNOB"     // update files must carry this (not the soundboard's)

// Screen off this long after the M-400 (or the soundboard) stops answering.
#define KNOB_OFF_AFTER_MS  60000UL
// A touch while it's off lights it this long.
#define KNOB_WAKE_MS       12000UL
// Hold the push this long for the brightness setting; it closes itself after KNOB_SETUP_IDLE_MS.
#define KNOB_LONG_PRESS_MS 2000UL
#define KNOB_SETUP_IDLE_MS 15000UL
