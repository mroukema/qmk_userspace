// Copyright 2026 @mroukema
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include USERSPACE_H

// Instant Tap Toggle: ITT(layer) switches to the layer as soon as it's pressed. The release decides what happens next.
//
// - Tapped within the tapping term: the layer stays on, or off if it was on before.
// - Held longer: the layer goes back to what it was.
// - Pressed at the same time as another key: the other key gets the new layer, and the layer goes back.
//
// TT(layer) is similar, but waits to learn whether it's a tap or a hold before it switches.
// Needs INSTANT_TAP_TOGGLE in config.h. Without it, ITT is the same as TT.
#ifdef INSTANT_TAP_TOGGLE
#    define ITT(layer) TG(layer)
#else
#    define ITT(layer) TT(layer)
#endif

// A key pressed up to this many ms after the layer key counts as pressed at the same time. This costs no delay.
#ifndef ITT_TOGETHER_TERM
#    define ITT_TOGETHER_TERM 15
#endif

// How many ms a key is held back, in case a layer key is right behind it. Debouncing gives another 5 ms or so of
// notice, so this catches a layer key that lands about 15 ms late. See can_wait() for the keys that aren't held back.
#ifndef ITT_WAIT_TERM
#    define ITT_WAIT_TERM 10
#endif

// Call this for every event in pre_process_record_user(), and return its result.
bool pre_process_instant_tap_toggle(uint16_t keycode, keyrecord_t *record);

// Call this for TG keycodes in process_record_user().
void process_instant_tap_toggle(uint8_t layer, keyrecord_t *record);

// Call this in housekeeping_task_user().
void instant_tap_toggle_task(void);
