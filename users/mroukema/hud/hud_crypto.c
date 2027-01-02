// Copyright 2026 @mroukema
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Written to be small, in flash and in RAM, so that it fits on an ATmega32U4 too. The few parts in assembly are for its
// speed: the same code in C would hold up typing. test/vectors.c checks them.

#include "hud_crypto.h"

#include <string.h>

#ifdef __AVR__
#    include <avr/pgmspace.h>
#else
#    define PROGMEM
#    define pgm_read_byte(address) (*(address))
#    define pgm_read_dword(address) (*(address))
#    define memcpy_P memcpy
#endif

static uint32_t load_be32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static void store_be32(uint8_t *p, uint32_t v) {
    for (uint8_t i = 4; i--; v >>= 8) {
        p[i] = v;
    }
}

// Inline, because that saves the ATmega 7% of the time a state takes
static inline __attribute__((always_inline)) void xor_bytes(uint8_t *out, const uint8_t *in, uint8_t length) {
    while (length--) {
        *out++ ^= *in++;
    }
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
static const uint32_t sha256_k[64] PROGMEM = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, //
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, //
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, //
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, //
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, //
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, //
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, //
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2, //
};

static const uint32_t sha256_initial[8] PROGMEM = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};

#ifdef __AVR__
// The AVR shifts by one bit at a time, and the compiler's loop for it takes twice as long
static __attribute__((noinline)) uint32_t rotr(uint32_t x, uint8_t n) {
    for (; n >= 8; n -= 8) {
        __asm__("mov __tmp_reg__, %A0 \n mov %A0, %B0 \n mov %B0, %C0 \n mov %C0, %D0 \n mov %D0, __tmp_reg__" : "+r"(x));
    }
    for (; n; n--) {
        __asm__("bst %A0, 0 \n lsr %D0 \n ror %C0 \n ror %B0 \n ror %A0 \n bld %D0, 7" : "+r"(x));
    }
    return x;
}
#else
static uint32_t rotr(uint32_t x, uint8_t n) {
    return (x >> n) | (x << (32 - n));
}
#endif

// rotr(x, c) ^ rotr(x, b + c) ^ rotr(x, a + b + c)
static uint32_t rotr3(uint32_t x, uint8_t a, uint8_t b, uint8_t c) {
    return rotr(rotr(rotr(x, a) ^ x, b) ^ x, c);
}

static void sha256_block(hud_sha256_t *ctx) {
    uint32_t *w = ctx->words; // the last 16 words of the message schedule
    uint32_t  s[8];
    for (uint8_t i = 0; i < 16; i++) {
        w[i] = load_be32(&ctx->block[i * 4]);
    }
    memcpy(s, ctx->h, sizeof(s));
    for (uint8_t i = 0; i < 64; i++) {
        uint32_t *now = &w[i % 16];
        if (i >= 16) {
            uint32_t x = w[(i + 1) % 16];
            *now += rotr(rotr(x, 11) ^ x, 7) ^ (rotr(x, 3) & 0x1fffffff);
            x = w[(i + 14) % 16];
            *now += rotr(rotr(x, 2) ^ x, 17) ^ (rotr(x, 10) & 0x003fffff);
            *now += w[(i + 9) % 16];
        }
        uint32_t t = s[7] + rotr3(s[4], 14, 5, 6) + (s[6] ^ (s[4] & (s[5] ^ s[6]))) + pgm_read_dword(&sha256_k[i]) + *now;
        uint32_t u = t + rotr3(s[0], 9, 11, 2) + ((s[0] & s[1]) | (s[2] & (s[0] | s[1])));
        memmove(&s[1], &s[0], 7 * sizeof(s[0]));
        s[4] += t;
        s[0] = u;
    }
    for (uint8_t i = 0; i < 8; i++) {
        ctx->h[i] += s[i];
    }
}

void hud_sha256_init(hud_sha256_t *ctx) {
    memcpy_P(ctx->h, sha256_initial, sizeof(sha256_initial));
    ctx->length = 0;
}

static void sha256_byte(hud_sha256_t *ctx, uint8_t byte) {
    ctx->block[ctx->length++ % 64] = byte;
    if (ctx->length % 64 == 0) {
        sha256_block(ctx);
    }
}

void hud_sha256_update(hud_sha256_t *ctx, const void *data, size_t length) {
    const uint8_t *bytes = data;
    while (length--) {
        sha256_byte(ctx, *bytes++);
    }
}

void hud_sha256_final(hud_sha256_t *ctx, uint8_t out[32]) {
    const uint16_t bits = ctx->length * 8;
    uint8_t        next = 0x80;
    do {
        sha256_byte(ctx, next);
        next = 0;
    } while (ctx->length % 64 != 62);
    sha256_byte(ctx, bits >> 8);
    sha256_byte(ctx, bits);
    for (uint8_t i = 0; i < 8; i++) {
        store_be32(&out[i * 4], ctx->h[i]);
    }
}

static void hmac_start(hud_sha256_t *ctx, const uint8_t key[16], uint8_t pad) {
    hud_sha256_init(ctx);
    for (uint8_t i = 0; i < 64; i++) {
        sha256_byte(ctx, i < 16 ? key[i] ^ pad : pad);
    }
}

void hud_hmac(const uint8_t key[16], const char label[8], const uint8_t *a, size_t a_length, const uint8_t *b, size_t b_length, uint8_t out[32]) {
    hud_sha256_t ctx;

    hmac_start(&ctx, key, 0x36);
    hud_sha256_update(&ctx, label, 8);
    hud_sha256_update(&ctx, a, a_length);
    hud_sha256_update(&ctx, b, b_length);
    hud_sha256_final(&ctx, out);

    hmac_start(&ctx, key, 0x5c);
    hud_sha256_update(&ctx, out, 32);
    hud_sha256_final(&ctx, out);
}

/*
 * AES-128, encryption only (FIPS 197)
 */
// clang-format off
static const uint8_t sbox[256] PROGMEM = {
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
// clang-format on

static uint8_t sub(uint8_t x) {
    return pgm_read_byte(&sbox[x]);
}

static uint8_t xtime(uint8_t x) {
    return (x << 1) ^ ((x & 0x80) ? 0x1b : 0);
}

// Makes the round keys as it goes, because storing them takes 176 bytes for each session.
static void aes_encrypt(const uint8_t key[16], uint8_t s[16]) {
    uint8_t k[16];
    uint8_t rcon = 1;

    memcpy(k, key, 16);
    xor_bytes(s, k, 16);
    for (uint8_t round = 1; round <= 10; round++) {
        uint8_t t[16];
        memcpy(t, s, 16);

        uint8_t *column = s;
        for (uint8_t c = 0; c < 16; c += 4) {
            // SubBytes and ShiftRows
            uint8_t a0 = sub(t[c]);
            uint8_t a1 = sub(t[(c + 5) & 15]);
            uint8_t a2 = sub(t[(c + 10) & 15]);
            uint8_t a3 = sub(t[(c + 15) & 15]);
            if (round < 10) {
                // MixColumns
                const uint8_t all   = a0 ^ a1 ^ a2 ^ a3;
                const uint8_t first = a0;
                a0 ^= all ^ xtime(a0 ^ a1);
                a1 ^= all ^ xtime(a1 ^ a2);
                a2 ^= all ^ xtime(a2 ^ a3);
                a3 ^= all ^ xtime(a3 ^ first);
            }
            *column++ = a0;
            *column++ = a1;
            *column++ = a2;
            *column++ = a3;
        }
        // The next round key
        k[0] ^= sub(k[13]) ^ rcon;
        k[1] ^= sub(k[14]);
        k[2] ^= sub(k[15]);
        k[3] ^= sub(k[12]);
        rcon = xtime(rcon);
        xor_bytes(&k[4], &k[0], 12);
        xor_bytes(s, k, 16);
    }
}

/*
 * GCM (NIST SP 800-38D)
 */

#ifdef __AVR__
// y = y * h, with the running product in 16 registers. A plain loop in C takes about ten times as long.
static __attribute__((naked, noinline, used)) void ghash_multiply(uint8_t y[16], const uint8_t h[16]) {
    // r25:r24 is y, r23:r22 is h. Z is y, X is the next byte of y, and Y is h.
    __asm__ volatile(
        ".irp r, 2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,28,29\n push r\\r\n .endr\n"
        "movw r30, r24\n"
        "movw r26, r24\n adiw r26, 16\n"
        "movw r28, r22\n"
        ".irp r, 2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17\n clr r\\r\n .endr\n"
        "ldi r19, 16\n"
        "1: ld r18, -X\n"
        "ldi r20, 8\n"
        "2: lsr r2\n"
        ".irp r, 3,4,5,6,7,8,9,10,11,12,13,14,15,16,17\n ror r\\r\n .endr\n"
        "brcc 3f\n"
        "ldi r21, 0xe1\n eor r2, r21\n"
        "3: lsr r18\n"
        "brcc 4f\n"
        ".irp r, 2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17\n ldd r21, Y+\\r-2\n eor r\\r, r21\n .endr\n"
        "4: dec r20\n brne 2b\n"
        "dec r19\n brne 1b\n"
        ".irp r, 2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17\n std Z+\\r-2, r\\r\n .endr\n"
        ".irp r, 29,28,17,16,15,14,13,12,11,10,9,8,7,6,5,4,3,2\n pop r\\r\n .endr\n"
        "ret\n");
}
#endif

// y = (y ^ block) * h, from the last bit to the first: y = y / x each time, plus h for a 1
static void ghash_block(const uint8_t h[16], uint8_t y[16], const uint8_t block[16]) {
    xor_bytes(y, block, 16);
#ifdef __AVR__
    ghash_multiply(y, h);
#else
    uint32_t z[4] = {0};
    for (uint8_t i = 128; i--;) {
        const uint32_t carry = 0 - (z[3] & 1);
        const uint32_t one   = 0 - (uint32_t)((y[i / 8] >> (7 - i % 8)) & 1);
        z[3]                 = (z[3] >> 1) | (z[2] << 31);
        z[2]                 = (z[2] >> 1) | (z[1] << 31);
        z[1]                 = (z[1] >> 1) | (z[0] << 31);
        z[0]                 = (z[0] >> 1) ^ (carry & 0xe1000000);
        for (uint8_t j = 0; j < 4; j++) {
            z[j] ^= load_be32(&h[j * 4]) & one;
        }
    }
    for (uint8_t j = 0; j < 4; j++) {
        store_be32(&y[j * 4], z[j]);
    }
#endif
}

void hud_gcm_init(hud_gcm_t *ctx, const uint8_t key[16]) {
    memcpy(ctx->key, key, 16);
    memset(ctx->h, 0, 16);
    aes_encrypt(ctx->key, ctx->h);
}

static void encrypt_counter(const hud_gcm_t *ctx, const uint8_t nonce[12], uint8_t counter, uint8_t out[16]) {
    memset(out, 0, 16);
    memcpy(out, nonce, 12);
    out[15] = counter;
    aes_encrypt(ctx->key, out);
}

void hud_gcm_seal(const hud_gcm_t *ctx, const uint8_t nonce[12], const uint8_t *aad, uint8_t aad_length, uint8_t *data, uint8_t length, uint8_t tag[HUD_TAG_SIZE]) {
    uint8_t y[16]     = {0};
    uint8_t block[16] = {0};
    uint8_t stream[16];
    uint8_t counter = 1;

    memcpy(block, aad, aad_length);
    ghash_block(ctx->h, y, block);

    for (uint8_t left = length; left;) {
        const uint8_t size = left < 16 ? left : 16;
        encrypt_counter(ctx, nonce, ++counter, stream);
        xor_bytes(data, stream, size);
        memset(block, 0, sizeof(block));
        memcpy(block, data, size);
        ghash_block(ctx->h, y, block);
        data += size;
        left -= size;
    }

    memset(block, 0, sizeof(block));
    block[7]  = aad_length * 8;
    block[15] = length * 8;
    ghash_block(ctx->h, y, block);

    encrypt_counter(ctx, nonce, 1, stream);
    xor_bytes(stream, y, HUD_TAG_SIZE);
    memcpy(tag, stream, HUD_TAG_SIZE);
}
