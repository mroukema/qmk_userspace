// Copyright 2026 @mroukema
// SPDX-License-Identifier: GPL-2.0-or-later

#include "hud_crypto.h"

#include <string.h>

static uint32_t load_be32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static void store_be32(uint8_t *p, uint32_t v) {
    p[0] = v >> 24;
    p[1] = v >> 16;
    p[2] = v >> 8;
    p[3] = v;
}

bool hud_equal(const uint8_t *a, const uint8_t *b, size_t length) {
    uint8_t diff = 0;
    for (size_t i = 0; i < length; i++) {
        diff |= a[i] ^ b[i];
    }
    return diff == 0;
}

/*
 * SHA-256 (FIPS 180-4)
 */
static const uint32_t sha256_k[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, //
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, //
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, //
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, //
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, //
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, //
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, //
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2, //
};

static uint32_t rotr(uint32_t x, uint8_t n) {
    return (x >> n) | (x << (32 - n));
}

static void sha256_block(hud_sha256_t *ctx) {
    uint32_t w[64];
    uint32_t s[8];
    for (uint8_t i = 0; i < 16; i++) {
        w[i] = load_be32(&ctx->block[i * 4]);
    }
    for (uint8_t i = 16; i < 64; i++) {
        uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
        uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i]        = w[i - 16] + s0 + w[i - 7] + s1;
    }
    memcpy(s, ctx->h, sizeof(s));
    for (uint8_t i = 0; i < 64; i++) {
        uint32_t s1 = rotr(s[4], 6) ^ rotr(s[4], 11) ^ rotr(s[4], 25);
        uint32_t t1 = s[7] + s1 + ((s[4] & s[5]) ^ (~s[4] & s[6])) + sha256_k[i] + w[i];
        uint32_t s0 = rotr(s[0], 2) ^ rotr(s[0], 13) ^ rotr(s[0], 22);
        uint32_t t2 = s0 + ((s[0] & s[1]) ^ (s[0] & s[2]) ^ (s[1] & s[2]));
        memmove(&s[1], &s[0], 7 * sizeof(s[0]));
        s[4] += t1;
        s[0] = t1 + t2;
    }
    for (uint8_t i = 0; i < 8; i++) {
        ctx->h[i] += s[i];
    }
}

void hud_sha256_init(hud_sha256_t *ctx) {
    static const uint32_t initial[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    memcpy(ctx->h, initial, sizeof(initial));
    ctx->length = 0;
}

void hud_sha256_update(hud_sha256_t *ctx, const void *data, size_t length) {
    const uint8_t *bytes = data;
    while (length--) {
        ctx->block[ctx->length++ % 64] = *bytes++;
        if (ctx->length % 64 == 0) {
            sha256_block(ctx);
        }
    }
}

void hud_sha256_final(hud_sha256_t *ctx, uint8_t out[32]) {
    static const uint8_t pad[64] = {0x80};
    uint8_t              bits[8] = {0};
    store_be32(&bits[4], ctx->length * 8);
    hud_sha256_update(ctx, pad, 1 + (119 - ctx->length % 64) % 64);
    hud_sha256_update(ctx, bits, sizeof(bits));
    for (uint8_t i = 0; i < 8; i++) {
        store_be32(&out[i * 4], ctx->h[i]);
    }
}

void hud_hmac(const uint8_t key[16], const char label[8], const uint8_t *a, size_t a_length, const uint8_t *b, size_t b_length, uint8_t out[32]) {
    hud_sha256_t ctx;
    uint8_t      pad[64];

    memset(pad, 0x36, sizeof(pad));
    for (uint8_t i = 0; i < 16; i++) {
        pad[i] ^= key[i];
    }
    hud_sha256_init(&ctx);
    hud_sha256_update(&ctx, pad, sizeof(pad));
    hud_sha256_update(&ctx, label, 8);
    hud_sha256_update(&ctx, a, a_length);
    hud_sha256_update(&ctx, b, b_length);
    hud_sha256_final(&ctx, out);

    for (uint8_t i = 0; i < sizeof(pad); i++) {
        pad[i] ^= 0x36 ^ 0x5c;
    }
    hud_sha256_init(&ctx);
    hud_sha256_update(&ctx, pad, sizeof(pad));
    hud_sha256_update(&ctx, out, 32);
    hud_sha256_final(&ctx, out);
}

/*
 * AES-128, encryption only (FIPS 197)
 */
static const uint8_t sbox[256] = {
    0x63, 0x7c, 0x77, 0x7b, 0xf2, 0x6b, 0x6f, 0xc5, 0x30, 0x01, 0x67, 0x2b, 0xfe, 0xd7, 0xab, 0x76,
    0xca, 0x82, 0xc9, 0x7d, 0xfa, 0x59, 0x47, 0xf0, 0xad, 0xd4, 0xa2, 0xaf, 0x9c, 0xa4, 0x72, 0xc0,
    0xb7, 0xfd, 0x93, 0x26, 0x36, 0x3f, 0xf7, 0xcc, 0x34, 0xa5, 0xe5, 0xf1, 0x71, 0xd8, 0x31, 0x15,
    0x04, 0xc7, 0x23, 0xc3, 0x18, 0x96, 0x05, 0x9a, 0x07, 0x12, 0x80, 0xe2, 0xeb, 0x27, 0xb2, 0x75,
    0x09, 0x83, 0x2c, 0x1a, 0x1b, 0x6e, 0x5a, 0xa0, 0x52, 0x3b, 0xd6, 0xb3, 0x29, 0xe3, 0x2f, 0x84,
    0x53, 0xd1, 0x00, 0xed, 0x20, 0xfc, 0xb1, 0x5b, 0x6a, 0xcb, 0xbe, 0x39, 0x4a, 0x4c, 0x58, 0xcf,
    0xd0, 0xef, 0xaa, 0xfb, 0x43, 0x4d, 0x33, 0x85, 0x45, 0xf9, 0x02, 0x7f, 0x50, 0x3c, 0x9f, 0xa8,
    0x51, 0xa3, 0x40, 0x8f, 0x92, 0x9d, 0x38, 0xf5, 0xbc, 0xb6, 0xda, 0x21, 0x10, 0xff, 0xf3, 0xd2,
    0xcd, 0x0c, 0x13, 0xec, 0x5f, 0x97, 0x44, 0x17, 0xc4, 0xa7, 0x7e, 0x3d, 0x64, 0x5d, 0x19, 0x73,
    0x60, 0x81, 0x4f, 0xdc, 0x22, 0x2a, 0x90, 0x88, 0x46, 0xee, 0xb8, 0x14, 0xde, 0x5e, 0x0b, 0xdb,
    0xe0, 0x32, 0x3a, 0x0a, 0x49, 0x06, 0x24, 0x5c, 0xc2, 0xd3, 0xac, 0x62, 0x91, 0x95, 0xe4, 0x79,
    0xe7, 0xc8, 0x37, 0x6d, 0x8d, 0xd5, 0x4e, 0xa9, 0x6c, 0x56, 0xf4, 0xea, 0x65, 0x7a, 0xae, 0x08,
    0xba, 0x78, 0x25, 0x2e, 0x1c, 0xa6, 0xb4, 0xc6, 0xe8, 0xdd, 0x74, 0x1f, 0x4b, 0xbd, 0x8b, 0x8a,
    0x70, 0x3e, 0xb5, 0x66, 0x48, 0x03, 0xf6, 0x0e, 0x61, 0x35, 0x57, 0xb9, 0x86, 0xc1, 0x1d, 0x9e,
    0xe1, 0xf8, 0x98, 0x11, 0x69, 0xd9, 0x8e, 0x94, 0x9b, 0x1e, 0x87, 0xe9, 0xce, 0x55, 0x28, 0xdf,
    0x8c, 0xa1, 0x89, 0x0d, 0xbf, 0xe6, 0x42, 0x68, 0x41, 0x99, 0x2d, 0x0f, 0xb0, 0x54, 0xbb, 0x16,
};

static uint8_t xtime(uint8_t x) {
    return (x << 1) ^ ((x >> 7) * 0x1b);
}

static void xor_block(uint8_t *out, const uint8_t *in) {
    for (uint8_t i = 0; i < 16; i++) {
        out[i] ^= in[i];
    }
}

static void aes_expand_key(uint8_t rk[176], const uint8_t key[16]) {
    uint8_t rcon = 1;
    memcpy(rk, key, 16);
    for (uint8_t i = 16; i < 176; i += 4) {
        uint8_t t[4];
        memcpy(t, &rk[i - 4], 4);
        if (i % 16 == 0) {
            uint8_t first = t[0];
            t[0]          = sbox[t[1]] ^ rcon;
            t[1]          = sbox[t[2]];
            t[2]          = sbox[t[3]];
            t[3]          = sbox[first];
            rcon          = xtime(rcon);
        }
        for (uint8_t j = 0; j < 4; j++) {
            rk[i + j] = rk[i + j - 16] ^ t[j];
        }
    }
}

static void aes_encrypt(const uint8_t rk[176], uint8_t s[16]) {
    xor_block(s, rk);
    for (uint8_t round = 1; round <= 10; round++) {
        uint8_t t[16];
        // SubBytes and ShiftRows
        for (uint8_t i = 0; i < 16; i++) {
            t[i] = sbox[s[(i * 5) % 16]];
        }
        if (round < 10) {
            // MixColumns
            for (uint8_t c = 0; c < 16; c += 4) {
                uint8_t all   = t[c] ^ t[c + 1] ^ t[c + 2] ^ t[c + 3];
                uint8_t first = t[c];
                for (uint8_t r = 0; r < 4; r++) {
                    uint8_t next = r == 3 ? first : t[c + r + 1];
                    s[c + r]     = t[c + r] ^ all ^ xtime(t[c + r] ^ next);
                }
            }
        } else {
            memcpy(s, t, 16);
        }
        xor_block(s, &rk[round * 16]);
    }
}

/*
 * GCM (NIST SP 800-38D)
 */
static void ghash_block(const hud_gcm_t *ctx, uint32_t y[4], const uint8_t block[16]) {
    uint32_t z[4] = {0};
    uint32_t v[4];
    memcpy(v, ctx->h, sizeof(v));
    for (uint8_t i = 0; i < 4; i++) {
        uint32_t x = y[i] ^ load_be32(&block[i * 4]);
        for (uint8_t bit = 0; bit < 32; bit++) {
            uint32_t mask  = 0 - (x >> 31);
            uint32_t carry = 0 - (v[3] & 1);
            x <<= 1;
            z[0] ^= v[0] & mask;
            z[1] ^= v[1] & mask;
            z[2] ^= v[2] & mask;
            z[3] ^= v[3] & mask;
            v[3] = (v[3] >> 1) | (v[2] << 31);
            v[2] = (v[2] >> 1) | (v[1] << 31);
            v[1] = (v[1] >> 1) | (v[0] << 31);
            v[0] = (v[0] >> 1) ^ (carry & 0xe1000000);
        }
    }
    memcpy(y, z, sizeof(z));
}

void hud_gcm_init(hud_gcm_t *ctx, const uint8_t key[16]) {
    uint8_t h[16] = {0};
    aes_expand_key(ctx->round_keys, key);
    aes_encrypt(ctx->round_keys, h);
    for (uint8_t i = 0; i < 4; i++) {
        ctx->h[i] = load_be32(&h[i * 4]);
    }
}

void hud_gcm_seal(const hud_gcm_t *ctx, const uint8_t nonce[12], const uint8_t *aad, size_t aad_length, uint8_t *data, size_t length, uint8_t tag[HUD_TAG_SIZE]) {
    uint32_t y[4]      = {0};
    uint8_t  block[16] = {0};

    memcpy(block, aad, aad_length);
    ghash_block(ctx, y, block);

    for (size_t offset = 0; offset < length; offset += 16) {
        size_t  size = length - offset < 16 ? length - offset : 16;
        uint8_t stream[16];
        memcpy(stream, nonce, 12);
        store_be32(&stream[12], 2 + offset / 16);
        aes_encrypt(ctx->round_keys, stream);
        for (size_t i = 0; i < size; i++) {
            data[offset + i] ^= stream[i];
        }
        memset(block, 0, sizeof(block));
        memcpy(block, &data[offset], size);
        ghash_block(ctx, y, block);
    }

    memset(block, 0, sizeof(block));
    store_be32(&block[4], aad_length * 8);
    store_be32(&block[12], length * 8);
    ghash_block(ctx, y, block);

    memcpy(block, nonce, 12);
    store_be32(&block[12], 1);
    aes_encrypt(ctx->round_keys, block);
    for (uint8_t i = 0; i < HUD_TAG_SIZE; i++) {
        tag[i] = block[i] ^ (y[i / 4] >> (24 - 8 * (i % 4)));
    }
}
