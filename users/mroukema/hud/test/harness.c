// Copyright 2026 @mroukema
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Runs the firmware's protocol code on a computer. Reads one command per line, and prints "S <hex>" for
// each report the keyboard would send, then "." when the command is done.
#include <stdio.h>
#include <string.h>

#include "../hud_protocol.h"

static uint32_t    now;
static bool        queue_full;
static bool        pairing_keys;
static hud_state_t state = {.layers = {2}, .default_layer = 1};
static uint8_t     eeprom[HUD_SECRET_SIZE];

uint32_t hud_platform_now_ms(void) {
    return now;
}
bool hud_platform_can_send(void) {
    return !queue_full;
}
void hud_platform_send(uint8_t report[HUD_REPORT_SIZE]) {
    printf("S ");
    for (int i = 0; i < HUD_REPORT_SIZE; i++) {
        printf("%02x", report[i]);
    }
    printf("\n");
}
void hud_platform_random(uint8_t out[16]) {
    FILE *f = fopen("/dev/urandom", "rb");
    if (!f || fread(out, 1, 16, f) != 16) {
        memset(out, 0, 16);
    }
    if (f) {
        fclose(f);
    }
}
void hud_platform_load_secret(uint8_t secret[HUD_SECRET_SIZE]) {
    memcpy(secret, eeprom, HUD_SECRET_SIZE);
}
void hud_platform_save_secret(const uint8_t secret[HUD_SECRET_SIZE]) {
    memcpy(eeprom, secret, HUD_SECRET_SIZE);
}
void hud_platform_read_state(hud_state_t *out) {
    *out = state;
}
bool hud_platform_pairing_keys_held(void) {
    return pairing_keys;
}

int main(void) {
    hud_board_t       board = {2, 1, 6, 13, ""};
    char              line[128];
    hud_protocol_init(&board);
    while (fgets(line, sizeof(line), stdin)) {
        unsigned a = 0, b = 0;
        char     command = line[0];
        sscanf(line + 1, "%u %u", &a, &b);
        if (command == 'R') { // receive a report, in hex
            uint8_t report[HUD_REPORT_SIZE];
            for (int i = 0; i < HUD_REPORT_SIZE; i++) {
                sscanf(line + 2 + i * 2, "%2hhx", &report[i]);
            }
            hud_protocol_receive(report);
        } else if (command == 'T') { // let time pass
            now += a;
        } else if (command == 'K') { // toggle a switch: row, column
            state.switches[(a * 13 + b) / 8] ^= 1 << ((a * 13 + b) % 8);
        } else if (command == 'L') { // set the layer mask and the default layer
            for (int i = 0; i < 4; i++) {
                state.layers[i] = a >> (8 * i);
            }
            state.default_layer = b;
        } else if (command == 'F') { // set the state's flags, such as the locks
            state.flags = a;
        } else if (command == 'H') { // hold or release the pairing keys
            pairing_keys = a;
        } else if (command == 'Q') { // make the USB queue full or not
            queue_full = a;
        } else if (command == 'O') { // press the layers-only key
            hud_protocol_toggle_layers_only();
        } else if (command == 'X') { // press the HUD on/off key
            hud_protocol_toggle_off();
        } else if (command == 'I') { // restart as a board with this id
            memset(board.id, 0, sizeof(board.id));
            memcpy(board.id, line + 2, strcspn(line + 2, "\n"));
            hud_protocol_init(&board);
        } else if (command == 'B') { // restart with the same stored secret
            hud_protocol_init(&board);
        }
        hud_protocol_task();
        printf(".\n");
        fflush(stdout);
    }
    return 0;
}
