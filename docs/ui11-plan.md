# UI-11: League and Cup

Roadmap: `docs/interface-audit.md` section 7. Begun on 2 January 2027, branch `ui-11` on top of `ui-10`. Register rows: UI-A4, UI-A5, UI-A16 (the reports between two days, for these modes), UI-A2 ("Uniform Ratings" has its place here), PH-1.

## 1. Accepted when

1. "League" and "Cup" lead by buttons from the main menu through the choice of the competition, its rules where they may be set, the general settings, the choice of the team or of the participants, and the groups or the bracket where the original shows them, to the mode's own main menu.
2. A league season and a cup to the final can be played or skipped by buttons. Tables, draws, brackets and dates come from the competition code the careers already use and its tests; nothing of it is written twice.
3. Which parts of a day run follows the original's own rule by kind of mode: no transfers, no finances, no development, no objectives, no messages of a manager. An automatic test shows that a whole league season changes none of these.
4. The champion, the relegated and the promoted clubs of a league and the winner of a cup are shown as in the original, and what the original does after the end is done (next season, or the end of the mode).
5. Several participants: each with a team of their own, their matches in the original's order, in both modes.
6. Saves of both modes in the original's places for them, separate from the careers; loading one leads into its main menu. A damaged or a wrong save is refused with a message.
7. The match itself comes from the stand-in (placeholder PH-1), and the program says so where the result is shown.
8. Careers stay identical: the reference careers' results do not change.
9. Pages are compared with captures of the running original; what was read but not seen is said so.
10. Full pass green, play test by the user, the user's word for the merge.

## 2. What the original does (read on 2 January 2027; Windows program)

| Part | Rule | Evidence |
|---|---|---|
| Kind of mode | the mode table gives League the kind 8 and every cup the kind 7 (Master League 9, Become a Legend 10); the licensed cups have mode numbers of their own | table read |
| Data of a League | one person: every competition of the world, as in a career; several: the competitions of the chosen country only, without promotion and relegation | decompiled |
| Data of a Cup | only the chosen competition; its squads get new numbers of players | decompiled |
| A day | the same day driver as in a career; the parts of a career stand behind the kind | decompiled |
| General settings | level, minutes, number of participants (1 to the number of teams, at most 32), injuries on or off, loss of stamina on or off; the last two and the number are fixed once begun | decompiled |
| Order of pages | see the flow files `League_*` and `Compe_*` | read |

## 3. Cross-platform coverage

Windows only so far: the functions are ordinary code and read clearly. The PS4 program is asked where a Windows body is relocated and not listed.

## 4. State (2 January 2027)

| Point of section 1 | State |
|---|---|
| 1 menus from the choice to the mode's menu | built: League (27 leagues and the KONAMI League), Cup (nine licensed cups and the KONAMI Cup), rules, kind of card rules, general settings, participants, teams, groups and bracket with exchange, other team and lot |
| 2 played by buttons with shared competition code | built; the rules of cups and leagues stand in `src/game/` and are the careers' own |
| 3 no career parts in a day | test `competition_mode`: after a season of a League squads, budgets, contracts, age, growth, morale, news and mails are as before; only results, tables, calendar, condition, line-ups and rankings change |
| 4 the end | champion, clubs that go up and down, next season; a cup stays in its menu with the place reached |
| 5 several participants | built; the pages of two people whose teams meet are not seen (UI-L2) |
| 6 saves | places of their own for both modes; damaged, cut off and other modes' files refused (test `menu_modes`) |
| 7 stand-in named | yes, in the title of the window |
| 8 careers identical | yes, full pass s169b: every reference career the same |
| 9 compared with captures | see FINDINGS, entry of 2 January 2027; not seen in the original: the pages of a round in the AFC Champions League, the draw of its quarter-finals, menus of the American and the Asia-Oceanian cup |
| 10 pass, play test, the user's word | pass s169b green (283 of 283 tests), play test passed (11 of 11), merge approved in advance under these conditions; **closed on 3 January 2027** |

Pages between two days: of the twelve the Master League never shows, League and Cup can reach one, the draw of the quarter-finals of the AFC Champions League. It is built.
