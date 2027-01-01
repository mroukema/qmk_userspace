// Copyright 2026 @mroukema
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

// Lets ITT() switch layers on the press, instead of after the tapping term: see lib/instant_tap_toggle.h
#define INSTANT_TAP_TOGGLE

// The home row modifiers need longer than the keys of the Chrumm, so that typing doesn't trigger them
#undef TAPPING_TERM
#define TAPPING_TERM 225

// Keymap HUD
#define HUD_BOARD_VERSION_MAJOR 1
#define HUD_BOARD_VERSION_MINOR 0
// The id in the keyboard.json of its drawings, in qmk-keymap-hud-hub
#define HUD_BOARD_ID "skyline"
// T, Ctrl and Shift on the left half. T is Alt while held, so they type nothing.
#define HUD_PAIRING_KEYS {{.row = 1, .col = 3}, {.row = 3, .col = 2}, {.row = 2, .col = 0}}

// Browsers only remember their permission for a keyboard that has a USB serial number. QMK can't read one from the
// processor here. This one is the same for both halves, so the permission is too.
#define SERIAL_NUMBER "skyline"

// O is a home row modifier here, and a combo only matches the exact keycode
#define COMBO_KEY_O RSFT_T(KC_O)

// The Elite-C has 2.5 KB of RAM, and a macro takes 9 bytes for each press and each release. This is 32 keystrokes.
#define DYNAMIC_MACRO_SIZE 64

// Firmware size
#define LAYER_STATE_8BIT
#define NO_ACTION_ONESHOT
