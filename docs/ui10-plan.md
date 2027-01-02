# UI-10: matches outside the career

Roadmap: `docs/interface-audit.md` section 7. Begun, built, tried by the user and merged on 2 January 2027 (branch `ui-10`). Register rows: UI-A1, UI-A2, UI-A3 (the side choice only), UI-P11 (Save Team Data), PH-1.

## 1. Accepted when

1. "Local Match" and "Local Match (UEFA EURO 2020)" lead by buttons from the main menu through the side choice, the question about the live update, the choice of both teams and the match menu to kick-off, and back to the match menu or the team choice with a result.
2. The side choice follows the original's rules: the main controller at home or away, further controllers also in the middle, one coach a side, the preset of each controller.
3. The team choice lists the same leagues and teams in the same order as the original; "Random" draws by the original's rule.
4. The match menu shows both clubs and both elevens; General Settings, Stadium, Strip, Game Plan, Camera Settings and System Settings open and keep their values with the original's defaults and limits. Each value that has no effect before the match engine says so in the register.
5. "Random Selection Match": categories, draw and trade rounds follow the program's own rule, tested against it with recorded inputs or, where none can be recorded, by a second reading.
6. "Save Team Data" writes the own team of a career; Local Match loads it and refuses what the original refuses.
7. In a career the match day opens the same match menu.
8. The match itself comes from the stand-in (placeholder PH-1), and the program says so where the result is shown. No career changes by it: the reference careers stay identical.
9. Pages are compared with captures of the running original; what was read but not seen is said so.
10. Full pass green, play test by the user, the user's word for the merge.

## 2. What the original does (read on 2 January 2027; Windows program)

| Part | Rule | Source |
|---|---|---|
| Order of pages | sides, rights check, live update question, teams, competition design, match menu, match setup; "Random" teams go to the categories instead | flow files `Exhibition_*`, `RandomSelection_*`; seen on screen |
| Side choice | eight rows; row one cannot stand in the middle; a new controller comes in in the middle; coach once a side; confirm is refused while another controller than the main one presses it | page and row read; seen with one controller |
| Match menu | seven entries: Strip, Stadium, Kick Off (chosen at the start), Game Plan, General Settings, Camera Settings, System Settings; "Return" asks before it leaves | read; seen |
| Loading page | "Game Tips": headline, text, changes by itself | seen |

## 3. State

Built on 2 January 2027, branch `ui-10`. Each point of section 1:

| Point | State |
|---|---|
| 1 | Built; test `menu_local_match` walks both ways by buttons |
| 2 | Built by reading; eight controllers only in the automatic test, one seen in the original |
| 3 | Built; lists and "Random" by reading, lists compared with the lab |
| 4 | Built; what has no effect yet: register UI-A1 |
| 5 | Built by reading, second reading by the lab's example; order of the squad and shirt numbers: register UI-A2 |
| 6 | Built; the refusals are read in part: register UI-P11 |
| 7 | Built; test `menu_match_day` compares a career by buttons with the same career typed |
| 8 | Stand-in named on every page with a result; careers without a person unchanged (passes s167b and s168a) |
| 9 | Captures of 2 January 2027; the loading page's ring corrected by a capture |
| 10 | Closed on 2 January 2027 within this scope: pass s167b green on the branch, pass s168a on the merged tree, all ten tasks of the play test passed, merge approved by the user. Everything registered as limit or as waiting for the match engine, graphics, sound or play by several people stays open |
