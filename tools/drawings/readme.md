# Keymap drawings check

Checks that the keymap SVGs show what `keymap.c` says. It covers the Chrumm v2.1 and v2.2, the Skyline and the Explorer Pi: the drawing of each layer in [qmk-keymap-hud-hub](https://github.com/mroukema/qmk-keymap-hud-hub), and for the Chrumms also its copy in the all layers grid in [chrumm-keyboard-trackball](https://github.com/mroukema/chrumm-keyboard-trackball). GitHub runs it on every push (`.github/workflows/check_drawings.yaml`).

It checks two things:

- **The keycode.** `key-NN` in a drawing is a position in `LAYOUT()`, and its `data-kc` must be the keycode there. Names that QMK treats as the same, such as `KC_ENT` and `KC_ENTER`, count as equal.
- **The printed text.** It must be one of the approved labels for that keycode, which are in `chrumm_v2_1.json`, `chrumm_v2_2.json`, `skyline.json` and `explorer_pi.json`.

It doesn't cover combos, or what custom keycodes and tap dances do.

## When it fails

- **"keymap has X, drawing has Y"**: change `data-kc` and the text of that key in the layer's SVG in the hub, and in the grid if the board has one. Then run the check again from the Actions tab.
- **"the approved label is ..."**: fix the text in the drawing. If the new text is what you want, approve it.
- **"has no approved label yet"**: look at the text in the drawing, and approve it.

To approve the labels that the drawings have now, run this and commit the changed `chrumm_v2_1.json`. For the others, use `chrumm_v2_2`, `skyline` or `explorer_pi`:

```sh
python tools/drawings/check_drawings.py chrumm_v2_1 --firmware ../qmk_firmware --hub ../qmk-keymap-hud-hub --drawings ../chrumm-keyboard-trackball --approve
```

Leave out `--approve` to run the check itself. It needs the `mroukema-unified` branch of the firmware and the Python packages in its `requirements.txt`.

## Before each push

The pre-push hook runs the same check on your computer. Turn it on once in each clone, here, in chrumm-keyboard-trackball and in qmk-keymap-hud-hub:

```sh
git config core.hooksPath .githooks
```

- It compares the files as they are in your clones, also what you haven't committed. GitHub compares what you pushed here with `master` of chrumm-keyboard-trackball and `main` of qmk-keymap-hud-hub.
- If something doesn't match, it stops the push. `git push --no-verify` pushes anyway.
- If it can't find Python with QMK's packages, or one of the other clones, it says so and lets the push through.
- It expects the clones side by side. To use another folder, run `git config --global chrumm.firmware <folder>`. `chrumm.drawings`, `chrumm.hub` and `chrumm.userspace` work the same way.
