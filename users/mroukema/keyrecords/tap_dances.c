/*
Copyright 2023 @mroukema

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

#include "tap_dances.h"
#ifdef HUD_ENABLE
#include "hud/hud.h"
#endif

/*
 * TAP DANCE LOGIC
 */
static uint8_t dance_state[4]; // of the arrows, from KC_RIGHT to KC_UP

uint16_t getModdedArrowKeyByOS(uint16_t arrowKey) {
    // On windows swap left/right alt arrow with ctl arrow to keep same behavior of jumping between word breaks
#ifdef OS_DETECTION
    switch (detected_host_os()) {
        case OS_WINDOWS:
            return LCTL(arrowKey);
        case OS_MACOS:
        case OS_IOS:
        default:
            return LALT(arrowKey);
    }
#else
    return LALT(arrowKey);
#endif
}

uint8_t dance_step(tap_dance_state_t *state) {
    if (state->count == 1) {
        if (state->interrupted || !state->pressed)
            return SINGLE_TAP;
        else
            return SINGLE_HOLD;
    } else if (state->count == 2) {
        if (state->interrupted)
            return DOUBLE_SINGLE_TAP;
        else if (state->pressed)
            return DOUBLE_HOLD;
        else
            return DOUBLE_TAP;
    }
    if (state->pressed) {
        return MORE_HOLDS;
    }
    return MORE_TAPS;
}

// The dances of a kind share their functions. What they act on, such as the arrow, is in the dance's user_data.
#define DANCE_TARGET(target) ((void *)(uintptr_t)(target))
#define TARGET_OF(user_data) ((uint16_t)(uintptr_t)(user_data))

#define ACTION_ARROW_DANCE(arrow) {.fn = {on_dance_arrow, dance_arrow_finished, dance_arrow_reset, NULL}, .user_data = DANCE_TARGET(arrow)}
#define ACTION_LOCK_DANCE(lock) {.fn = {NULL, dance_lock_finished, dance_lock_reset, NULL}, .user_data = DANCE_TARGET(lock)}
#define ACTION_LAYER_DANCE(layer) {.fn = {NULL, dance_layer_finished, NULL, NULL}, .user_data = DANCE_TARGET(layer)}

// Tap, hold, double tap and more: see dance_arrow_finished()
static void on_dance_arrow(tap_dance_state_t *state, void *user_data) {
    const uint8_t arrow = TARGET_OF(user_data);

    for (uint8_t taps = state->count == 3 ? 3 : state->count > 3 ? 1 : 0; taps; taps--) {
        tap_code(arrow);
    }
}

static uint16_t held_arrow(uint8_t arrow) {
    return arrow == KC_UP || arrow == KC_DOWN ? LALT(arrow) : getModdedArrowKeyByOS(arrow);
}

static uint8_t *arrow_state(uint8_t arrow) {
    return &dance_state[arrow - KC_RIGHT]; // the keycodes of the arrows follow each other
}

static void dance_arrow_finished(tap_dance_state_t *state, void *user_data) {
    const uint8_t arrow = TARGET_OF(user_data);
    const uint8_t step  = dance_step(state);

    *arrow_state(arrow) = step;
    switch (step) {
        case DOUBLE_TAP:
            register_code(arrow);
            register_code(arrow);
            break;
        case DOUBLE_SINGLE_TAP:
            tap_code(arrow);
            // fall through
        case SINGLE_TAP:
            register_code(arrow);
            break;
        case DOUBLE_HOLD:
            tap_code(arrow);
            // fall through
        case SINGLE_HOLD:
        case MORE_HOLDS:
            register_code16(held_arrow(arrow));
            break;
    }
}

static void dance_arrow_reset(tap_dance_state_t *state, void *user_data) {
    const uint8_t arrow = TARGET_OF(user_data);

    wait_ms(10);
    switch (*arrow_state(arrow)) {
        case SINGLE_TAP:
        case DOUBLE_TAP:
        case DOUBLE_SINGLE_TAP:
            unregister_code(arrow);
            break;
        case SINGLE_HOLD:
        case DOUBLE_HOLD:
        case MORE_HOLDS:
            unregister_code16(held_arrow(arrow));
            break;
    }
    *arrow_state(arrow) = 0;
}

// The dances below only do something on a tap followed by a hold.
static uint8_t locks_down;

static uint8_t lock_bit(uint8_t lock) {
    return lock == KC_CAPS_LOCK ? 1 : 2;
}

static void dance_lock_finished(tap_dance_state_t *state, void *user_data) {
    const uint8_t lock = TARGET_OF(user_data);

    if (dance_step(state) == DOUBLE_HOLD) {
        locks_down |= lock_bit(lock);
        register_code(lock);
    }
}

static void dance_lock_reset(tap_dance_state_t *state, void *user_data) {
    const uint8_t lock = TARGET_OF(user_data);

    wait_ms(10);
    if (locks_down & lock_bit(lock)) {
        unregister_code(lock);
    }
    locks_down &= ~lock_bit(lock);
}

// Makes a layer the default, and turns all others off
static void dance_layer_finished(tap_dance_state_t *state, void *user_data) {
    const uint8_t layer = TARGET_OF(user_data);

    if (dance_step(state) == DOUBLE_HOLD) {
        layer_clear();
        layer_on(layer);
        set_single_default_layer(layer);
    }
}

#ifdef HUD_ENABLE
// Stops or resumes all communication with the keymap HUD
static void dance_hud_on_off_finished(tap_dance_state_t *state, void *user_data) {
    if (dance_step(state) == DOUBLE_HOLD) {
        hud_toggle_off();
    }
}

// Stops or resumes reporting pressed switches to the keymap HUD (layers are still reported)
static void dance_hud_keys_finished(tap_dance_state_t *state, void *user_data) {
    if (dance_step(state) == DOUBLE_HOLD) {
        hud_toggle_layers_only();
    }
}
#endif

// Tap Dance definitions
tap_dance_action_t tap_dance_actions[] = {
    [TD_ARW_UP]    = ACTION_ARROW_DANCE(KC_UP),
    [TD_ARW_LEFT]  = ACTION_ARROW_DANCE(KC_LEFT),
    [TD_ARW_DOWN]  = ACTION_ARROW_DANCE(KC_DOWN),
    [TD_ARW_RIGHT] = ACTION_ARROW_DANCE(KC_RIGHT),
    [CAPS_LOCK]    = ACTION_LOCK_DANCE(KC_CAPS_LOCK),
    [RETURN_RSTHD] = ACTION_LAYER_DANCE(RSTHD),
    [ENTER_GAMING] = ACTION_LAYER_DANCE(GAMING),
    [NUM_LOCK]     = ACTION_LOCK_DANCE(KC_NUM_LOCK),
#ifdef HUD_ENABLE
    [HUD_ON_OFF] = ACTION_TAP_DANCE_FN(dance_hud_on_off_finished),
    [HUD_KEYS]   = ACTION_TAP_DANCE_FN(dance_hud_keys_finished),
#endif
};
