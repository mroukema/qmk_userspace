# Keymap drawings check

Checks that the keymap SVGs in [chrumm-keyboard-trackball](https://github.com/mroukema/chrumm-keyboard-trackball) show what `keymap.c` says. It covers v2.1: the drawing of each layer, and its copy in the all layers grid. GitHub runs it on every push (`.github/workflows/check_drawings.yaml`).

It checks two things:

- **The keycode.** `key-NN` in a drawing is a position in `LAYOUT()`, and its `data-kc` must be the keycode there. Names that QMK treats as the same, such as `KC_ENT` and `KC_ENTER`, count as equal.
- **The printed text.** It must be one of the approved labels for that keycode, which are in `chrumm_v2_1.json`.

It doesn't cover combos, or what custom keycodes and tap dances do.

## When it fails

- **"keymap has X, drawing has Y"**: change `data-kc` and the text of that key in the layer's SVG and in the grid, and copy the layer's SVG to `keyboards/chrumm-v2.1/` in qmk-keymap-hud. Then run the check again from the Actions tab.
- **"the approved label is ..."**: fix the text in the drawing. If the new text is what you want, approve it.
- **"has no approved label yet"**: look at the text in the drawing, and approve it.

To approve the labels that the drawings have now, run this and commit the changed `chrumm_v2_1.json`:

```sh
python tools/drawings/check_drawings.py chrumm_v2_1 --firmware ../qmk_firmware --drawings ../chrumm-keyboard-trackball --approve
```

Leave out `--approve` to run the check itself. It needs the `chrumm-trackball-unified` branch of the firmware and the Python packages in its `requirements.txt`.
