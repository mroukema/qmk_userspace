// Copyright 2026 @mroukema
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The computer's side of the HUD protocol: a reference for HUD apps, used by check.html and the tests.
// It knows nothing about WebHID. Give it a send function, pass it every report, and call tick() often.
(function (root) {
    'use strict';

    const PROTOCOL_VERSION = 1;
    const REPORT_SIZE = 32;
    const MSG = { HELLO: 0x01, PAIR: 0x02, PING: 0x03, HELLO_ACK: 0x81, PAIR_ACK: 0x82, STATE: 0x83, BOARD_ID: 0x84 };
    const PING_INTERVAL_MS = 1500;
    const HELLO_INTERVAL_MS = 1000;
    const SILENCE_LIMIT_MS = 4000;

    // By their bit in the flags of a state.
    const HAS_LOCKS = 1 << 1;
    const LOCKS = { capsLock: 1 << 2, capsWord: 1 << 3, scrollLock: 1 << 4, numLock: 1 << 5 };

    const subtle = root.crypto.subtle;
    const concat = (...parts) => Uint8Array.from(parts.flatMap((part) => [...part]));
    const label = (text) => new TextEncoder().encode(text);

    async function hmac(secret, name, transcript) {
        const key = await subtle.importKey('raw', secret, { name: 'HMAC', hash: 'SHA-256' }, false, ['sign']);
        return new Uint8Array(await subtle.sign('HMAC', key, concat(label(name), transcript)));
    }

    function gcm(fromKeyboard, header) {
        const iv = new Uint8Array(12);
        iv[0] = fromKeyboard ? 1 : 0;
        iv.set(header.subarray(1, 5), 8);
        return { name: 'AES-GCM', iv, additionalData: header, tagLength: 64 };
    }

    function decodeState(plain, board) {
        const view = new DataView(plain.buffer, plain.byteOffset);
        const layerMask = view.getUint32(1, true);
        const switches = [];
        for (let i = 0; i < board.rows * board.cols; i++) {
            if (plain[6 + (i >> 3)] & (1 << (i & 7))) {
                switches.push({ row: Math.floor(i / board.cols), col: i % board.cols });
            }
        }
        return {
            layersOnly: (plain[0] & 1) !== 0,
            layers: Array.from({ length: 32 }, (_, i) => i).filter((i) => (layerMask >>> i) & 1),
            defaultLayer: plain[5],
            switches,
            // The names of those that are on, or null if the firmware is too old to tell.
            locks: plain[0] & HAS_LOCKS ? Object.keys(LOCKS).filter((name) => plain[0] & LOCKS[name]) : null,
        };
    }

    class HudClient {
        // send(Uint8Array of 32 bytes), secret (16 bytes or null),
        // onStatus('searching' | 'needs-pairing' | 'connected' | 'wrong-version', board),
        // onState(state, board), onSecret(secret): store it, it is needed next time.
        constructor({ send, secret = null, onStatus = () => {}, onState = () => {}, onSecret = () => {} }) {
            Object.assign(this, { send, secret, onStatus, onState, onSecret });
            this.pairing = false;
            this.session = null;
            this.hello = null;
            this.newSecret = null;
            this.lastHello = -Infinity;
            this.now = 0;
            this.work = Promise.resolve();
        }

        // Reports must be handled in order, and WebCrypto is asynchronous.
        enqueue(job) {
            this.work = this.work.then(job).catch((error) => console.error('HUD:', error));
            return this.work;
        }

        // Accept a new secret as soon as the pairing keys are held on the keyboard.
        startPairing() {
            this.pairing = true;
            this.session = null;
            this.lastHello = -Infinity;
        }

        tick(now) {
            return this.enqueue(async () => {
                this.now = now;
                if (this.session && now - this.session.lastHeard > SILENCE_LIMIT_MS) {
                    this.session = null;
                    this.onStatus('searching', null);
                }
                if (this.session) {
                    if (now - this.session.lastPing >= PING_INTERVAL_MS) await this.ping();
                } else if (now - this.lastHello >= HELLO_INTERVAL_MS) {
                    await this.sayHello();
                }
            });
        }

        receive(bytes) {
            const report = Uint8Array.from(bytes);
            return this.enqueue(async () => {
                if (report.length !== REPORT_SIZE) return;
                if (report[0] === MSG.HELLO_ACK) await this.receiveHelloAck(report);
                if (report[0] === MSG.PAIR_ACK) await this.receivePairAck(report);
                if (report[0] === MSG.STATE || report[0] === MSG.BOARD_ID) await this.receiveSealed(report);
            });
        }

        async transmit(...bytes) {
            const report = new Uint8Array(REPORT_SIZE);
            report.set(bytes);
            await this.send(report);
            return report;
        }

        async sayHello() {
            this.lastHello = this.now;
            const nonce = root.crypto.getRandomValues(new Uint8Array(16));
            this.hello = Uint8Array.from([MSG.HELLO, PROTOCOL_VERSION, ...nonce]);
            await this.transmit(...this.hello);
        }

        async receiveHelloAck(report) {
            if (!this.hello || this.session) return;
            const board = { major: report[2], minor: report[3], rows: report[4], cols: report[5] };
            if (report[1] !== PROTOCOL_VERSION) {
                this.onStatus('wrong-version', board);
                return;
            }
            const paired = (report[6] & 1) !== 0;
            const pairingOpen = (report[6] & 2) !== 0;
            if (this.pairing) {
                if (pairingOpen) {
                    this.newSecret = root.crypto.getRandomValues(new Uint8Array(16));
                    await this.transmit(MSG.PAIR, PROTOCOL_VERSION, ...this.newSecret);
                }
                return;
            }
            const transcript = concat(this.hello, report.subarray(0, 24));
            const proof = this.secret && paired ? await hmac(this.secret, 'HUD-ack1', transcript) : null;
            if (!proof || proof.subarray(0, 8).some((byte, i) => byte !== report[24 + i])) {
                this.onStatus('needs-pairing', board);
                return;
            }
            const raw = (await hmac(this.secret, 'HUD-key1', transcript)).subarray(0, 16);
            const key = await subtle.importKey('raw', raw, 'AES-GCM', false, ['encrypt', 'decrypt']);
            this.hello = null;
            this.session = { key, board, sent: 0, received: 0, lastHeard: this.now, lastPing: -Infinity, live: false };
            await this.ping();
        }

        async receivePairAck(report) {
            if (!this.newSecret || report[2] !== 0) return;
            this.secret = this.newSecret;
            this.newSecret = null;
            this.pairing = false;
            this.onSecret(this.secret);
            await this.sayHello();
        }

        async ping() {
            const { session } = this;
            session.lastPing = this.now;
            const header = new Uint8Array(5);
            header[0] = MSG.PING;
            new DataView(header.buffer).setUint32(1, ++session.sent, true);
            const tag = await subtle.encrypt(gcm(false, header), session.key, new Uint8Array(0));
            await this.transmit(...header, ...new Uint8Array(tag));
        }

        async receiveSealed(report) {
            const { session } = this;
            if (!session) return;
            const counter = new DataView(report.buffer).getUint32(1, true);
            if (counter <= session.received) return;
            let plain;
            try {
                plain = await subtle.decrypt(gcm(true, report.subarray(0, 5)), session.key, report.subarray(5));
            } catch {
                return; // left over from an earlier session, or meant for another HUD
            }
            session.received = counter;
            session.lastHeard = this.now;
            if (report[0] === MSG.BOARD_ID) {
                // It comes before the first state. Older firmware doesn't send it.
                session.board = { ...session.board, id: new TextDecoder().decode(plain).replace(/\0+$/, '') };
                return;
            }
            if (!session.live) {
                session.live = true;
                this.onStatus('connected', session.board);
            }
            this.onState(decodeState(new Uint8Array(plain), session.board), session.board);
        }
    }

    root.HudClient = HudClient;
})(globalThis);
