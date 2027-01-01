// Copyright 2026 @mroukema
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

// Lets ITT() switch layers on the press, instead of after the tapping term: see lib/instant_tap_toggle.h
#define INSTANT_TAP_TOGGLE

// The home row modifiers need longer than the keys of the Chrumm, so that typing doesn't trigger them
#undef TAPPING_TERM
#define TAPPING_TERM 225

// O is a home row modifier here, and a combo only matches the exact keycode
#define COMBO_KEY_O RSFT_T(KC_O)

// The Elite-C has 2.5 KB of RAM, and a macro takes 9 bytes for each press and each release. This is 48 keystrokes.
#define DYNAMIC_MACRO_SIZE 96

// Firmware size
#define LAYER_STATE_8BIT
#define NO_ACTION_ONESHOT
