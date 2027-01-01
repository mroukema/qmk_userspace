/*
Copyright 2025 @mroukema

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 2 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#pragma once

#define POINTING_DEVICE_AUTO_MOUSE_ENABLE
#define AUTO_MOUSE_TIME 600
#define AUTO_MOUSE_THRESHOLD 1

// Lets ITT() switch layers on the press, instead of after the tapping term: see lib/instant_tap_toggle.h
#define INSTANT_TAP_TOGGLE

// Keymap HUD: v2.1 and v2.2 share a USB id, so the keyboard reports its version
#define HUD_BOARD_VERSION_MAJOR 2
#define HUD_BOARD_VERSION_MINOR 2
// The id in the keyboard.json of its drawings, in qmk-keymap-hud-hub
#define HUD_BOARD_ID "chrumm-v2.2"
// Left Alt, Left Ctrl and Left Shift: the outer left column, which types nothing by itself
#define HUD_PAIRING_KEYS {{.row = 1, .col = 0}, {.row = 2, .col = 0}, {.row = 3, .col = 0}}

// Browsers only remember their permission for a keyboard that has a USB serial number.
// This uses the id of the flash chip (8 bytes, 16 hex digits), so each keyboard gets a different one.
#define SERIAL_NUMBER_USE_HARDWARE_ID TRUE
#define SERIAL_NUMBER_LENGTH 16
