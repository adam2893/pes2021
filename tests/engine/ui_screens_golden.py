#!/usr/bin/env python3
"""Twenty menu screens built from the game's files against captures of the original (28 and 29 December 2026).

usage: ui_screens_golden.py <ui_screen>; needs PES_DATA and PES_PRIVATE (the captures), skipped (77) without them.
Every visible quadrilateral of the capture has one of ours within 0.1 pixel and none is left over; the texture
rectangles agree within 0.05 texel and the colour factors exactly. The frame is the moment of the focus' glow at which
the original was captured (found by search). One exception is expected and named: the original dyes letters with a
colour code in the letter's picture, we do it with the factor. On the career's menu the original shows a picture it
took itself of its last 3D scene; we show the layout's plate for "no picture", and that difference is named too.
On the pages about competitions the corners of the emblems are grey, which the emblems' shader does not read; there
the number of such emblems is given.
"""
import os
import pathlib
import subprocess
import sys
import tempfile

root = pathlib.Path(__file__).resolve().parents[2]
private = pathlib.Path(os.environ.get('PES_PRIVATE', '/nonexistent'))
study, career = private / 'ui-study-20261228/renderdoc/plain', private / 'ui3/cap'
if not os.environ.get('PES_DATA') or not study.is_dir() or not career.is_dir():
    print('ui_screens_golden: skipped (needs PES_DATA and the captures in PES_PRIVATE)')
    sys.exit(77)
failed = 0
diary = ['only in the capture: 1 picture', 'only in ours: 1 picture main/window/p_journal/journal_img']
for screen, capture, frame, quads, dyed, other in (
        ('lineup', study / 'c17298', 15, 553, [], []), ('ml', study / 'c16173', 3, 283, [], []), ('below', study / 'c14092', 41, 546, [], []),
        ('main', study / 'c14024', 36, 258, ['main/window/dmm_main/textGroup/text_value'], []),
        ('career', career / 'c19044', 1, 727, [], diary), ('career_list', career / 'c23319', 0, 789, [], diary),
        ('career_question', career / 'c24910', 0, 934, [], diary),
        ('load', career / 'c32071', 33, 164, [], []), ('save', career / 'c35458', 23, 85, [], []), ('save_again', career / 'c36845', 29, 132, [], []),
        ('results', career / 'c27142', 0, 274, 17, []), ('table', career / 'c27553', 0, 416, 17, []), ('table_before', career / 'c40562', 0, 411, 17, []),
        ('fixtures', career / 'c38031', 0, 167, 9, []), ('schedule', career / 'c29828', 40, 189, [], []), ('schedule_match', career / 'c37722', 13, 375, [], []),
        ('mail', career / 'c41971', 1, 647, [], []),
        ('categories', career / 'c37421', 11, 373, 8, []), ('competitions', career / 'c37791', 10, 229, 6, []),
        ('competitions_question', career / 'c38820', 23, 356, 6, []), ('competitions_league', career / 'c39764', 39, 492, 21, [])):
    with tempfile.TemporaryDirectory() as tmp:
        ours = os.path.join(tmp, 'ours.jsonl')
        built = subprocess.run([sys.argv[1], screen, '--frame', str(frame), '--jsonl', ours], capture_output=True, text=True)
        made = subprocess.run([sys.executable, '-I', str(root / 'src/tools/ui_compare.py'), ours, str(capture) + '.jsonl',
                               '--all', '--limit', '0.1'], capture_output=True, text=True)
    alone = [line for line in made.stdout.splitlines() if line.startswith('only in')]
    rows = [line.split() for line in made.stdout.splitlines()[1:-1] if not line.startswith('only in')]
    colour = [r[0] for r in rows if float(r[4]) > 0.5]
    texture = [r[0] for r in rows if float(r[3]) > 0.05]
    last = made.stdout.splitlines()[-1] if made.stdout else made.stderr
    ok = (built.returncode == 0 and 'unresolved 0, too wide 0, missing letters 0' in built.stdout and made.returncode == (1 if other else 0)
          and 'paired %d of %d in the capture (ours %d); largest distance 0.0' % (quads - bool(other), quads, quads) in last
          and len(alone) == len(other) and all(a.startswith(o) for a, o in zip(alone, other)) and not texture
          and (colour == dyed or len(colour) == dyed and all('emblem' in part for part in colour)))
    failed += not ok
    print('%s: %s\n  %s\n  colour differs: %s; texture differs: %s' % (screen, 'ok' if ok else 'FAILED', last, colour or 'nowhere', texture or 'nowhere'))
    if not ok:
        print(built.stdout[-500:], built.stderr[-500:], made.stdout[-1500:], made.stderr[-500:])
print('ui screens golden: %s' % ('FAILED' if failed else 'ok'))
sys.exit(1 if failed else 0)
