// Copyright 2026 @mroukema
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include USERSPACE_H

// LAYER_KEY(layer): hold for the layer while it's down, or tap to toggle it.
//
// TT(layer) does the same, but waits to learn whether it's a tap or a hold before it switches. With
// INSTANT_LAYER_KEYS in config.h the layer switches on the press, and the release decides whether it stays.
#ifdef INSTANT_LAYER_KEYS
#    define LAYER_KEY(layer) TG(layer)
#else
#    define LAYER_KEY(layer) TT(layer)
#endif

// Handles LAYER_KEY when INSTANT_LAYER_KEYS is defined. Call it for TG keycodes in process_record_user().
void process_layer_key(uint8_t layer, keyrecord_t *record);
