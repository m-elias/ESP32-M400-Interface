// ESP32-M400-Interface — board pins
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Build with -DBOARD_LILYGO_POE or -DBOARD_WT32_ETH01 (scripts/build.sh sets it).
// Both use a LAN8720 Ethernet PHY on the ESP32's internal MAC (RMII pins
// 19/21/22/25/26/27 are fixed), MDC 23 and MDIO 18.
#pragma once
#include <ETH.h>

#if defined(BOARD_LILYGO_POE)
// LilyGO T-Internet-POE (XY_Internet_POE). From LilyGO-T-ETH-Series utilities.h.
#define BOARD_NAME        "LilyGO T-Internet-POE"
#define ETH_PHY_TYPE_     ETH_PHY_LAN8720
#define ETH_PHY_ADDR_     0
#define ETH_PHY_MDC_      23
#define ETH_PHY_MDIO_     18
#define ETH_PHY_POWER_    5                       // PHY reset
#define ETH_CLK_MODE_     ETH_CLOCK_GPIO17_OUT    // ESP32 makes the 50 MHz clock
// TX and RX sit side by side in row 3 of the 2x8 header, so a 2x6 plug over
// rows 3-8 (the USB end) also takes GND and 3V3 from rows 7-8.
#define MIXER_TX_PIN      32                      // 2x8 header, row 3, board-edge column
#define MIXER_RX_PIN      16                      // 2x8 header, row 3, inner column
#define BUTTON_PIN        0                       // BOOT button (free: the clock is on 17)
#define WEBUI_BUTTON_NAME "BOOT"                        // its label on the board

#elif defined(BOARD_WT32_ETH01)
// Wireless-Tag WT32-ETH01 v1.2
#define BOARD_NAME        "WT32-ETH01"
#define ETH_PHY_TYPE_     ETH_PHY_LAN8720
#define ETH_PHY_ADDR_     1
#define ETH_PHY_MDC_      23
#define ETH_PHY_MDIO_     18
#define ETH_PHY_POWER_    16                      // enables the 50 MHz oscillator
#define ETH_CLK_MODE_     ETH_CLOCK_GPIO0_IN      // oscillator into GPIO0
#define MIXER_TX_PIN      17                      // pin labelled TXD
#define MIXER_RX_PIN      5                       // pin labelled RXD
#define BUTTON_PIN        -1                      // GPIO0 carries the Ethernet clock

#else
#error "Build with -DBOARD_LILYGO_POE or -DBOARD_WT32_ETH01 (see scripts/build.sh)"
#endif
