// Copyright 2026 @mroukema
// SPDX-License-Identifier: GPL-2.0-or-later

#include "hud_protocol.h"

#include <string.h>

#include "hud_crypto.h"

#define HEADER_SIZE 5 // message type and counter
#define TRANSCRIPT_HELLO_SIZE 18
#define TRANSCRIPT_ACK_SIZE 24

#define CONTENT_SIZE (HUD_REPORT_SIZE - HEADER_SIZE - HUD_TAG_SIZE)

_Static_assert(sizeof(hud_state_t) == CONTENT_SIZE, "STATE must fill a report");
_Static_assert(HUD_BOARD_ID_SIZE == CONTENT_SIZE, "BOARD_ID must fill a report");

typedef struct {
    bool      open;
    hud_gcm_t gcm;
    uint32_t  sent;
    uint32_t  received;
    uint32_t  last_heard;
} session_t;

static hud_board_t board;
static uint8_t     secret[HUD_SECRET_SIZE];
static bool        paired;

// A handshake only takes over from the active session once the HUD proves that it holds the secret.
static session_t active;
static session_t pending;

static uint8_t  hello[HUD_REPORT_SIZE];
static bool     hello_waiting;
static uint32_t last_hello;

static bool     pairing_keys_down;
static bool     pairing_used;
static uint32_t pairing_since;

static hud_state_t last_state;
static bool        state_due;
static bool        id_due;
static bool        layers_only;
static bool        turned_off;

static bool all_zero(const uint8_t *data, uint8_t length) {
    static const uint8_t zero[HUD_REPORT_SIZE] = {0};
    return hud_equal(data, zero, length);
}

static bool pairing_open(void) {
    return pairing_keys_down && !pairing_used && hud_platform_now_ms() - pairing_since >= HUD_PAIRING_HOLD_MS;
}

static void close_session(session_t *session) {
    memset(session, 0, sizeof(*session));
}

static void make_nonce(uint8_t nonce[12], bool from_keyboard, const uint8_t counter[4]) {
    memset(nonce, 0, 12);
    nonce[0] = from_keyboard;
    memcpy(&nonce[8], counter, 4);
}

static uint32_t load_le32(const uint8_t *p) {
    return p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void store_le32(uint8_t *p, uint32_t v) {
    p[0] = v;
    p[1] = v >> 8;
    p[2] = v >> 16;
    p[3] = v >> 24;
}

static void answer_hello(void) {
    uint8_t ack[HUD_REPORT_SIZE] = {0};
    uint8_t digest[32];

    ack[0] = HUD_MSG_HELLO_ACK;
    ack[1] = HUD_PROTOCOL_VERSION;
    ack[2] = board.version_major;
    ack[3] = board.version_minor;
    ack[4] = board.rows;
    ack[5] = board.cols;
    ack[6] = (paired ? HUD_ACK_PAIRED : 0) | (pairing_open() ? HUD_ACK_PAIRING_OPEN : 0);

    if (paired && hello[1] == HUD_PROTOCOL_VERSION) {
        hud_platform_random(&ack[8]);
        hud_hmac(secret, "HUD-ack1", hello, TRANSCRIPT_HELLO_SIZE, ack, TRANSCRIPT_ACK_SIZE, digest);
        memcpy(&ack[24], digest, 8);

        close_session(&pending);
        hud_hmac(secret, "HUD-key1", hello, TRANSCRIPT_HELLO_SIZE, ack, TRANSCRIPT_ACK_SIZE, digest);
        hud_gcm_init(&pending.gcm, digest);
        pending.open       = true;
        pending.last_heard = hud_platform_now_ms();
        memset(digest, 0, sizeof(digest));
    }
    hud_platform_send(ack);
}

static void receive_pair(const uint8_t *report) {
    uint8_t ack[HUD_REPORT_SIZE] = {HUD_MSG_PAIR_ACK, HUD_PROTOCOL_VERSION};

    if (report[1] != HUD_PROTOCOL_VERSION || all_zero(&report[2], HUD_SECRET_SIZE)) {
        ack[2] = HUD_PAIR_BAD_REQUEST;
    } else if (!pairing_open()) {
        ack[2] = HUD_PAIR_NOT_OPEN;
    } else {
        memcpy(secret, &report[2], HUD_SECRET_SIZE);
        hud_platform_save_secret(secret);
        paired       = true;
        pairing_used = true;
        close_session(&active);
        close_session(&pending);
        ack[2] = HUD_PAIR_STORED;
    }
    if (hud_platform_can_send()) {
        hud_platform_send(ack);
    }
}

static bool ping_is_valid(session_t *session, const uint8_t *report) {
    uint32_t counter = load_le32(&report[1]);
    uint8_t  nonce[12];
    uint8_t  tag[HUD_TAG_SIZE];

    if (!session->open || counter <= session->received) {
        return false;
    }
    make_nonce(nonce, false, &report[1]);
    hud_gcm_seal(&session->gcm, nonce, report, HEADER_SIZE, NULL, 0, tag);
    if (!hud_equal(tag, &report[HEADER_SIZE], HUD_TAG_SIZE)) {
        return false;
    }
    session->received   = counter;
    session->last_heard = hud_platform_now_ms();
    return true;
}

static void receive_ping(const uint8_t *report) {
    if (ping_is_valid(&pending, report)) {
        active = pending;
        id_due = !all_zero((const uint8_t *)board.id, HUD_BOARD_ID_SIZE);
        close_session(&pending);
    } else if (!ping_is_valid(&active, report)) {
        return;
    }
    state_due = true;
}

static bool send_sealed(uint8_t type, const void *content) {
    uint8_t report[HUD_REPORT_SIZE];
    uint8_t nonce[12];

    if (active.sent == UINT32_MAX) {
        // Never reuse a counter with the same key. The HUD starts a new session.
        close_session(&active);
        return false;
    }
    report[0] = type;
    store_le32(&report[1], ++active.sent);
    memcpy(&report[HEADER_SIZE], content, CONTENT_SIZE);
    make_nonce(nonce, true, &report[1]);
    hud_gcm_seal(&active.gcm, nonce, report, HEADER_SIZE, &report[HEADER_SIZE], CONTENT_SIZE, &report[HEADER_SIZE + CONTENT_SIZE]);
    hud_platform_send(report);
    return true;
}

static void send_state(const hud_state_t *state) {
    if (send_sealed(HUD_MSG_STATE, state)) {
        last_state = *state;
        state_due  = false;
    }
}

void hud_protocol_init(const hud_board_t *b) {
    board = *b;
    hud_platform_load_secret(secret);
    paired = !all_zero(secret, HUD_SECRET_SIZE);
}

void hud_protocol_receive(const uint8_t report[HUD_REPORT_SIZE]) {
    if (turned_off) {
        return;
    }
    switch (report[0]) {
        case HUD_MSG_HELLO:
            memcpy(hello, report, HUD_REPORT_SIZE);
            hello_waiting = true;
            break;
        case HUD_MSG_PAIR:
            receive_pair(report);
            break;
        case HUD_MSG_PING:
            receive_ping(report);
            break;
    }
}

void hud_protocol_task(void) {
    if (turned_off) {
        return;
    }
    const uint32_t now = hud_platform_now_ms();

    if (!hud_platform_pairing_keys_held()) {
        pairing_keys_down = false;
        pairing_used      = false;
    } else if (!pairing_keys_down) {
        pairing_keys_down = true;
        pairing_since     = now;
    }

    if (pending.open && now - pending.last_heard >= HUD_SESSION_TIMEOUT_MS) {
        close_session(&pending);
    }
    if (active.open && now - active.last_heard >= HUD_SESSION_TIMEOUT_MS) {
        close_session(&active);
    }

    if (hello_waiting && now - last_hello >= HUD_HELLO_INTERVAL_MS && hud_platform_can_send()) {
        hello_waiting = false;
        last_hello    = now;
        answer_hello();
    }

    // First, so that the HUD knows which board a state is of.
    if (active.open && id_due && hud_platform_can_send()) {
        id_due = !send_sealed(HUD_MSG_BOARD_ID, board.id);
    }
    if (active.open && !id_due) {
        hud_state_t state = {0};
        hud_platform_read_state(&state);
        if (layers_only) {
            state.flags |= HUD_STATE_LAYERS_ONLY;
            memset(state.switches, 0, sizeof(state.switches));
        }
        // While the queue is full the change stays due, and the newest state is sent later.
        if ((state_due || memcmp(&state, &last_state, sizeof(state)) != 0) && hud_platform_can_send()) {
            send_state(&state);
        }
    }
}

void hud_protocol_toggle_layers_only(void) {
    layers_only = !layers_only;
}

void hud_protocol_toggle_off(void) {
    turned_off = !turned_off;
    // Start clean: the HUD needs a new session, and the pairing keys must be held again from the start.
    close_session(&active);
    close_session(&pending);
    hello_waiting     = false;
    pairing_keys_down = false;
}
