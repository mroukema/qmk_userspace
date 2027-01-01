// Copyright 2026 @mroukema
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

// Reports layers and pressed switches to a keymap HUD over raw HID. See readme.md in this folder.
// Turn it on with HUD_ENABLE = yes in the keymap's rules.mk.

void hud_init(void);
void hud_task(void);
// Stops or resumes reporting pressed switches. Layers are always reported.
void hud_toggle_layers_only(void);
// Stops or resumes all communication with the HUD. It is on again after a restart.
void hud_toggle_off(void);
