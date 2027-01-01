// Copyright 2023-2027 @mroukema
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

// Lets ITT() switch layers on the press, instead of after the tapping term: see lib/instant_tap_toggle.h
#define INSTANT_TAP_TOGGLE

// Keymap HUD
#define HUD_BOARD_VERSION_MAJOR 1
#define HUD_BOARD_VERSION_MINOR 0
// The id in the keyboard.json of its drawings, in qmk-keymap-hud-hub
#define HUD_BOARD_ID "explorer-pi-3x6-6"
// Left Alt, Left Ctrl and Left Shift, which type nothing by themselves
#define HUD_PAIRING_KEYS {{.row = 0, .col = 0}, {.row = 2, .col = 0}, {.row = 3, .col = 5}}

// Browsers only remember their permission for a keyboard that has a USB serial number.
// This uses the id of the flash chip (8 bytes, 16 hex digits), so each half gets a different one.
#define SERIAL_NUMBER_USE_HARDWARE_ID TRUE
#define SERIAL_NUMBER_LENGTH 16
