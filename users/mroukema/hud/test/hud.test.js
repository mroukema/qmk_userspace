// Copyright 2026 @mroukema
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Runs the firmware's protocol code against hud_client.js, which uses WebCrypto. Run: node --test users/mroukema/hud/test/hud.test.js
'use strict';
const assert = require('node:assert/strict');
const { execFileSync, spawn, spawnSync } = require('node:child_process');
const { mkdtempSync } = require('node:fs');
const { tmpdir } = require('node:os');
const path = require('node:path');
const readline = require('node:readline');
const { test, before } = require('node:test');
require('../hud_client.js');

const hud = path.join(__dirname, '..');
const binary = path.join(mkdtempSync(path.join(tmpdir(), 'hud-')), 'harness');
const hex = (bytes) => Buffer.from(bytes).toString('hex');

before(() => {
    const sources = ['test/harness.c', 'hud_protocol.c', 'hud_crypto.c'].map((file) => path.join(hud, file));
    execFileSync('cc', ['-std=gnu11', '-Wall', '-Wextra', '-Werror', '-g', '-fsanitize=address,undefined', '-o', binary, ...sources]);
});

class Rig {
    constructor(t) {
        this.process = spawn(binary, { stdio: ['pipe', 'pipe', 'inherit'] });
        t.after(() => this.process.kill());
        this.lines = readline.createInterface({ input: this.process.stdout })[Symbol.asyncIterator]();
        this.now = 0;
        this.reports = []; // everything the keyboard sent
        this.requests = []; // everything the client sent
        this.states = [];
        this.statuses = [];
        this.client = this.makeClient(null);
    }

    makeClient(secret) {
        return new HudClient({
            secret,
            send: async (report) => { this.requests.push(report); this.outbox.push(report); },
            onSecret: (value) => { this.secret = value; },
            onStatus: (status, board) => { this.statuses.push(status); this.board = board ?? this.board; },
            onState: (state, board) => { this.states.push(state); this.stateBoard = board; },
        });
    }

    outbox = [];

    async raw(command) {
        this.process.stdin.write(command + '\n');
        const sent = [];
        for (;;) {
            const { value, done } = await this.lines.next();
            assert.ok(!done, 'the harness stopped');
            if (value === '.') break;
            sent.push(Buffer.from(value.slice(2), 'hex'));
        }
        this.reports.push(...sent);
        return sent;
    }

    // Run a command and let both sides answer each other until they are quiet.
    async run(command) {
        let sent = await this.raw(command);
        for (;;) {
            for (const report of sent) await this.client.receive(report);
            if (!this.outbox.length) return;
            sent = [];
            for (const report of this.outbox.splice(0)) sent.push(...(await this.raw('R ' + hex(report))));
        }
    }

    async wait(ms) {
        for (let passed = 0; passed < ms; passed += 250) {
            this.now += 250;
            await this.client.tick(this.now);
            await this.run('T 250');
        }
    }

    async pair() {
        this.client.startPairing();
        await this.run('H 1');
        await this.wait(5000);
        await this.run('H 0');
        assert.equal(this.statuses.at(-1), 'connected');
    }
}

test('stays silent without a HUD', async (t) => {
    const rig = new Rig(t);
    for (const command of ['K 0 0', 'L 6 1', 'T 1000', 'K 0 0', 'H 1', 'T 9000', 'H 0']) await rig.raw(command);
    assert.equal(rig.reports.length, 0);
});

test('an unpaired keyboard gives its version and nothing else', async (t) => {
    const rig = new Rig(t);
    await rig.wait(3000);
    await rig.run('K 2 3');
    assert.equal(rig.statuses.at(-1), 'needs-pairing');
    assert.deepEqual(rig.board, { major: 2, minor: 1, rows: 6, cols: 13 });
    assert.ok(rig.reports.every((report) => report[0] === 0x81));
});

test('pairs only after the keys are held for 3 seconds', async (t) => {
    const rig = new Rig(t);
    const pair = '0201' + '11'.repeat(16) + '00'.repeat(14);
    assert.equal((await rig.raw('R ' + pair))[0][2], 1);
    await rig.raw('H 1');
    await rig.raw('T 2999');
    assert.equal((await rig.raw('R ' + pair))[0][2], 1);
    await rig.raw('T 1');
    assert.equal((await rig.raw('R ' + '0201' + '00'.repeat(30)))[0][2], 2);
    assert.equal((await rig.raw('R ' + pair))[0][2], 0);
    assert.equal((await rig.raw('R ' + pair))[0][2], 1, 'one pairing for each hold');
    await rig.raw('H 0');
    await rig.raw('T 5000');
    assert.equal((await rig.raw('R ' + pair))[0][2], 1);
});

test('reports layers, the default layer and every switch', async (t) => {
    const rig = new Rig(t);
    await rig.pair();
    assert.deepEqual(rig.states.at(-1), { layersOnly: false, layers: [1], defaultLayer: 1, switches: [], locks: null });
    await rig.run('L 2147483683 5');
    assert.deepEqual(rig.states.at(-1).layers, [0, 1, 5, 31]);
    assert.equal(rig.states.at(-1).defaultLayer, 5);
    for (let row = 0; row < 6; row++) {
        for (let col = 0; col < 13; col++) {
            await rig.run(`K ${row} ${col}`);
            assert.deepEqual(rig.states.at(-1).switches, [{ row, col }]);
            await rig.run(`K ${row} ${col}`);
        }
    }
    const count = rig.reports.length;
    await rig.run('T 0');
    assert.equal(rig.reports.length, count, 'nothing is sent when nothing changes');
});

test('tells its id before the first state of each session, encrypted', async (t) => {
    const rig = new Rig(t);
    for (const id of ['chrumm-v2.1', 'nineteen-characters']) {
        await rig.raw(`I ${id}`);
        await rig.pair();
        const types = rig.reports.map((report) => report[0]);
        assert.equal(types.indexOf(0x84), types.indexOf(0x83) - 1);
        assert.equal(types.filter((type) => type === 0x84).length, 1);
        assert.ok(rig.reports.every((report) => !report.includes(id.slice(0, 6))));
        assert.deepEqual(rig.stateBoard, { major: 2, minor: 1, rows: 6, cols: 13, id });
        await rig.raw('T 6000');
        rig.client = rig.makeClient(null);
        rig.reports.length = 0;
    }
});

test('a full queue delays the id too, and it still comes first', async (t) => {
    const rig = new Rig(t);
    await rig.raw('I chrumm-v2.1');
    await rig.pair();
    await rig.raw('T 6000');
    rig.client = rig.makeClient(rig.secret);
    await rig.client.tick(rig.now += 1000);
    const [ack] = await rig.raw('R ' + hex(rig.outbox.shift()));
    await rig.client.receive(ack);
    await rig.raw('Q 1');
    assert.equal((await rig.raw('R ' + hex(rig.outbox.shift()))).length, 0);
    assert.deepEqual((await rig.raw('Q 0')).map((report) => report[0]), [0x84, 0x83]);
});

test('reports the locks, also in layers-only mode, and tells none apart from unknown', async (t) => {
    const rig = new Rig(t);
    await rig.pair();
    const locks = async (command) => { await rig.run(command); return rig.states.at(-1).locks; };
    assert.deepEqual(await locks('F 2'), []);
    assert.deepEqual(await locks('F 6'), ['capsLock']);
    assert.deepEqual(await locks('F 10'), ['capsWord']);
    assert.deepEqual(await locks('F 18'), ['scrollLock']);
    assert.deepEqual(await locks('F 34'), ['numLock']);
    await rig.run('O');
    assert.deepEqual(await locks('F 62'), ['capsLock', 'capsWord', 'scrollLock', 'numLock']);
    assert.equal(rig.states.at(-1).layersOnly, true);
    assert.equal(await locks('F 0'), null);
});

test('pressed switches and layers are not readable, and equal states look different', async (t) => {
    const rig = new Rig(t);
    await rig.pair();
    const seen = new Set();
    for (let i = 0; i < 50; i++) {
        await rig.run('K 0 0');
        assert.equal(rig.reports.at(-1)[0], 0x83);
        seen.add(hex(rig.reports.at(-1).subarray(5)));
    }
    assert.equal(seen.size, 50);
});

test('stops when the HUD stops checking in, and resumes with the stored secret', async (t) => {
    const rig = new Rig(t);
    await rig.pair();
    await rig.wait(20000);
    assert.equal(rig.statuses.at(-1), 'connected');
    await rig.raw('T 5000');
    const count = rig.reports.length;
    await rig.raw('K 1 1');
    assert.equal(rig.reports.length, count);
    await rig.raw('B');
    rig.client = rig.makeClient(rig.secret);
    await rig.wait(1000);
    assert.equal(rig.statuses.at(-1), 'connected');
    assert.deepEqual(rig.states.at(-1).switches, [{ row: 1, col: 1 }]);
});

test('a HUD with another secret gets nothing', async (t) => {
    const rig = new Rig(t);
    await rig.pair();
    await rig.raw('T 6000');
    const count = rig.reports.length;
    rig.client = rig.makeClient(new Uint8Array(16).fill(7));
    await rig.wait(3000);
    await rig.run('K 0 1');
    assert.equal(rig.statuses.at(-1), 'needs-pairing');
    assert.ok(rig.reports.slice(count).every((report) => report[0] === 0x81));
});

test('a recorded session cannot be replayed', async (t) => {
    const rig = new Rig(t);
    await rig.pair();
    await rig.wait(5000);
    const recorded = rig.requests.filter((report) => report[0] !== 0x02);
    const count = rig.reports.length;
    await rig.raw('R ' + hex(recorded.at(-1)));
    assert.equal(rig.reports.length, count, 'an old ping is ignored in the same session');
    await rig.raw('T 6000');
    for (const report of recorded) {
        await rig.raw('R ' + hex(report));
        await rig.raw('T 100');
    }
    await rig.raw('K 0 2');
    assert.ok(rig.reports.slice(count).every((report) => report[0] === 0x81));
});

test('a hello from another program does not end the session', async (t) => {
    const rig = new Rig(t);
    await rig.pair();
    await rig.raw('R 0101' + '22'.repeat(16) + '00'.repeat(14));
    await rig.run('K 3 3');
    assert.deepEqual(rig.states.at(-1).switches, [{ row: 3, col: 3 }]);
});

test('changed messages are rejected on both sides', async (t) => {
    const rig = new Rig(t);
    await rig.pair();
    const [report] = await rig.raw('K 0 3');
    const count = rig.states.length;
    for (const byte of [1, 5, 20, 31]) {
        const bad = Buffer.from(report);
        bad[byte] ^= 0x80;
        await rig.client.receive(bad);
    }
    assert.equal(rig.states.length, count);
    await rig.client.receive(report);
    await rig.client.receive(report);
    assert.equal(rig.states.length, count + 1, 'a repeated state is ignored');

    const ping = Buffer.from(rig.requests.findLast((request) => request[0] === 0x03));
    ping[1] += 1;
    assert.equal((await rig.raw('R ' + hex(ping))).length, 0);
});

test('layers-only mode hides switches, including when they are pressed', async (t) => {
    const rig = new Rig(t);
    await rig.pair();
    await rig.run('K 0 4');
    await rig.run('O');
    assert.deepEqual(rig.states.at(-1), { layersOnly: true, layers: [1], defaultLayer: 1, switches: [], locks: null });
    const count = rig.reports.length;
    await rig.raw('K 0 5');
    assert.equal(rig.reports.length, count, 'even the timing of keypresses is hidden');
    await rig.run('L 10 1');
    assert.deepEqual(rig.states.at(-1).layers, [1, 3]);
    await rig.run('O');
    assert.equal(rig.states.at(-1).switches.length, 2);
});

test('sends nothing while turned off, and the HUD comes back by itself', async (t) => {
    const rig = new Rig(t);
    await rig.pair();
    await rig.run('X');
    const count = rig.reports.length;
    await rig.run('K 0 4');
    await rig.run('L 10 1');
    await rig.run('H 1');
    await rig.wait(6000);
    await rig.raw('R 0201' + '11'.repeat(16) + '00'.repeat(14));
    await rig.run('H 0');
    assert.equal(rig.reports.length, count, 'no state, no answer to a hello, and no pairing');
    assert.equal(rig.statuses.at(-1), 'searching');
    await rig.run('X');
    await rig.wait(2000);
    assert.equal(rig.statuses.at(-1), 'connected');
    assert.deepEqual(rig.states.at(-1), { layersOnly: false, layers: [1, 3], defaultLayer: 1, switches: [{ row: 0, col: 4 }], locks: null });
});

test('a full queue delays the newest state instead of losing it', async (t) => {
    const rig = new Rig(t);
    await rig.pair();
    await rig.raw('Q 1');
    assert.equal((await rig.raw('K 5 0')).length, 0);
    assert.equal((await rig.raw('K 5 1')).length, 0);
    await rig.run('Q 0');
    assert.equal(rig.states.at(-1).switches.length, 2);
});

test('the ATmega32U4 makes the same of the encryption, with its own assembly', async (t) => {
    const sources = ['test/vectors.c', 'hud_crypto.c'].map((file) => path.join(hud, file));
    const out = mkdtempSync(path.join(tmpdir(), 'hud-avr-'));
    const host = path.join(out, 'host');
    const avr = path.join(out, 'avr.elf');
    if ([['avr-gcc', '--version'], ['simavr', '--help']].some(([tool, flag]) => spawnSync(tool, [flag]).error)) {
        return t.skip('needs avr-gcc, avr-libc and simavr');
    }
    execFileSync('avr-gcc', ['-mmcu=atmega32u4', '-DF_CPU=16000000UL', '-Os', '-std=gnu11', '-mcall-prologues', '-Wall', '-Werror', '-o', avr, ...sources]);
    execFileSync('cc', ['-std=gnu11', '-Wall', '-Wextra', '-Werror', '-o', host, ...sources]);
    const expected = execFileSync(host, { encoding: 'utf8' }).trim().split('\n');
    const lines = spawnSync('simavr', ['-m', 'atmega32u4', '-f', '16000000', avr], { encoding: 'utf8', timeout: 60000 });
    // The simulator puts colors around a line, and a dot after it.
    const text = (lines.stdout + lines.stderr).replace(/\x1b\[[0-9;]*m/g, '').split('\n').map((line) => line.replace(/\.$/, ''));
    assert.deepEqual(text.filter((line) => /^(hmac|state|tag|end)/.test(line)), expected);
    t.diagnostic([...new Set(text.filter((line) => /^(time|stack)/.test(line)))].slice(0, 5).join(', '));
});
