// Copyright 2026 @mroukema
// SPDX-License-Identifier: GPL-2.0-or-later
#include "instant_tap_toggle.h"

#ifdef INSTANT_TAP_TOGGLE

typedef struct {
    bool     down;
    bool     was_on;      // the layer's state before the press
    bool     interrupted; // another key was pressed meanwhile
    uint8_t  layer;
    uint16_t time;
    keypos_t key;
} held_key_t;

static held_key_t held[4];

static void set_layer(uint8_t layer, bool on) {
    if (on) {
        layer_on(layer);
    } else {
        layer_off(layer);
    }
}

// NUMPAD and SYMBOLS pressed together mean SYSTEM. If SYMBOLS comes first, its layer already has SYSTEM on the
// other key. This can't be a combo, because a combo holds both keys back until it knows.
static bool is_system_pair(uint8_t first, uint8_t second) {
    return (first == NUMPAD && second == SYMBOLS) || (first == SYMBOLS && second == SYSTEM);
}

static void press(uint8_t layer, keypos_t key) {
    held_key_t *slot = NULL;
    held_key_t *pair = NULL;

    for (uint8_t i = 0; i < ARRAY_SIZE(held); i++) {
        if (!held[i].down) {
            slot = &held[i];
        } else if (is_system_pair(held[i].layer, layer) && timer_elapsed(held[i].time) < COMBO_TERM) {
            pair = &held[i];
        }
    }
    if (!slot) return;

    if (pair) {
        set_layer(pair->layer, pair->was_on);
        layer = SYSTEM;
    }
    *slot = (held_key_t){.down = true, .was_on = layer_state_is(layer), .layer = layer, .time = timer_read(), .key = key};
    if (pair) {
        keypos_t first = pair->key;
        *pair          = *slot;
        pair->key      = first;
    }
    set_layer(layer, !slot->was_on);
}

static void release(keypos_t key) {
    held_key_t *slot = NULL;

    for (uint8_t i = 0; i < ARRAY_SIZE(held); i++) {
        if (held[i].down && KEYEQ(held[i].key, key)) slot = &held[i];
    }
    if (!slot) return;
    slot->down = false;

    for (uint8_t i = 0; i < ARRAY_SIZE(held); i++) {
        if (held[i].down && held[i].layer == slot->layer) return; // the other key of a pair is still down
    }
    bool tapped = !slot->interrupted && timer_elapsed(slot->time) < TAPPING_TERM;
    // Put the layer back, unless something else already did.
    if (!tapped && layer_state_is(slot->layer) != slot->was_on) {
        set_layer(slot->layer, slot->was_on);
    }
}

void pre_process_instant_tap_toggle(keyrecord_t *record) {
    if (!record->event.pressed) return;
    for (uint8_t i = 0; i < ARRAY_SIZE(held); i++) {
        held[i].interrupted = true; // a new press, or the second key of a pair, starts again with false
    }
}

void process_instant_tap_toggle(uint8_t layer, keyrecord_t *record) {
    if (record->event.pressed) {
        press(layer, record->event.key);
    } else {
        release(record->event.key);
    }
}

#endif
