// Copyright 2026 @mroukema
// SPDX-License-Identifier: GPL-2.0-or-later

#include "hud.h"

#include <string.h>

#include "hud_crypto.h"
#include "hud_protocol.h"
#include "quantum.h"
#include "raw_hid.h"
#include "user_data.h"

#if defined(MCU_RP)
#    include "usb_driver.h"
#    include "usb_endpoints.h"
#    include "hardware/structs/rosc.h"
#    include "hardware/structs/timer.h"
#    include "hardware/sync.h"
#    include "hardware_id.h"
#elif defined(PROTOCOL_LUFA)
#    include "lufa.h"
#    include "usb_descriptor.h"
#else
#    error "The HUD doesn't know this processor yet: see hud_platform_can_send() and hud_platform_nonce()"
#endif

#if !defined(HUD_BOARD_VERSION_MAJOR) || !defined(HUD_BOARD_VERSION_MINOR)
#    error "Define HUD_BOARD_VERSION_MAJOR and HUD_BOARD_VERSION_MINOR in the keymap's config.h"
#endif

#ifndef HUD_PAIRING_KEYS
#    error "Define HUD_PAIRING_KEYS in the keymap's config.h"
#endif

#ifndef HUD_BOARD_ID
#    define HUD_BOARD_ID ""
#endif

_Static_assert(sizeof(HUD_BOARD_ID) - 1 <= HUD_BOARD_ID_SIZE, "HUD_BOARD_ID can have at most 19 characters");
_Static_assert(MATRIX_ROWS * MATRIX_COLS <= HUD_SWITCH_BYTES * 8, "The matrix is too large for one HUD message");
_Static_assert(sizeof(((user_data_t *)0)->hud_secret) == HUD_SECRET_SIZE, "The stored secret has the wrong size");

static const keypos_t pairing_keys[] = HUD_PAIRING_KEYS;

#ifdef MCU_RP
// QMK reads this for the USB serial number in the USB interrupt. Reading the id makes the flash unreadable for a
// moment, and the timer and SPI interrupts run from flash and come first, so they must wait.
hardware_id_t get_hardware_id(void) {
    void          flash_get_unique_id(uint8_t *);
    hardware_id_t id = {0};

    uint32_t interrupts = save_and_disable_interrupts();
    flash_get_unique_id((uint8_t *)&id);
    restore_interrupts(interrupts);
    return id;
}
#endif

void hud_init(void) {
    hud_board_t board = {
        .version_major = HUD_BOARD_VERSION_MAJOR,
        .version_minor = HUD_BOARD_VERSION_MINOR,
        .rows          = MATRIX_ROWS,
        .cols          = MATRIX_COLS,
    };
    memcpy(board.id, HUD_BOARD_ID, sizeof(HUD_BOARD_ID) - 1);
    hud_protocol_init(&board);
}

void hud_task(void) {
    hud_protocol_task();
}

void hud_toggle_layers_only(void) {
    hud_protocol_toggle_layers_only();
}

void hud_toggle_off(void) {
    hud_protocol_toggle_off();
}

void raw_hid_receive(uint8_t *data, uint8_t length) {
    if (length == HUD_REPORT_SIZE) {
        hud_protocol_receive(data);
    }
}

uint32_t hud_platform_now_ms(void) {
    return timer_read32();
}

// raw_hid_send() waits up to 100 ms when nobody reads the reports, which would hold up typing.
#ifdef MCU_RP
bool hud_platform_can_send(void) {
    extern usb_endpoint_in_t usb_endpoints_in[USB_ENDPOINT_IN_COUNT];

    osalSysLock();
    bool ready = !obqIsFullI(&usb_endpoints_in[USB_ENDPOINT_IN_RAW].obqueue);
    osalSysUnlock();
    return ready;
}
#else
bool hud_platform_can_send(void) {
    if (USB_DeviceState != DEVICE_STATE_Configured) return false;
    Endpoint_SelectEndpoint(RAW_IN_EPNUM);
    return Endpoint_IsReadWriteAllowed();
}
#endif

void hud_platform_send(uint8_t report[HUD_REPORT_SIZE]) {
    raw_hid_send(report, HUD_REPORT_SIZE);
}

// Each session needs a value that never repeats.
#ifdef MCU_RP
// The ring oscillator drifts against the clock that samples it.
void hud_platform_nonce(uint8_t out[16]) {
    static uint8_t pool[32];
    hud_sha256_t   ctx;

    hud_sha256_init(&ctx);
    hud_sha256_update(&ctx, pool, sizeof(pool));
    for (uint8_t i = 0; i < 16; i++) {
        uint32_t sample = 0;
        for (uint8_t bit = 0; bit < 32; bit++) {
            sample = (sample << 1) | (rosc_hw->randombit & 1);
            wait_us(1); // the oscillator is slower than the processor
        }
        hud_sha256_update(&ctx, &sample, sizeof(sample));
        sample = timer_hw->timerawl;
        hud_sha256_update(&ctx, &sample, sizeof(sample));
    }
    hud_sha256_final(&ctx, pool);

    // Hash again, so that what goes over USB doesn't reveal the pool.
    uint8_t digest[32];
    hud_sha256_init(&ctx);
    hud_sha256_update(&ctx, "HUD-rand", 8);
    hud_sha256_update(&ctx, pool, sizeof(pool));
    hud_sha256_final(&ctx, digest);
    memcpy(out, digest, 16);
}
#else
// There is no good source of randomness here, and none is needed: the nonce isn't secret. Counting the starts with a
// session, and the sessions since then, never repeats either.
void hud_platform_nonce(uint8_t out[16]) {
    static uint32_t count[2];

    if (count[1]++ == 0) {
        user_data_read(hud_starts, &count[0]);
        count[0]++;
        user_data_write(hud_starts, &count[0]);
    }
    memset(out, 0, 16);
    memcpy(out, count, sizeof(count));
}
#endif

void hud_platform_load_secret(uint8_t secret[HUD_SECRET_SIZE]) {
    user_data_read(hud_secret, secret);
}

void hud_platform_save_secret(const uint8_t secret[HUD_SECRET_SIZE]) {
    user_data_write(hud_secret, secret);
}

void hud_platform_read_state(hud_state_t *state) {
    for (uint8_t i = 0; i < sizeof(state->layers); i++) {
        state->layers[i] = (uint32_t)layer_state >> (8 * i);
    }
    state->default_layer = get_highest_layer(default_layer_state);

    // The computer keeps the locks, and tells every keyboard. Caps Word is the keyboard's own.
    const led_t locks = host_keyboard_led_state();
    state->flags |= HUD_STATE_HAS_LOCKS;
    if (locks.caps_lock) state->flags |= HUD_STATE_CAPS_LOCK;
    if (locks.scroll_lock) state->flags |= HUD_STATE_SCROLL_LOCK;
    if (locks.num_lock) state->flags |= HUD_STATE_NUM_LOCK;
#ifdef CAPS_WORD_ENABLE
    if (is_caps_word_on()) state->flags |= HUD_STATE_CAPS_WORD;
#endif

    // The matrix, not key events: combos and swap hands change or swallow those.
    for (uint8_t row = 0; row < MATRIX_ROWS; row++) {
        matrix_row_t switches = matrix_get_row(row);
        for (uint8_t col = 0; col < MATRIX_COLS; col++) {
            if (switches & ((matrix_row_t)1 << col)) {
                uint8_t index = row * MATRIX_COLS + col;
                state->switches[index / 8] |= 1 << (index % 8);
            }
        }
    }
}

// True only when the pairing keys are down and no other key is.
bool hud_platform_pairing_keys_held(void) {
    for (uint8_t row = 0; row < MATRIX_ROWS; row++) {
        matrix_row_t expected = 0;
        for (uint8_t i = 0; i < ARRAY_SIZE(pairing_keys); i++) {
            if (pairing_keys[i].row == row) {
                expected |= (matrix_row_t)1 << pairing_keys[i].col;
            }
        }
        if (matrix_get_row(row) != expected) {
            return false;
        }
    }
    return true;
}
