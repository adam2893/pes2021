#!/usr/bin/env python3
"""Pages of the main menu reached by buttons, against captures of the original (31 December 2026): the start of a career and the settings.

usage: menu_walks_golden.py <ui_screen>; needs PES_DATA and PES_PRIVATE (the captures), skipped (77) without them.
The program behind `pes_host --menu` is walked by keys through pages, windows and movements; its picture `frame` pictures after the last key is compared.
Quadrilaterals within 0.1 pixel make a pair. The numbers are fixed. What keeps them from being all, each looked at by hand:
- the manager's figure, a picture of a 3D scene that we do not have (one picture on his pages);
- masks of rolling texts that hide nothing (the wheel of leagues);
- small pictures that the capture names otherwise, at the same place (the globes of the regions, the emblem of the league in the middle);
- in the list of settings a notice of the server in two lines with its mark, and the footballer behind the menu, who is drawn by lot;
- the mark of something new beside a row of the system settings.
"""
import os
import pathlib
import re
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor

root = pathlib.Path(__file__).resolve().parents[2]
captures = pathlib.Path(os.environ.get('PES_PRIVATE', '/nonexistent')) / 'ui6/cap'
if not os.environ.get('PES_DATA') or not captures.is_dir():
    print('skipped: PES_DATA or PES_PRIVATE not set')
    sys.exit(77)

new, person = 'down,right,take,take', 'down,right,take,take,take,take,take,take'
settings = 'right,right,right,take'
WALKS = (   # name, keys, capture, frame, pairs, quadrilaterals of the capture, ours
    ('kind of line-up', new, 'c14167', 90, 553, 553, 553),
    ('its window', new + ',take', 'c15106', 90, 439, 443, 439),
    ('leagues', new + ',take,take', 'c15662', 90, 242, 246, 242),
    ('leagues, two further', new + ',take,take,down,down', 'c86962', 90, 304, 311, 305),
    ('clubs', new + ',take,take,take', 'c16253', 90, 538, 538, 538),
    ('appearance', person, 'c16835', 90, 113, 114, 113),
    ('window about the details', person + ',take', 'c17413', 90, 81, 82, 81),
    ('details', person + ',take,take', 'c19033', 90, 118, 119, 118),
    ('name', person + ',take,take,down,take', 'c22191', 90, 195, 196, 195),
    ('regions', person + ',take,take,down,down,take', 'c23100', 90, 121, 125, 125),
    ('countries', person + ',take,take,down,down,take,take', 'c23635', 90, 109, 109, 109),
    ('general settings', person + ',take,take,take', 'c25429', 90, 388, 388, 388),
    ('settings', settings, 'c8241', 100, 292, 349, 293),
    ('leaving the game', settings + ',down,down,down,down,down,take', 'c9968', 100, 361, 418, 362),
    ('options', settings + ',down,down,down,down,take', 'c10611', 100, 133, 133, 133),
    ('system settings', settings + ',down,down,down,take', 'c19514', 100, 266, 267, 266),
    ('languages', settings + ',down,down,down,take,up,take', 'c22404', 100, 88, 88, 88),
)


def walk(row):
    name, keys, capture, frame, pairs, quads, drawn = row
    with tempfile.TemporaryDirectory() as tmp:
        ours = os.path.join(tmp, 'ours.jsonl')
        made = subprocess.run([sys.argv[1], 'walk', tmp, f'{keys},={ours}', '--frame', str(frame)], capture_output=True, text=True, stdin=subprocess.DEVNULL)
        if made.returncode or not os.path.exists(ours):
            return name, False, (made.stdout + made.stderr)[-300:]
        told = subprocess.run([sys.executable, '-I', str(root / 'src/tools/ui_compare.py'), ours, str(captures / capture) + '.jsonl', '--all', '--limit', '0.1'],
                              capture_output=True, text=True).stdout
    line = told.splitlines()[-1]
    m = re.search(r'paired (\d+) of (\d+) in the capture \(ours (\d+)\)', line)
    return name, bool(m) and tuple(map(int, m.groups())) == (pairs, quads, drawn), line


failed = 0
with ThreadPoolExecutor(2) as pool:
    for name, ok, line in pool.map(walk, WALKS):
        failed += not ok
        print('%s: %s\n  %s' % (name, 'ok' if ok else 'FAILED', line))
print('menu walks golden: %s' % ('FAILED' if failed else 'ok'))
sys.exit(1 if failed else 0)
