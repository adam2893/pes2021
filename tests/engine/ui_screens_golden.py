#!/usr/bin/env python3
"""105 pictures of menu screens built from the game's files against captures of the original (28 to 31 December 2026).

usage: ui_screens_golden.py <ui_screen>; needs PES_DATA and PES_PRIVATE (the captures), skipped (77) without them.
Every visible quadrilateral of the capture has one of ours within 0.1 pixel and none is left over; the texture
rectangles agree within 0.05 texel and the colour factors exactly. The frame is the moment of the focus' glow at which
the original was captured (found by search). One exception is expected and named: the original dyes letters with a
colour code in the letter's picture, we do it with the factor. On the career's menu the original shows a picture it
took itself of its last 3D scene; we show the layout's plate for "no picture", and that difference is named too.
On the pages about competitions the corners of the emblems are grey, which the emblems' shader does not read; there
the number of such emblems is given. On the page of the passing days the original has a letter in each of the 14 days of the
sheet above, which its mask hides until the first turn: we leave them out. The guests' emblem of its match stands one
pixel to the right of the original's (`moved`); how the original rounds there is not known.
The renewal's page was captured without the title's logo, the search's positions while the name of the song was shown; there the
plate of the pitch is 0.4 pixel wider than the original's. The search's wheel has two scripts that we do not carry out, without
an effect on the picture; for its leagues the original sends four or five masks that hide nothing. On a favourite player's page the
original shows its own picture of the player's 3D figure, which we do not have. In the foot of the page with the players' numbers the
box of the blank in "Player Info", on which nothing is to be seen, is two pixels narrower than ours; why is not known.
Nine pictures of the game plan do not agree wholly, and what is missing is counted: the team's spirit (a shield, arrows and rings
of `gamePlan:tex000`; our career does not have the number yet), the names under the men, which run in a time of their own, the
colours and the moment of the moving figures. The numbers of quadrilaterals are fixed, and nothing else may differ.
"""
import os
import pathlib
import re
import subprocess
import sys
import tempfile

root = pathlib.Path(__file__).resolve().parents[2]
private = pathlib.Path(os.environ.get('PES_PRIVATE', '/nonexistent'))
study, career, club = private / 'ui-study-20261228/renderdoc/plain', private / 'ui3/cap', private / 'ui4/cap'
last_stage, newest = private / 'ui6/cap', private / 'ui9/cap'
if not os.environ.get('PES_DATA') or not study.is_dir() or not career.is_dir() or not club.is_dir() or not last_stage.is_dir() or not newest.is_dir():
    print('ui_screens_golden: skipped (needs PES_DATA and the captures in PES_PRIVATE)')
    sys.exit(77)
failed = 0
logo = ['only in ours: 1 picture main/titleLogo']
hidden = ['only in the capture: 14 letter']
song = ['only in the capture: 4 picture', 'only in the capture: 34 letter']
masks, fewer_masks = ['only in the capture: 5 mask'], ['only in the capture: 4 mask']
diary = ['only in the capture: 1 picture', 'only in ours: 1 picture main/window/p_journal/journal_img']
figure = ['only in the capture: 1 picture']
# A box over a page: the focus glows on both, each since a moment of its own; one frame can fit only one of them.
answer, row, card = (part + '/cursor/cursor_onoff/cursor_state/cursor_slice_/cursor_slice_4' for part in ('og/p_btnV/c_btnV_0/plate', 'ndow/page/choice_1/plate', 'm_large/listItem/plate_1'))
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
        ('calendar', career / 'c31515', 31, 191, [], hidden), ('calendar', career / 'c31558', 153, 220, [], hidden),
        ('competitions_question', career / 'c38820', 23, 356, 6, []), ('competitions_league', career / 'c39764', 39, 492, 21, []),
        ('negotiations', club / 'c362285', 1, 431, [], []),
        ('negotiation_sale', club / 'c350020', 35, 793, [], []), ('negotiation_bid', club / 'c362862', 20, 754, [], []),
        ('negotiation_menu', club / 'c352258', 58, 964, [], []),
        ('negotiation_policy', club / 'c1273292', 29, 1076, [], []), ('negotiation_refused', club / 'c1277119', 41, 1074, [], []),
        ('negotiation_role', club / 'c1291731', 30, 859, [], []),
        ('staff_report', club / 'c1386320', 60, 194, [], []), ('deadline_letter', club / 'c2480257', 60, 129, [], []), ('exchange_list', club / 'c1423330', 30, 364, [], []),
        ('training_kinds', club / 'c2174255', 33, 1092, [], []), ('training_focus', club / 'c2235129', 10, 966, [], []),
        ('skill_training', club / 'c2199430', 33, 657, [], []), ('skill_question', club / 'c2199987', 18, 814, [], []), ('skill_nobody', club / 'c2218207', 39, 634, [], []),
        ('scout_orders', club / 'c1549510', 19, 350, [], []), ('scout_second', club / 'c1521189', 38, 346, [], []),
        ('scout_menu', club / 'c1549945', 22, 387, [], []),
        ('scout_order', club / 'c1515002', 1, 439, [], []), ('scout_order_france', club / 'c1520587', 38, 433, [], []),
        ('money_account', club / 'c2360811', 36, 324, [], []), ('money_settings', club / 'c2385631', 41, 464, [], []),
        ('money_sponsors', club / 'c2361850', 39, 487, [], []), ('money_merch', club / 'c2366278', 60, 380, [], []),
        ('money_gate', club / 'c2367593', 60, 227, [], []), ('money_salary', club / 'c2371698', 60, 412, [], []),
        ('money_report', club / 'c2492448', 60, 410, [], []),
        ('search_page', club / 'c1712864', 21, 393, [], []), ('search_nation', club / 'c1801128', 31, 418, [], []),
        ('search_special', club / 'c1705024', 37, 386, [], []), ('search_abilities', club / 'c1700564', 38, 424, [], []),
        ('search_foot', club / 'c2090415', 34, 502, [], []), ('search_skills', club / 'c1709349', 35, 475, [], []),
        ('search_inspire', club / 'c1824770', 31, 334, [], []), ('search_roles', club / 'c1708603', 33, 437, [], []),
        ('search_positions', club / 'c1812462', 18, 445, [], song), ('search_age', club / 'c1815754', 16, 418, [], []),
        ('search_value', club / 'c1698269', 21, 395, [], []), ('search_digits', club / 'c1715249', 23, 491, [], []),
        ('search_name', club / 'c1712476', 37, 449, [], []), ('search_preset', club / 'c2110755', 39, 652, [], []),
        ('search_leagues', club / 'c1801740', 78, 191, [], masks), ('search_clubs', club / 'c1803237', 129, 457, [], []),
        ('search_countries', club / 'c1727245', 76, 460, [], []),
        ('manager_tiles', club / 'c2547406', 31, 351, [], []), ('manager_titles_none', club / 'c2548986', 33, 80, [], []),
        ('manager_titles', club / 'c2934131', 37, 236, [], []), ('manager_titles_end', club / 'c2936640', 13, 237, [], []),
        ('manager_season', club / 'c2937900', 60, 327, [], []), ('manager_season_before', club / 'c2938588', 60, 515, [], []),
        ('manager_offers_none', club / 'c2558075', 18, 182, [], []), ('manager_offers', club / 'c3088476', 1, 119, [], []),
        ('manager_offer', club / 'c3088886', 1, 119, [], []), ('manager_offer_club', club / 'c3091344', 29, 119, [], []),
        ('manager_offer_taken', club / 'c3093387', 1, 121, [], []),
        ('manager_offer_accept', club / 'c3091801', 90, 169, [answer], []), ('manager_offer_decline', club / 'c3093856', 90, 172, [answer], []),
        ('manager_offer_accepted', club / 'c3092337', 35, 220, [row], []), ('manager_offer_declined', club / 'c3094383', 29, 203, [row], []),
        ('request_leagues', club / 'c2561384', 84, 176, [], fewer_masks), ('request_question', club / 'c2560647', 37, 225, [card], fewer_masks),
        ('manager_favourite', club / 'c2853956', 0, 109, [], figure), ('manager_question', club / 'c2856554', 20, 287, [], figure),
        ('club_numbers', club / 'c38439', 37, 541, [], []), ('club_numbers_picked', club / 'c39088', 5, 533, [], []), ('club_numbers_moved', club / 'c41059', 23, 541, [], []),
        ('club_status', club / 'c19735', 20, 424, [], []), ('club_status_nobody', club / 'c20373', 20, 80, [], []), ('club_status_moves', club / 'c21021', 20, 274, [], []),
        ('club_roles', club / 'c24819', 39, 569, [], []), ('club_role', club / 'c25793', 25, 543,
         ['lect/page/choice_3/plate/cursor/cursor_onoff/cursor_state/cursor_slice_/cursor_slice_4'], []),   # its glow began at another moment than the plates'
        ('club_role_does', club / 'c26381', 78, 303, [], []), ('club_role_bad', club / 'c27679', 80, 516, [], []),
        ('club_performance', club / 'c32242', 37, 602, [], []), ('club_results', club / 'c33207', 20, 411, [], []), ('club_results_cup', club / 'c35995', 20, 425, [], []),
        ('offer_transfer', club / 'c370206', 25, 870, [], []), ('offer_renewal', club / 'c352959', 35, 551, [], logo),
        ('group_asia', newest / 'c898870', 0, 112, [], []), ('group_euro', newest / 'c900848', 0, 123, [], [])):
    with tempfile.TemporaryDirectory() as tmp:
        ours = os.path.join(tmp, 'ours.jsonl')
        built = subprocess.run([sys.argv[1], screen, '--frame', str(frame), '--jsonl', ours], capture_output=True, text=True,
                               env=os.environ | {'PES_LANGUAGE': 'eng' if capture.parent == newest else 'use'})
        made = subprocess.run([sys.executable, '-I', str(root / 'src/tools/ui_compare.py'), ours, str(capture) + '.jsonl',
                               '--all', '--limit', '0.1'], capture_output=True, text=True)
    left_out = {id(hidden): 14, id(logo): 0, id(song): 38, id(masks): 5, id(fewer_masks): 4}.get(id(other), len(other) > 0)
    drawn = quads + 1 if other is logo else quads if other is diary else quads - left_out
    moved = {'c31558': ('/imageMatch/emblem_away', '1.05'), 'c1812462': ('windowRight/plate/plate_slice_/plate_slice_4', '0.39'),
             'c898870': (('subhead/LR/text_L1', 'subhead/LR/text_R1'), '0.36'),
             'c38439': ('footer/button_2/text', '2.00'), 'c39088': ('footer/button_1/text', '2.00'), 'c41059': ('footer/button_2/text', '2.00')}.get(capture.name)
    scripts = 2 if screen in ('search_leagues', 'search_clubs', 'search_countries', 'request_leagues', 'request_question') else 0
    alone = [line for line in made.stdout.splitlines() if line.startswith('only in')]
    rows = [line.split() for line in made.stdout.splitlines()[1:-1] if not line.startswith('only in')]
    colour = [r[0] for r in rows if float(r[4]) > 0.5]
    texture = [r[0] for r in rows if float(r[3]) > 0.05]
    last = made.stdout.splitlines()[-1] if made.stdout else made.stderr
    ok = (built.returncode == 0 and 'unresolved %d, too wide 0, missing letters 0' % scripts in built.stdout and made.returncode == (1 if other or moved else 0)
          and 'paired %d of %d in the capture (ours %d); largest distance %s' % (quads - left_out, quads, drawn, moved[1] if moved else '0.0') in last
          and all(r[0].endswith(moved[0]) for r in rows if moved and float(r[2]) > 0.1)
          and len(alone) == len(other) and all(a.startswith(o) for a, o in zip(alone, other)) and not texture
          and (colour == dyed or len(colour) == dyed and all('emblem' in part for part in colour)))
    failed += not ok
    print('%s: %s\n  %s\n  colour differs: %s; texture differs: %s' % (screen, 'ok' if ok else 'FAILED', last, colour or 'nowhere', texture or 'nowhere'))
    if not ok:
        print(built.stdout[-500:], built.stderr[-500:], made.stdout[-1500:], made.stderr[-500:])
# The game plan: the captured quadrilaterals that have one of ours, all of the capture, all of ours; further parts that may differ.
man = r'/player_\d+/gmPlanPartsPosition_\d+/cmnIconPositionGmPlan(/overall)?$|/player_\d+/gmPlanPartsName_\d+/'
for screen, capture, frame, paired, quads, drawn, may in (
        ('plan_main', 'c13802', 84, 533, 626, 547, None), ('plan_tactics', 'c16538', 84, 577, 656, 577, None), ('plan_advanced', 'c27013', 28, 557, 640, 561, None),
        ('plan_formation', 'c30977', 84, 398, 491, 412, None), ('plan_support', 'c57705', 39, 615, 715, 636, man), ('plan_fluid', 'c681301', 63, 602, 685, 625, man),
        ('plan_presets', 'c689401', 79, 548, 624, 552, man + r'|/(positioning|containmentArea|attackingType|attackingArea)_value$'),
        ('plan_attack', 'c18294', 99, 333, 360, 338, r'/(enemy|player)_\d+/(enemy|player)Model$|/cursor_slice_4$|/selector/main/arrow_\d/'),
        ('plan_range', 'c20480', 65, 303, 324, 303, r'/(enemy|player)_\d+/(enemy|player)Model$|/slider/main/arrow_1/'),
        ('development', career / 'c28874', 40, 165, 418, 165, None),   # the panel alone; the ratings of the curves are the only whole numbers that give the captured lines
        ('development_talks', 'c351707', 12, 255, 713, 262, r'/p_teamRole/(d_personality_|influence_|teamRole_value)|/p_player/|headline'),
        ('promotion', last_stage / 'c102939', 400, 221, 221, 221, None)):
    with tempfile.TemporaryDirectory() as tmp:
        ours = os.path.join(tmp, 'ours.jsonl')
        built = subprocess.run([sys.argv[1], screen, '--frame', str(frame), '--jsonl', ours], capture_output=True, text=True, env=os.environ | {'PES_LANGUAGE': 'use'})
        made = subprocess.run([sys.executable, '-I', str(root / 'src/tools/ui_compare.py'), ours, str(club / capture) + '.jsonl',
                               '--all', '--limit', '0.1'], capture_output=True, text=True)
    lines = made.stdout.splitlines() or [made.stderr]
    rows = [line.split() for line in lines[1:-1] if not line.startswith('only in')]
    bad = [r[0] for r in rows if (float(r[2]) > 0.1 or float(r[3]) > 0.05 or float(r[4]) > 0.5)
           and not re.search(r'PlayerName$|button_\d/(text|padIcon)$' + ('|' + may if may else ''), r[0])]
    ok = (built.returncode == 0 and 'too wide 0, missing letters 0' in built.stdout and not bad
          and 'paired %d of %d in the capture (ours %d)' % (paired, quads, drawn) in lines[-1])
    failed += not ok
    print('%s: %s\n  %s\n  differs beyond the named parts: %s' % (screen, 'ok' if ok else 'FAILED', lines[-1], bad or 'nowhere'))
print('ui screens golden: %s' % ('FAILED' if failed else 'ok'))
sys.exit(1 if failed else 0)
