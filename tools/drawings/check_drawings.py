#!/usr/bin/env python3
"""Check that a board's keymap drawings (SVGs) show what its keymap.c says. See readme.md."""
import argparse
import json
import os
import re
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

SVG = '{http://www.w3.org/2000/svg}'
KEY_ID = re.compile(r'(?:.+-)?key-(\d+)')  # the grid of v2.2 has the layer in front, as in layer-mouse-key-07


class Aliases:
    """Knows which names QMK gives the same keycode, such as KC_ENT and KC_ENTER."""

    def __init__(self, names):
        self.names = names

    def canonical(self, keycode):
        keycode = re.sub(r'\w+', lambda name: self.names.get(name[0], name[0]), re.sub(r'\s+', '', keycode))
        return self.names.get(keycode, keycode)


def load_qmk(firmware):
    """Use QMK's own keymap parser, the one behind `qmk c2json`, and its list of keycodes.

    The c2json command itself drops the names of the layers, so this calls the parser under it.
    """
    os.environ['ORIG_CWD'] = os.getcwd()
    os.chdir(firmware)  # QMK looks for its data in the current folder
    sys.path.insert(0, str(firmware / 'lib/python'))
    from qmk.keycodes import load_spec
    from qmk.keymap import parse_keymap_c

    names = {}
    for spec in load_spec('latest')['keycodes'].values():
        names.update({alias: spec['key'] for alias in spec.get('aliases', [])})
    for keycode, spec in load_spec('latest', 'us')['aliases'].items():
        names.update({alias: spec['key'] for alias in [keycode, *spec.get('aliases', [])]})
    aliases = Aliases(names)
    # S(KC_1) is looked up after the names inside it have been replaced
    names.update({aliases.canonical(name): key for name, key in list(names.items()) if '(' in name})
    return parse_keymap_c, aliases


def read_keys(element):
    """Position -> (keycode, printed text) of every key inside an SVG element."""
    keys = {}
    for group in element.iter(f'{SVG}g'):
        match = KEY_ID.fullmatch(group.get('id') or '')
        if not match:
            continue
        position = int(match[1])
        if position in keys:
            raise ValueError(f'{group.get("id")} is drawn twice')
        texts = [''.join(text.itertext()).strip() for text in group.iter(f'{SVG}text')]
        keys[position] = (group.get('data-kc') or '', texts)
    return keys


def read_drawings(board, hub, grids):
    """Yields (file name, layer, keys) for each layer's own drawing, and for its copy in the grid if there is one."""
    for layer, name in board['layers'].items():
        yield name, layer, read_keys(ET.parse(hub / board['folder'] / name).getroot())
    if 'grid' not in board:
        return
    grid = ET.parse(grids / board['grid']).getroot()
    grid_name = Path(board['grid']).name
    groups = {group.get('id'): group for group in grid.iter(f'{SVG}g')}
    for layer in board['layers']:
        group = groups.get(f'layer-{layer.lower()}')
        yield grid_name, layer, read_keys(group) if group is not None else {}


def compare(keymap, drawings, labels, aliases):
    """Returns (problems with keycodes, problems with printed text)."""
    approved = {aliases.canonical(keycode): texts for keycode, texts in labels.items()}
    wrong_keys, wrong_labels = [], []
    drawn_layers = set()
    for name, layer, drawn in drawings:
        drawn_layers.add(layer)
        if layer not in keymap:
            wrong_keys.append(f'{name}: the keymap has no layer {layer}')
            continue
        keycodes = dict(enumerate(keymap[layer]))
        for position in sorted(keycodes.keys() | drawn.keys()):
            where = f'{name}: {layer}, key {position:02}'
            if position not in drawn:
                wrong_keys.append(f'{where}: keymap has {keycodes[position]}, but the key is not drawn')
                continue
            keycode, texts = drawn[position]
            if position not in keycodes:
                wrong_keys.append(f'{where}: drawing has {keycode}, but the keymap has no such key')
            elif aliases.canonical(keycode) != aliases.canonical(keycodes[position]):
                wrong_keys.append(f'{where}: keymap has {keycodes[position]}, drawing has {keycode}')
            elif aliases.canonical(keycode) not in approved:
                wrong_labels.append(f'{where}: {keycode} is printed as {show(texts)}, and has no approved label yet')
            elif texts not in approved[aliases.canonical(keycode)]:
                expected = ' or '.join(show(texts) for texts in approved[aliases.canonical(keycode)])
                wrong_labels.append(f'{where}: {keycode} is printed as {show(texts)}, but the approved label is {expected}')
    wrong_keys += [f'{layer}: this layer of the keymap has no drawing' for layer in keymap if layer not in drawn_layers]
    return wrong_keys, wrong_labels


def show(texts):
    return ' / '.join(f'"{text}"' for text in texts) or 'nothing'


def collect_labels(drawings, aliases):
    """Every label the drawings use now, per keycode."""
    labels = {}
    for _, _, drawn in drawings:
        for keycode, texts in drawn.values():
            known = labels.setdefault(aliases.canonical(keycode), [])
            if texts not in known:
                known.append(texts)
    return {keycode: sorted(labels[keycode]) for keycode in sorted(labels)}


def write_board(path, board):
    # One keycode per line, so that a changed label is a one line diff
    labels = ',\n'.join(
        f'    {json.dumps(keycode)}: {json.dumps(texts, ensure_ascii=False)}' for keycode, texts in board['labels'].items()
    )
    rest = json.dumps({key: value for key, value in board.items() if key != 'labels'}, indent=2, ensure_ascii=False)
    path.write_text(rest.removesuffix('\n}') + ',\n  "labels": {\n' + labels + '\n  }\n}\n', encoding='utf-8', newline='\n')


def main():
    sys.stdout.reconfigure(encoding='utf-8')  # labels have arrows, which Windows can't always print
    here = Path(__file__).resolve().parent
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('board', help='name of a .json file beside this script, such as chrumm_v2_1')
    parser.add_argument('--firmware', type=Path, required=True, help='folder of qmk_firmware')
    parser.add_argument('--hub', type=Path, required=True, help='folder of qmk-keymap-hud-hub, with the drawing of each layer')
    parser.add_argument('--drawings', type=Path, required=True, help='folder of chrumm-keyboard-trackball, with the grids')
    parser.add_argument('--approve', action='store_true', help='save the labels that the drawings have now as the approved ones')
    args = parser.parse_args()

    path = here / f'{args.board}.json'
    board = json.loads(path.read_text(encoding='utf-8'))
    drawings = list(read_drawings(board, args.hub.resolve(), args.drawings.resolve()))
    try:
        parse_keymap_c, aliases = load_qmk(args.firmware.resolve())
    except Exception as error:
        # Not a mismatch, so the pre-push hook lets the push through
        print(f'Cannot use the QMK in {args.firmware}: {error!r}')
        sys.exit(2)
    # Without the C preprocessor, which would replace names such as LAYER_ENTRY and needs the whole firmware
    layers = parse_keymap_c(here.parents[1] / board['keymap'], use_cpp=False)['layers']
    keymap = {layer['name']: layer['keycodes'] for layer in layers}
    if not keymap:
        sys.exit(f'No layers found in {board["keymap"]}')

    wrong_keys, wrong_labels = compare(keymap, drawings, board.get('labels', {}), aliases)
    if args.approve and not wrong_keys:
        board['labels'] = collect_labels(drawings, aliases)
        write_board(path, board)
        print(f'Saved the labels of {len(board["labels"])} keycodes in {path.name}')
        return
    problems = wrong_keys if args.approve else wrong_keys + wrong_labels
    prefix = '::error::' if os.environ.get('GITHUB_ACTIONS') else ''
    for problem in problems:
        print(prefix + problem)
    if problems:
        print(f'\n{len(problems)} mismatches. See tools/drawings/readme.md for what to change.')
        if args.approve:
            print('No labels were saved, because the keycodes have to match first.')
        sys.exit(1)
    print(f'{args.board}: all {len(keymap)} layers match the keymap, in their own drawings{" and in the grid" if "grid" in board else ""}')


if __name__ == '__main__':
    main()
