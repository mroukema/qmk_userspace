// Copyright 2026 @mroukema
// SPDX-License-Identifier: GPL-2.0-or-later
#include "instant_tap_toggle.h"

#ifdef INSTANT_TAP_TOGGLE

#    include "action_tapping.h"

#    ifndef DEBOUNCE
#        define DEBOUNCE 5
#    endif

typedef struct {
    bool     down;
    bool     was_on;      // the layer's state before the press
    bool     together;    // another key was pressed at the same time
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

// Both take the time of the switch. An undecided mod-tap key holds back the keys after it, so now can be much later.
static void press(uint8_t layer, keypos_t key, uint16_t time) {
    held_key_t *slot = NULL;
    held_key_t *pair = NULL;

    for (uint8_t i = 0; i < ARRAY_SIZE(held); i++) {
        if (!held[i].down) {
            slot = &held[i];
        } else if (is_system_pair(held[i].layer, layer) && TIMER_DIFF_16(time, held[i].time) < COMBO_TERM) {
            pair = &held[i];
        }
    }
    if (!slot) return;

    if (pair) {
        set_layer(pair->layer, pair->was_on);
        layer = SYSTEM;
    }
    *slot = (held_key_t){.down = true, .was_on = layer_state_is(layer), .layer = layer, .time = time, .key = key};
    if (pair) {
        keypos_t first = pair->key;
        *pair          = *slot;
        pair->key      = first;
    }
    set_layer(layer, !slot->was_on);
}

static void release(keypos_t key, uint16_t time) {
    held_key_t *slot = NULL;

    for (uint8_t i = 0; i < ARRAY_SIZE(held); i++) {
        if (held[i].down && KEYEQ(held[i].key, key)) slot = &held[i];
    }
    if (!slot) return;
    slot->down = false;

    for (uint8_t i = 0; i < ARRAY_SIZE(held); i++) {
        if (held[i].down && held[i].layer == slot->layer) return; // the other key of a pair is still down
    }
    bool tapped = !slot->together && TIMER_DIFF_16(time, slot->time) < TAPPING_TERM;
    // Put the layer back, unless something else already did.
    if (!tapped && layer_state_is(slot->layer) != slot->was_on) {
        set_layer(slot->layer, slot->was_on);
    }
}

// The key that is held back, in case a layer key is right behind it.
static struct {
    bool        active;
    bool        layer_key_came;
    uint16_t    since;
    keyrecord_t record;
} waiting;

static bool sending;

static void send_waiting(void) {
    keyrecord_t record = waiting.record;
    waiting.active     = false;

    // The rest of what action_exec() does with a key
    sending = true;
    if (pre_process_record_quantum(&record)) {
        action_tapping_process(record);
    }
    sending = false;
}

static bool can_wait(uint16_t keycode, keypos_t key) {
    uint8_t top = get_highest_layer(layer_state | default_layer_state);
    if (top == GAMING || top == MOUSE) return false;
    if (IS_MODIFIER_KEYCODE(keycode) || (get_mods() & ~MOD_MASK_SHIFT)) return false;

    // Only wait if it matters which layer the key comes from.
    static const uint8_t targets[] = {NUMPAD, SYMBOLS};
    for (uint8_t i = 0; i < ARRAY_SIZE(targets); i++) {
        uint16_t other = keymap_key_to_keycode(targets[i], key);
        if (other != KC_TRANSPARENT && other != keycode) return true;
    }
    return false;
}

// A layer key that is down, but not yet through debouncing. On a split keyboard this only sees the half with the USB
// cable, whose rows come first in raw_matrix. The other half debounces its own switches.
static bool layer_key_is_coming(void) {
    extern matrix_row_t raw_matrix[MATRIX_ROWS];
#ifdef SPLIT_KEYBOARD
    const uint8_t rows = MATRIX_ROWS / 2, first = is_keyboard_left() ? 0 : rows;
#else
    const uint8_t rows = MATRIX_ROWS, first = 0;
#endif

    for (uint8_t i = 0; i < rows; i++) {
        const uint8_t row   = first + i;
        matrix_row_t  fresh = raw_matrix[i] & ~matrix_get_row(row);
        for (uint8_t col = 0; fresh; col++, fresh >>= 1) {
            keypos_t key = {.row = row, .col = col};
            if ((fresh & 1) && IS_QK_TOGGLE_LAYER(keymap_key_to_keycode(layer_switch_get_layer(key), key))) return true;
        }
    }
    return false;
}

bool pre_process_instant_tap_toggle(uint16_t keycode, keyrecord_t *record) {
    bool is_layer_key = IS_QK_TOGGLE_LAYER(keycode);
    bool layer_down   = false;

    if (!sending && waiting.active) {
        if (is_layer_key && record->event.pressed) {
            waiting.layer_key_came = true;
        } else {
            send_waiting(); // keep the order
        }
    }
    if (!record->event.pressed) return true;

    for (uint8_t i = 0; i < ARRAY_SIZE(held); i++) {
        if (!held[i].down) continue;
        layer_down = true;
        // The second key of a pair starts again with false.
        if (timer_elapsed(held[i].time) <= ITT_TOGETHER_TERM) held[i].together = true;
    }
    if (sending || is_layer_key || layer_down || waiting.active || !can_wait(keycode, record->event.key)) return true;

    waiting.active         = true;
    waiting.layer_key_came = false;
    waiting.since          = timer_read();
    waiting.record         = *record;
    return false;
}

void instant_tap_toggle_task(void) {
    if (!waiting.active) return;
    if (!waiting.layer_key_came) {
        uint16_t elapsed = timer_elapsed(waiting.since);
        if (elapsed < ITT_WAIT_TERM) return;
        if (elapsed < ITT_WAIT_TERM + DEBOUNCE + 2 && layer_key_is_coming()) return;
    }
    send_waiting();
}

void process_instant_tap_toggle(uint8_t layer, keyrecord_t *record) {
    if (record->event.pressed) {
        press(layer, record->event.key, record->event.time);
    } else {
        release(record->event.key, record->event.time);
    }
}

#endif
