// Copyright 2026 @mroukema
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <stdbool.h>
#include <stdint.h>

// The keyboard's side of the HUD protocol. See readme.md in this folder for the message format.
// Plain C with no QMK dependency, so the same code runs in the host tests.

#define HUD_PROTOCOL_VERSION 1
#define HUD_REPORT_SIZE 32
#define HUD_SECRET_SIZE 16
#define HUD_SWITCH_BYTES 13
#define HUD_BOARD_ID_SIZE 19

// The session ends when the HUD hasn't sent a valid ping for this long.
#define HUD_SESSION_TIMEOUT_MS 5000
// How long the pairing keys must be held, alone, before the keyboard accepts a new secret.
#define HUD_PAIRING_HOLD_MS 3000
// At most one handshake in this time, so that a misbehaving program can't slow the keyboard down. The ATmega32U4 takes
// over 50 ms for one. The HUD never asks more than once a second.
#ifdef __AVR__
#    define HUD_HELLO_INTERVAL_MS 1000
#else
#    define HUD_HELLO_INTERVAL_MS 100
#endif

enum hud_message {
    HUD_MSG_HELLO     = 0x01,
    HUD_MSG_PAIR      = 0x02,
    HUD_MSG_PING      = 0x03,
    HUD_MSG_HELLO_ACK = 0x81,
    HUD_MSG_PAIR_ACK  = 0x82,
    HUD_MSG_STATE     = 0x83,
    HUD_MSG_BOARD_ID  = 0x84,
};

enum hud_ack_flags {
    HUD_ACK_PAIRED       = 1 << 0,
    HUD_ACK_PAIRING_OPEN = 1 << 1,
};

enum hud_state_flags {
    HUD_STATE_LAYERS_ONLY = 1 << 0,
    HUD_STATE_HAS_LOCKS   = 1 << 1, // the bits below are in use, which older firmware didn't do
    HUD_STATE_CAPS_LOCK   = 1 << 2,
    HUD_STATE_CAPS_WORD   = 1 << 3,
    HUD_STATE_SCROLL_LOCK = 1 << 4,
    HUD_STATE_NUM_LOCK    = 1 << 5,
};

enum hud_pair_status {
    HUD_PAIR_STORED      = 0,
    HUD_PAIR_NOT_OPEN    = 1,
    HUD_PAIR_BAD_REQUEST = 2,
};

// Exactly the plaintext of a STATE message.
typedef struct __attribute__((packed)) {
    uint8_t flags;
    uint8_t layers[4]; // little endian bit mask
    uint8_t default_layer;
    uint8_t switches[HUD_SWITCH_BYTES]; // bit (row * columns + column), least significant bit first
} hud_state_t;

typedef struct {
    uint8_t version_major;
    uint8_t version_minor;
    uint8_t rows;
    uint8_t cols;
    char    id[HUD_BOARD_ID_SIZE]; // filled up with zeros, and all zero when there is none
} hud_board_t;

void hud_protocol_init(const hud_board_t *board);
void hud_protocol_receive(const uint8_t report[HUD_REPORT_SIZE]);
void hud_protocol_task(void);
void hud_protocol_toggle_layers_only(void);
// While off, the keyboard sends nothing and ignores everything from the computer, including pairing.
void hud_protocol_toggle_off(void);

// Provided by hud.c on the keyboard, and by the test harness on a computer.
uint32_t hud_platform_now_ms(void);
bool     hud_platform_can_send(void);
void     hud_platform_send(uint8_t report[HUD_REPORT_SIZE]);
void     hud_platform_nonce(uint8_t out[16]); // must never repeat, even after a restart
void     hud_platform_load_secret(uint8_t secret[HUD_SECRET_SIZE]); // all zero when there is none
void     hud_platform_save_secret(const uint8_t secret[HUD_SECRET_SIZE]);
void     hud_platform_read_state(hud_state_t *state);
bool     hud_platform_pairing_keys_held(void);
