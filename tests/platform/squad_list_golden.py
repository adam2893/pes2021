#!/usr/bin/env python3
"""The squad list and the player's pages, the pages of "My Team" under "Negotiations", and a scout's order given there, reached by the buttons in a new career, against
28 captures of the original (29 and 30 December 2026).

usage: squad_list_golden.py <pes_host> <ui_screen> <empty working folder>; needs PES_DATA and PES_PRIVATE, skipped (77) without them.
Every visible quadrilateral of the capture has one of ours within 0.1 pixel, with the same texture rectangle and colour, but for:
  - glow: what pulses is captured at another moment of its pulse; only the colour may differ;
  - rolled: what each new career draws at random (the experience of the abilities, two contracts, and with them the forecast of a player's ratings;
    `ui_screens_golden` compares those curves with the captured ratings);
  - blank: the invisible picture of the space in one button's name, 2 pixels wider here;
  - the area of the graph: the same place, drawn from a picture the captures do not name;
  - the 3D player at the right (one to three pictures), and the pages "Offensive Tactic" and "Defensive Tactic",
    which are placeholders here: only their frame, title and page number are compared;
  - later: the negotiations and the trainings were captured six weeks into another career: the date, a bid for the player, two of his abilities, his release fee (drawn at
    random when a career begins), the budgets, the first goalkeeper; and the original's button "Help", which moves the others along.
Then three players become "Listed Players" and leave that list again, a player a scout has found is asked for on loan, and one choice in a player's menu is carried through to the career.
"""
import json
import os
import pathlib
import re
import shutil
import subprocess
import sys

root = pathlib.Path(__file__).resolve().parents[2]
private = pathlib.Path(os.environ.get('PES_PRIVATE', '/nonexistent'))
captures = private / 'ui3/cap'
if not os.environ.get('PES_DATA') or not captures.is_dir():
    print('squad_list_golden: skipped (needs PES_DATA and the captures in PES_PRIVATE)')
    sys.exit(77)
host, screen, work = sys.argv[1], sys.argv[2], pathlib.Path(sys.argv[3])
shutil.rmtree(work, ignore_errors=True)
work.mkdir(parents=True)
(work / 'new.txt').write_text('new 174 seed=5 seed2=6\nsave 1\nquit\n')
subprocess.run([host, '--data', os.environ['PES_DATA'], '--career', '--saves', str(work / 'saves'), '--script', str(work / 'new.txt')],
               stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, check=True, timeout=300)

down3, both = 'down,down,down', 'trigger,turn'   # `both`: the next list and the next page of the player
career = 'down,right,take,down,down,take,take,wait,wait,wait,take'   # the first slot, its window, and the staff's welcome; a page's first visit has its letter too
steps = [   # keys, name, capture, quadrilaterals paired, and in the capture
    (career + ',right,right,take,down,take', 'first', 32221, 516, 521),
    ('x', 'sort', 35456, 572, 577), (f'back,{down3},{down3},{down3}', 'info', 21633, 512, 517),
    (both, 'abilities', 22461, 751, 780), (both, 'body', 23327, 748, 757), (both, 'skills', 24855, 608, 619),
    (both, 'attack', 25723, 476, 674), (both, 'defence', 26592, 396, 549), (both, 'role', 28124, 451, 452),
    ('turn', 'sheet', 28874, 417, 418), ('turn', 'positions', 29625, 386, 387),
    (f'{both},x,left,down,right,down,take' + 6 * (',' + down3), 'sorted', 46466, 511, 516), ('take', 'menu', 47149, 600, 605),
    (f'{down3},take', 'chosen', 48195, 534, 539), ('up,up,up', 'compared', 49826, 542, 547), ('turn', 'compared_abilities', 50458, 617, 618)]
talks = [   # the last player of the squad; as above
    (career + ',right,take,down,take,take' + 35 * ',down' + ',turn', 'talks_contract', 350283, 720, 731), ('turn', 'talks_info', 350642, 762, 777),
    ('turn', 'talks_abilities', 351003, 910, 921), ('turn', 'talks_skills', 351358, 657, 668), ('turn', 'talks_role', 351707, 702, 713)]
scouting = [   # the second scout gets the captured order
    (career + ',right,take,down,take,down,take,down,take,right,down,right,right,down,right,down,right,right,down,right,down,right', 'scout_order', 1520587, 432, 433),
    ('back', 'scout_orders', 1521189, 345, 346)]
training = [   # the last three without another player than the captured ones; as above
    (career + ',right,take,down,down,take,take', 'training_list', 2176925, 738, 746), ('down,down,take', 'training_kinds', 2174255, 1075, 1092),
    ('back,back,take,down,down,down,take,take', 'training_skills', 2191693, 620, 620), ('take', 'training_select', 2192243, 661, 661), ('take', 'training_players', 2261634, 322, 339)]
for walked in (steps, talks, scouting, training):
    walk = ','.join(f'{keys},={work / name}' for keys, name, *_ in walked)
    subprocess.run([screen, 'walk', str(work / 'saves'), walk, '--frame', '1000'], check=True, timeout=300)

glow = re.compile(r'cursor_slice_|/state/arrow$|/conceptPlate_add_|/plateAlpha$')
rolled = re.compile(r'/valueAbilityExp(Training)?$|/choice_(0|11)/parts_valueRight/|/choice_11/parts_value/|/graph_\d/graph(Line_\d+|Point_current)')
blank = re.compile(r'footer/button_3/text$')
graph = re.compile(r'/loaderSwf_graph/main/pentagon_0')
later = re.compile(r'groupSideChange/d_date/date$|footer/button_\d/|/d_ability_(2|12)/ability_number/|/currentCancellationMoney_value$|/pentagon_0/(circle|line)_|/mc_itemValue/value$|/p_list/choice_0/(playerName|trainingValue/trainingValue)$|/scroll_pinch_\d$|/listHeader_playerName/playerName$|/nationality_value$|/playStyle_value$|/ovarall_value$|/loaderSwf_favoriteFoot/main$|'
                   r'/d_ability_00/abilityGaugeTraining/valueAbilityTraining/')
failed = 0
for _, name, capture, paired, quads in steps + talks + scouting + training:
    of_talks = name.startswith(('talks', 'scout', 'training'))
    lines = subprocess.run([sys.executable, '-I', str(root / 'src/tools/ui_compare.py'), str(work / name), str((private / 'ui4/cap' if of_talks else captures) / f'c{capture}.jsonl'), '--all', '--limit', '0.1'],
                           capture_output=True, text=True).stdout.splitlines()
    wrong = []
    for line in lines[1:-1]:
        if line.startswith('only in ours') and not (graph.search(line) or rolled.search(line.split(' in ')[1].split()[-1]) or of_talks and later.search(line.split(' in ')[1].split()[-1])): wrong.append(line)
        if line.startswith('only in'): continue
        part, _, pixels, texels, tone = line.rsplit(None, 4)
        if of_talks and later.search(part): continue
        if rolled.search(part) or blank.search(part) and float(pixels) <= 2: continue
        if float(pixels) > 0.1 or float(texels) > 0.05 or float(tone) > 0.5 and not glow.search(part): wrong.append(line)
    ok = bool(lines) and lines[-1].startswith(f'paired {paired} of {quads} in the capture') and not wrong
    failed += not ok
    print(f'{name}: {"ok" if ok else "FAILED"} {lines[-1] if lines else "nothing compared"}')
    for line in wrong[:10]: print('  ', line)

# The plates of the players' list: as many as the captured one has for three players. Taking the last one away leads back to "Negotiations".
def plates(path):
    out = set()
    for line in open(path):
        v = json.loads(line)['v']
        x, y = [p[0] for p in v], [p[1] for p in v]
        if v and round(min(x)) == 105 and round(max(x)) == 771: out.add((round(min(y)), round(max(y))))
    return out

start = career + ','
listed = start + 'right,right,take,down,take' + 3 * ',take,take,take,down' + f',back,left,take,down,take,down,down,take,={work / "listed"}' + 9 * ',take' + f',={work / "nobody"},take,={work / "gone"}'
subprocess.run([screen, 'walk', str(work / 'saves'), listed, '--frame', '1000'], check=True, timeout=300, stdout=subprocess.DEVNULL)
ok = plates(work / 'listed') == plates(private / 'ui4/cap/c1550461.jsonl') and 'pageGroup' in (work / 'nobody').read_text() and 'page/choice_5' in (work / 'gone').read_text()
failed += not ok
print(f'Listed Players: {"ok" if ok else "FAILED"}')

# A choice of a youth player's menu reaches the career: he is signed there, the staff's letter is read, the career is kept in slot 2, and he comes the day after.
youth = start + 'right,take,down,take,down,down,right,take,take,take,right,take,take,back,back,right,right,right,right,take,take,down,take'
subprocess.run([screen, 'walk', str(work / 'saves'), youth, '--frame', '1000'], check=True, timeout=300, stdout=subprocess.DEVNULL)
(work / 'youth.txt').write_text('load 2\nsquad\ngo 2020-07-02\nstatus\nsquad\nquit sure=yes\n')
said = subprocess.run([host, '--data', os.environ['PES_DATA'], '--career', '--saves', str(work / 'saves'), '--script', str(work / 'youth.txt')],
                      stdin=subprocess.DEVNULL, capture_output=True, text=True, timeout=300).stdout
signed = 'HANNAWALD' not in said.split('> go')[0] and 'HANNAWALD' in said.split('> status')[-1]
failed += not signed
print(f'youth player signed in the menu: {"ok" if signed else "FAILED"}')
# Two trainings chosen by the buttons: points for the third player of the squad, and a skill for the second of the two who can learn it.
chosen = start + 'right,take,down,down,take,take,down,down,take' + 8 * ',down' + ',take,right,right,down,right,right,right,right,right,up,up,take,back,take,down,down,down,take,take,take,take,down,take,back' + 4 * ',right' + ',take,take,down,down,take'
subprocess.run([screen, 'walk', str(work / 'saves'), chosen, '--frame', '1000'], check=True, timeout=300, stdout=subprocess.DEVNULL)
(work / 'trained.txt').write_text('load 3\nplayer KOMPANY\nplayer BAKKALI\nquit sure=yes\n')
said = subprocess.run([host, '--data', os.environ['PES_DATA'], '--career', '--saves', str(work / 'saves'), '--script', str(work / 'trained.txt')],
                      stdin=subprocess.DEVNULL, capture_output=True, text=True, timeout=300).stdout
ok = 'training: Focused Training, Shooting 2, Passing 3\n' in said and 'learns Scissors Feint\n' in said
failed += not ok
print(f'trainings chosen in the menu: {"ok" if ok else "FAILED"}')

# In the middle of August the first scout has found somebody: the choices of his menu, and the offer of a loan for a year opens.
(work / 'august.txt').write_text('load 1\n' + 'go 2020-08-16\nanswer 1\n' * 3 + 'go 2020-08-16\nsave 2\nquit\n')
subprocess.run([host, '--data', os.environ['PES_DATA'], '--career', '--saves', str(work / 'saves'), '--script', str(work / 'august.txt')],
               stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, timeout=300)
found = f'down,right,take,down,down,take,down,take,wait,wait,wait,take,right,take,down,take,down,take,take,take,={work / "found"},take,={work / "found_menu"},down,take,={work / "loan"}'
subprocess.run([screen, 'walk', str(work / 'saves'), found, '--frame', '1000'], check=True, timeout=300, stdout=subprocess.DEVNULL)
menu, loan = (work / 'found_menu').read_text(), (work / 'loan').read_text()
ok = 'p_list/choice_0/' in (work / 'found').read_text() and 'c_btnV_5/btnV_str' in menu and 'pGroup_contractL_0' in loan
failed += not ok
print(f'a player found by a scout: {"ok" if ok else "FAILED"}')

print('squad list golden: %s' % ('FAILED' if failed else 'ok'))
sys.exit(1 if failed else 0)
