// Copyright 2026 @mroukema
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Messages to hash can have up to 8191 bytes.
// AES-128-GCM with a 64 bit tag, and HMAC-SHA256. Plain C, so the same code runs in the host tests.

#define HUD_TAG_SIZE 8

typedef struct {
    uint8_t key[16];
    uint8_t h[16];
} hud_gcm_t;

typedef struct {
    uint32_t h[8];
    union {
        uint8_t  block[64];
        uint32_t words[16];
    };
    uint16_t length;
} hud_sha256_t;

void hud_sha256_init(hud_sha256_t *ctx);
void hud_sha256_update(hud_sha256_t *ctx, const void *data, size_t length);
void hud_sha256_final(hud_sha256_t *ctx, uint8_t out[32]);

// HMAC-SHA256 over label || a || b, with a 16 byte key.
void hud_hmac(const uint8_t key[16], const char label[8], const uint8_t *a, size_t a_length, const uint8_t *b, size_t b_length, uint8_t out[32]);

void hud_gcm_init(hud_gcm_t *ctx, const uint8_t key[16]);
// Encrypts data in place and writes the tag. aad_length must be 16 or less, and length 31 or less.
void hud_gcm_seal(const hud_gcm_t *ctx, const uint8_t nonce[12], const uint8_t *aad, uint8_t aad_length, uint8_t *data, uint8_t length, uint8_t tag[HUD_TAG_SIZE]);

bool hud_equal(const uint8_t *a, const uint8_t *b, size_t length);
