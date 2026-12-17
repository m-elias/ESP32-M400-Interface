// Volume knob: what the shared web code (src/webui) needs to know about the board.
// The Elecrow's own pins are in hw.cpp.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#define BOARD_NAME   "Elecrow CrowPanel 2.1\""
// No recovery button for the shared code: the knob's push sits on an
// I/O expander instead, so the knob does that itself at start-up (volume_knob.ino).
#define BUTTON_PIN   -1
