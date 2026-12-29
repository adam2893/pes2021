#!/usr/bin/env python3
"""Four menu screens built from the game's files against captures of the original (28 and 29 December 2026).

usage: ui_screens_golden.py <ui_screen>; needs PES_DATA and PES_PRIVATE (the captures), skipped (77) without them.
Every visible quadrilateral of the capture has one of ours within 0.1 pixel and none is left over; the texture
rectangles agree within 0.05 texel and the colour factors exactly. The frame is the moment of the focus' glow at which
the original was captured (found by search). One exception is expected and named: the original dyes letters with a
colour code in the letter's picture, we do it with the factor.
"""
import os
import pathlib
import subprocess
import sys
import tempfile

root = pathlib.Path(__file__).resolve().parents[2]
captures = pathlib.Path(os.environ.get('PES_PRIVATE', '/nonexistent')) / 'ui-study-20261228/renderdoc/plain'
if not os.environ.get('PES_DATA') or not captures.is_dir():
    print('ui_screens_golden: skipped (needs PES_DATA and the captures in PES_PRIVATE)')
    sys.exit(77)
failed = 0
for screen, capture, frame, quads, dyed in (('lineup', 'c17298', 15, 553, []), ('ml', 'c16173', 3, 283, []), ('below', 'c14092', 41, 546, []),
                                            ('main', 'c14024', 36, 258, ['main/window/dmm_main/textGroup/text_value'])):
    with tempfile.TemporaryDirectory() as tmp:
        ours = os.path.join(tmp, 'ours.jsonl')
        built = subprocess.run([sys.argv[1], screen, '--frame', str(frame), '--jsonl', ours], capture_output=True, text=True)
        made = subprocess.run([sys.executable, '-I', str(root / 'src/tools/ui_compare.py'), ours, str(captures / (capture + '.jsonl')),
                               '--all', '--limit', '0.1'], capture_output=True, text=True)
    rows = [line.split() for line in made.stdout.splitlines()[1:-1] if not line.startswith('only in')]
    colour = [r[0] for r in rows if float(r[4]) > 0.5]
    texture = [r[0] for r in rows if float(r[3]) > 0.05]
    last = made.stdout.splitlines()[-1] if made.stdout else made.stderr
    ok = (built.returncode == 0 and 'unresolved 0, too wide 0, missing letters 0' in built.stdout and made.returncode == 0
          and 'paired %d of %d in the capture (ours %d)' % (quads, quads, quads) in last and colour == dyed and not texture)
    failed += not ok
    print('%s: %s\n  %s\n  colour differs: %s; texture differs: %s' % (screen, 'ok' if ok else 'FAILED', last, colour or 'nowhere', texture or 'nowhere'))
    if not ok:
        print(built.stdout[-500:], built.stderr[-500:], made.stdout[-1500:], made.stderr[-500:])
print('ui screens golden: %s' % ('FAILED' if failed else 'ok'))
sys.exit(1 if failed else 0)
