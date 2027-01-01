import unittest
import xml.etree.ElementTree as ET

from check_drawings import Aliases, compare, read_keys

ALIASES = Aliases({'KC_ENTER': 'KC_ENT', 'S(KC_1)': 'KC_EXLM'})
KEYMAP = {'BASE': ['KC_A', 'LT(NUM, KC_ENTER)']}
LABELS = {'KC_A': [['A']], 'KC_B': [['B']], 'LT(NUM,KC_ENT)': [['NUM', 'Enter']]}


def check(*keys, keymap=KEYMAP, labels=LABELS):
    return compare(keymap, [('base.svg', 'BASE', dict(enumerate(keys)))], labels, ALIASES)


A = ('KC_A', ['A'])
ENTER = ('LT(NUM,KC_ENT)', ['NUM', 'Enter'])


class CheckDrawings(unittest.TestCase):
    def test_aliases_and_spaces_are_equal(self):
        self.assertEqual(check(A, ENTER), ([], []))
        self.assertEqual(ALIASES.canonical('S( KC_1 )'), 'KC_EXLM')

    def test_other_keycode(self):
        self.assertEqual(check(('KC_B', ['B']), ENTER), (['base.svg: BASE, key 00: keymap has KC_A, drawing has KC_B'], []))

    def test_old_label(self):
        problem = 'base.svg: BASE, key 00: KC_A is printed as "B", but the approved label is "A"'
        self.assertEqual(check(('KC_A', ['B']), ENTER), ([], [problem]))

    def test_label_nobody_approved(self):
        _, problems = check(A, ENTER, labels={'KC_A': [['A']]})
        self.assertEqual(len(problems), 1)
        self.assertIn('no approved label yet', problems[0])

    def test_missing_and_extra_keys(self):
        self.assertIn('not drawn', check(A)[0][0])
        self.assertIn('no such key', check(A, ENTER, A)[0][0])

    def test_missing_layers(self):
        self.assertIn('NUM: this layer', check(A, ENTER, keymap=KEYMAP | {'NUM': []})[0][0])
        self.assertIn('no layer BASE', check(A, ENTER, keymap={})[0][0])

    def test_reads_svg(self):
        svg = '<g><g id="key-1" data-kc="KC_A"><text>A</text></g>%s</g>'
        read = lambda more: read_keys(ET.fromstring(f'<svg xmlns="http://www.w3.org/2000/svg">{svg % more}</svg>'))
        self.assertEqual(read(''), {1: ('KC_A', ['A'])})
        self.assertEqual(read('<g id="layer-base-key-02" data-kc="KC_B"/>')[2], ('KC_B', []))
        with self.assertRaises(ValueError):
            read('<g id="key-01"/>')


if __name__ == '__main__':
    unittest.main()
