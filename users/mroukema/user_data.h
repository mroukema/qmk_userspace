// Copyright 2026 @mroukema
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <stdint.h>

#include "eeconfig.h"

// Everything this userspace keeps in QMK's user EEPROM block. Features share it, each with its own fields.
//
// To store something new, add a field at the end, and raise EECONFIG_USER_DATA_SIZE in config.h if it no
// longer fits. Stored values survive that, and a new field reads as 0 until it is written. Don't move or
// remove fields, unless you also change EECONFIG_USER_DATA_VERSION, which resets everything to 0.
typedef struct __attribute__((packed)) {
    uint8_t hud_secret[16]; // all 0 when no HUD is paired
    uint32_t hud_starts;    // how often the keyboard started and had a HUD connect, on processors without randomness
} user_data_t;

_Static_assert(sizeof(user_data_t) <= EECONFIG_USER_DATA_SIZE, "Raise EECONFIG_USER_DATA_SIZE in config.h");

// Read or write one field, and leave the others alone. The value must have the field's type.
#define user_data_read(field, value) eeconfig_read_user_datablock((value), offsetof(user_data_t, field), sizeof(((user_data_t *)0)->field))
#define user_data_write(field, value) eeconfig_update_user_datablock((value), offsetof(user_data_t, field), sizeof(((user_data_t *)0)->field))
