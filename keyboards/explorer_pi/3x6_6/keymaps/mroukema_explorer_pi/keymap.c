// Copyright 2023-2027 @mroukema
// SPDX-License-Identifier: GPL-2.0-or-later

#include "mroukema.h"

// The Chrumm keymap for 48 keys. There is no number row, so on SYMBOLS the top row types the digits with Shift.
// Esc has no key of its own on RSTHD: it is the combo of Win and S, see defs/combos.def.

// The last two rows are the thumb keys: four on each half, then two below them.
// clang-format off
const uint16_t PROGMEM keymaps[][MATRIX_ROWS][MATRIX_COLS] = {
    [RSTHD] = LAYOUT(
        KC_LALT,            KC_SLGV,            KC_C,               KC_Y,               KC_F,               KC_K,                                   KC_Z,               KC_L,               KC_CMQM,            KC_SCLN,            KC_QUOT,            KC_EQUAL,
        KC_LGUI,            KC_R,               KC_S,               KC_T,               KC_H,               KC_D,                                   KC_M,               KC_N,               KC_A,               KC_I,               KC_O,               KC_MINS,
        KC_LCTL,            KC_J,               KC_V,               KC_G,               KC_P,               KC_B,                                   KC_X,               KC_W,               KC_DTEX,            KC_U,               KC_Q,               KC_BSLS,
                                                KC_TAB,             KC_BSPC,            KC_E,               ITT(NUMPAD),                            ITT(SYMBOLS),       KC_SPC,             KC_DEL,             TO_DEFAULT,
                                                                    KC_ENTER,           KC_LSFT,                                                                        KC_RSFT,            KC_ENTER
    ),
    [NUMPAD] = LAYOUT(
        KC_LALT,            KC_KP_SLASH,        KC_KP_7,            KC_KP_8,            KC_KP_9,            KC_KP_DOT_COMMA,                        KC_PERC,            KC_TG_LPRN,         TD(TD_ARW_UP),      KC_TG_RPRN,         KC_QUOT,            KC_RALT,
        KC_LGUI,            KC_KP_0,            KC_KP_4,            KC_KP_5,            KC_KP_6,            KC_KP_PLUS,                             KC_HOME,            TD(TD_ARW_LEFT),    TD(TD_ARW_DOWN),    TD(TD_ARW_RIGHT),   KC_PGUP,            KC_MINS,
        KC_LCTL,            KC_KP_ASTERISK,     KC_KP_1,            KC_KP_2,            KC_KP_3,            KC_KP_MINUS,                            KC_END,             DM_REC1,            KC_DTEX,            DM_PLY1,            KC_PGDN,            KC_RCTL,
                                                KC_TAB,             KC_BSPC,            KC_E,               LAYER_ENTRY,                            ITT(SYMBOLS),       KC_SPC,             KC_DEL,             TO_DEFAULT,
                                                                    KC_KP_ENTER,        KC_LSFT,                                                                        KC_RSFT,            KC_ENTER
    ),
    [SYMBOLS] = LAYOUT(
        KC_LALT,            KC_SLSH_0,          KC_AMPR_1,          KC_AT_2,            KC_HASH_3,          KC_DLR_4,                               KC_PERC_5,          KC_CIRC_6,          KC_QUES_7,          KC_COLN_8,          KC_DQUO_9,          KC_PLUS,
        KC_LGUI,            KC_TG_LLT,          KC_TG_LBRC,         KC_TG_LPRN,         KC_TG_LCBR,         KC_TILD,                                KC_GRAVE,           KC_TG_RCBR,         KC_TG_RPRN,         KC_TG_RBRC,         KC_TG_RGT,          KC_UNDS,
        KC_LCTL,            KC_BSLS,            KC_MINUS,           KC_PLUS,            KC_ASTR,            KC_PIPE,                                KC_NO,              KC_PIPE,            KC_EXDT,            KC_SCLN,            KC_QUOT,            KC_BSLS,
                                                KC_TAB,             KC_BSPC,            KC_EQUAL,           ITT(SYSTEM),                            LAYER_ENTRY,        KC_SPC,             KC_DEL,             TO_DEFAULT,
                                                                    KC_ENTER,           KC_LSFT,                                                                        KC_RSFT,            KC_ENTER
    ),
    [SYSTEM] = LAYOUT(
        LALT_T(KC_F1),      KC_F2,              KC_F3,              KC_F4,              KC_F5,              KC_F6,                                  KC_F7,              KC_F8,              KC_F9,              KC_F10,             KC_F11,             KC_F12,
        KC_LGUI,            MS_BTN1,            MS_LEFT,            MS_UP,              MS_RGHT,            KC_AUDIO_VOL_UP,                        KC_HOME,            TD(HUD_KEYS),       TD(TD_ARW_UP),      TD(HUD_ON_OFF),     KC_PGUP,            TD(CAPS_LOCK),
        KC_LCTL,            MS_BTN2,            TD(NUM_LOCK),       MS_DOWN,            KC_AUDIO_MUTE,      KC_AUDIO_VOL_DOWN,                      KC_END,             TD(TD_ARW_LEFT),    TD(TD_ARW_DOWN),    TD(TD_ARW_RIGHT),   KC_PGDN,            KC_RCTL,
                                                MS_BTN3,            KC_BSPC,            KC_MEDIA_PLAY_PAUSE,TO(RSTHD),                              KC_NO,              KC_SPC,             KC_DEL,             TD(ENTER_GAMING),
                                                                    KC_ENTER,           KC_LSFT,                                                                        KC_RSFT,            KC_ENTER
    ),
    [GAMING] = LAYOUT(
        KC_ESC,             KC_TAB,             KC_Q,               KC_W,               KC_E,               KC_T,                                   KC_5,               KC_6,               KC_7,               KC_8,               KC_9,               KC_0,
        KC_1,               KC_LSFT,            KC_A,               KC_S,               KC_D,               KC_F,                                   KC_G,               KC_LEFT,            KC_UP,              KC_RIGHT,           KC_I,               KC_M,
        KC_2,               KC_LCTL,            KC_Z,               KC_X,               KC_C,               KC_V,                                   KC_B,               KC_R,               KC_DOWN,            KC_DOT,             KC_RCTL,            ITT(RSTHD),
                                                KC_LALT,            KC_BSPC,            KC_SPC,             ITT(NUMPAD),                            ITT(SYMBOLS),       KC_SPC,             KC_DEL,             TD(RETURN_RSTHD),
                                                                    KC_3,               KC_4,                                                                           KC_RSFT,            KC_ENTER
    ),
};
// clang-format on
