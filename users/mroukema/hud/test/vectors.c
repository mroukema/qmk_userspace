// Copyright 2026 @mroukema
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Prints what hud_crypto.c makes of a few inputs. hud.test.js runs it on the computer and on a simulated ATmega32U4,
// which has its own assembly in there, and compares the two. On the ATmega it also prints how long each part takes.
#include <stdio.h>
#include <string.h>

#include "../hud_crypto.h"

#ifdef __AVR__
#    include <avr/interrupt.h>
#    include <avr/io.h>
#    include <avr/sleep.h>

static volatile uint16_t overflows;
ISR(TIMER1_OVF_vect) {
    overflows++;
}

static void start(void) {
    overflows = 0;
    TCNT1     = 0;
    TCCR1B    = 1;
}

static void stop(const char *what) {
    const uint16_t low   = TCNT1;
    const uint32_t ticks = ((uint32_t)overflows << 16) | low;
    TCCR1B               = 0;
    printf("time %s %lu us\n", what, (unsigned long)(ticks / (F_CPU / 1000000)));
}

static int put(char c, FILE *stream) {
    while (!(UCSR1A & (1 << UDRE1))) {
    }
    UDR1 = c;
    return 0;
}
static FILE out = FDEV_SETUP_STREAM(put, NULL, _FDEV_SETUP_WRITE);

// How much of the RAM that nothing else uses was ever touched
extern uint8_t __heap_start;
static void paint_stack(void) {
    for (uint8_t *p = &__heap_start; p < (uint8_t *)SP - 16; p++) {
        *p = 0xa5;
    }
}
static void print_stack(const char *what) {
    uint8_t *p = &__heap_start;
    while (*p == 0xa5) {
        p++;
    }
    printf("stack %s %u bytes\n", what, (unsigned)((uint8_t *)RAMEND - p));
}
#else
#    define start()
#    define stop(what)
#    define paint_stack()
#    define print_stack(what)
#endif

static void print(const char *what, const uint8_t *data, uint8_t length) {
    printf("%s ", what);
    while (length--) {
        printf("%02x", *data++);
    }
    printf("\n");
}

static uint8_t next(void) {
    static uint16_t x = 0xace1;
    for (uint8_t i = 0; i < 8; i++) {
        x = (x >> 1) ^ ((x & 1) ? 0xb400 : 0);
    }
    return x;
}

static void fill(uint8_t *data, uint8_t length) {
    while (length--) {
        *data++ = next();
    }
}

int main(void) {
#ifdef __AVR__
    UBRR1  = 0;
    UCSR1B = 1 << TXEN1;
    stdout = &out;
    TIMSK1 = 1 << TOIE1;
    sei();
#endif
    for (uint8_t i = 0; i < 12; i++) {
        uint8_t   key[16], nonce[12], report[24], digest[32], tag[HUD_TAG_SIZE], h[24];
        hud_gcm_t gcm;

        fill(key, sizeof(key));
        fill(nonce, sizeof(nonce));
        fill(report, sizeof(report));
        fill(h, sizeof(h));

        paint_stack();
        start();
        hud_hmac(key, "HUD-key1", report, 18, h, 24, digest);
        stop("hmac");
        print_stack("hmac");
        print("hmac", digest, sizeof(digest));

        hud_gcm_init(&gcm, digest);
        paint_stack();
        start();
        hud_gcm_seal(&gcm, nonce, report, 5, &report[5], 19, tag);
        stop("state");
        print_stack("state");
        print("state", report, sizeof(report));
        print("tag", tag, sizeof(tag));

        start();
        hud_gcm_seal(&gcm, nonce, report, 5, NULL, 0, tag);
        stop("ping");
        print("tag", tag, sizeof(tag));
    }
    printf("end\n");
#ifdef __AVR__
    cli();
    sleep_mode();
#endif
    return 0;
}
