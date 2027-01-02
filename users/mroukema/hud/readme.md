# Keymap HUD support

Reports the active layers, the pressed switches and the lock states to a HUD app, over raw HID.

* Nothing is sent until a paired HUD connects, and reporting stops 5 seconds after it goes away.
* Messages about layers, switches and locks are encrypted with a key that is new for each session.
* A HUD can only pair while you hold the pairing keys on the keyboard.
* `TD(HUD_ON_OFF)` stops all communication until you use it again or the keyboard restarts. While off, the keyboard sends nothing and ignores every message, so it can't be paired either.
* `TD(HUD_KEYS)` stops the reporting of pressed switches until you use it again or the keyboard restarts. Layers and locks are still reported.
* Both keys work on a tap followed by a hold, so that a stray press does nothing.

| File | Purpose |
| --- | --- |
| `hud.c` | Connects the protocol to QMK: matrix, layers, EEPROM, USB |
| `hud_protocol.c` | Pairing, sessions and messages |
| `hud_crypto.c` | AES-128-GCM and HMAC-SHA256 |
| `hud_client.js` | Reference for the app's side |
| `check.html` | A page to check a keyboard with, in Chrome or Edge |
| `test/` | Runs the firmware's protocol code against `hud_client.js` |

Run the tests with `node --test users/mroukema/hud/test/hud.test.js`. They need Node 22 and a C compiler. With `avr-gcc`, `avr-libc` and `simavr`, they also check the encryption on a simulated ATmega32U4.

## Use it in a keymap

1. Add `HUD_ENABLE = yes` to `rules.mk`.
2. Define `HUD_BOARD_VERSION_MAJOR`, `HUD_BOARD_VERSION_MINOR` and `HUD_PAIRING_KEYS` in `config.h`. Choose pairing keys that type nothing by themselves.
3. Define `HUD_BOARD_ID` in `config.h` as the `id` in the `keyboard.json` of the keyboard's drawings, such as `"chrumm-v2.1"`. It can have at most 19 characters. You can leave it out, but the app needs it to tell two keymaps for the same keyboard apart.
4. Put `TD(HUD_ON_OFF)` and `TD(HUD_KEYS)` on keys, if you want to turn the HUD off or use the layers-only mode. They need `TAP_DANCE_ENABLE = yes`.
5. Define `SERIAL_NUMBER_USE_HARDWARE_ID TRUE` in `config.h`, so that a browser remembers its permission after the keyboard is unplugged. On the RP2040 also define `SERIAL_NUMBER_LENGTH 16`, because the id of its flash chip is 8 bytes long. AVR processors need a fixed `SERIAL_NUMBER` instead.

The matrix can have up to 104 positions (rows times columns). The secret is one field of the EEPROM data in `user_data.h`, which other features can add fields to. It works on the RP2040, and on AVR processors with USB such as the ATmega32U4. Others need their own `hud_platform_can_send()` and `hud_platform_nonce()`.

On an ATmega32U4 it takes about 5 KB of flash and 200 bytes of RAM, so most keymaps must give something up: see `keyboards/skyline/keymaps/mroukema_skyline`. Each state takes it 4 ms, and a new session over 50 ms.

## Message format, version 1

Reports are 32 bytes each way, on the interface with usage page `0xFF60` and usage `0x61`. There is no report ID: use 0 in WebHID. Numbers are little endian, and unused bytes are 0.

### From the app

| Message | Bytes |
| --- | --- |
| HELLO | 0: `0x01`. 1: protocol version. 2–17: random nonce |
| PAIR | 0: `0x02`. 1: protocol version. 2–17: random secret, not all zero |
| PING | 0: `0x03`. 1–4: counter. 5–12: tag |

### From the keyboard

| Message | Bytes |
| --- | --- |
| HELLO_ACK | 0: `0x81`. 1: protocol version. 2: board major version. 3: board minor version. 4: rows. 5: columns. 6: flags. 7: 0. 8–23: random nonce. 24–31: proof |
| PAIR_ACK | 0: `0x82`. 1: protocol version. 2: 0 stored, 1 the pairing keys aren't held, 2 bad request |
| STATE | 0: `0x83`. 1–4: counter. 5–23: encrypted state. 24–31: tag |
| BOARD_ID | 0: `0x84`. 1–4: counter. 5–23: encrypted id, as text that is filled up with zeros. 24–31: tag |

HELLO_ACK flags: bit 0 means that a secret is stored, and bit 1 that the keyboard accepts a PAIR now. The nonce and proof are 0 if no secret is stored or the protocol versions differ.

The keyboard sends BOARD_ID once in each session, before the first STATE. Firmware without an id doesn't send it, and apps from before it ignore it. It shares its counter with STATE.

### Decrypted state (19 bytes)

| Byte | Meaning |
| --- | --- |
| 0 | Flags. Bit 0: layers-only mode, in which all switches read as released. Bit 1: the keyboard reports its locks, in bits 2–5. Bit 2: Caps Lock. Bit 3: Caps Word. Bit 4: Scroll Lock. Bit 5: Num Lock. A lock's bit is 1 while it is on |
| 1–4 | Active layers, one bit each |
| 5 | Default layer, as a number |
| 6–18 | Switches, one bit each, 1 when pressed. Switch `i = row * columns + column` is bit `i % 8` of byte `6 + i / 8` |

Switches are matrix positions, read after debouncing and before combos, tap dances and swap hands. The keymap's `LAYOUT` and `keyboard.json` say which key each position is. The active layers can leave out the default layer, so treat both as active.

Caps Lock, Scroll Lock and Num Lock are what the computer last told the keyboard, so they also follow another keyboard. Caps Word is QMK's own, and stays 0 in a keymap without `CAPS_WORD_ENABLE = yes`. Firmware from before the locks leaves bits 1–5 at 0, and apps from before them ignore these bits.

### Session

1. Send HELLO, at most once a second. Send it again if nothing comes back.
2. Check the protocol version, then the proof. `transcript` is HELLO bytes 0–17 followed by HELLO_ACK bytes 0–23.
    * `proof = HMAC-SHA256(secret, "HUD-ack1" + transcript)`, first 8 bytes. If it's wrong, pair again.
    * `session key = HMAC-SHA256(secret, "HUD-key1" + transcript)`, first 16 bytes.
3. Send PING. The keyboard answers each valid PING with a STATE, so this is also how to ask for the current state. The session starts with the first one.
4. Send PING every 1 to 2 seconds. After 5 seconds without one, the keyboard ends the session.
5. The keyboard also sends a STATE on every change. If USB is busy, changes are merged into the newest state.

If no STATE arrives for 4 seconds, start again with HELLO. A new session replaces the old one, so only one HUD works at a time.

### Encryption

AES-128-GCM with a 64 bit tag, which WebCrypto supports directly.

* Nonce, 12 bytes: byte 0 is 0 from the app and 1 from the keyboard, bytes 1–7 are 0, and bytes 8–11 are the message's counter bytes.
* Additional data: the first 5 bytes of the message.
* PING has no content, only a tag.
* Counters start at 1 and must increase, but can skip. Ignore a message with a counter that isn't higher than the last one.

### Pairing

1. Send HELLO once a second until flag bit 1 is set. That takes 3 seconds of holding the pairing keys with no other key down.
2. Send PAIR with 16 random bytes. This replaces any earlier secret.
3. After PAIR_ACK with status 0, store the secret and start a session.

## What this protects against

A program that listens to the raw HID interface sees no keys, layers or keycodes, and can't start a session or pair by itself.

It doesn't protect against:

* a normal keylogger, which reads typing from the operating system and never needed this interface
* a program that reads the secret, or the decrypted state, from the HUD app
* a program that listens at the moment you pair, because PAIR is not encrypted
* the timing of messages, which shows when a key changes unless layers-only mode is on

Never put a secret in the source. This repository and its firmware builds are public.
