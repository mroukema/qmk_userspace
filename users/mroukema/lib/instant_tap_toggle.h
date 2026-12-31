// Copyright 2026 @mroukema
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include USERSPACE_H

// Instant Tap Toggle: ITT(layer) switches to the layer as soon as it's pressed. The release decides what happens next.
//
// - Tapped alone, within the tapping term: the layer stays on, or off if it was on before.
// - Held longer, or pressed together with another key: the layer goes back to what it was. The other key gets the
//   new layer, however short the press was.
//
// TT(layer) is similar, but waits to learn whether it's a tap or a hold before it switches.
// Needs INSTANT_TAP_TOGGLE in config.h. Without it, ITT is the same as TT.
#ifdef INSTANT_TAP_TOGGLE
#    define ITT(layer) TG(layer)
#else
#    define ITT(layer) TT(layer)
#endif

// Call this for every event in pre_process_record_user(), which sees a key before combos hold it back.
void pre_process_instant_tap_toggle(keyrecord_t *record);

// Call this for TG keycodes in process_record_user().
void process_instant_tap_toggle(uint8_t layer, keyrecord_t *record);
