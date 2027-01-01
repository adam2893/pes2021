# UI-6: the start of a career, and the rest

Roadmap: `docs/ui-study-2026-12-28.md` section 7. Draft of 31 December 2026, session 149, written while UI-5 waits for its test; work begins on branch `ui-6` after `ui-5`. Estimate: 8 to 12 hours of work (`docs/ui3-plan.md` section 6), made before the count below.

## 1. Accepted when

1. A new career can be started by the original's pages with every setting the career rules read, and equals the same career started by a command (fingerprint).
2. Every entry of the career menu and of a competition's question is counted strictly as fully working, partly supported, placeholder or unsupported; a listed omission is not a finished page.
3. Pages open, close and turn with the original's movements in the original's time: of each kind of movement several pictures are captured and compared piece by piece (UI-P10).
4. Blur (UI-P4), windows of other shapes (UI-P5), the question before leaving and the settings of keys (UI-P6), languages (UI-P14) and "Help" with the explanations of a first visit (UI-P27, assigned 31 December) are built, or named with their reason.
5. Pages with a capture are within one pixel of it, or their differences are named.
6. Reference careers unchanged. What needs a rule the career lacks is registered for the migration, not slipped in.
7. The user starts a career and plays its first weeks without a typed command.

## 2. The count before the work (superseded by section 4)

What the program answers with "is not available in this program yet" on 31 December 2026 (from `src/game/menu/career_menu.cpp`, `src/platform`):

| Group | Entries | Notes |
|---|---|---|
| Main menu, Master League | "New" | the start of a career |
| Going on | "Participant Settings", "Proceed to Match in Coach Mode" | need a played match (match engine) |
| Team Management | "National Teams" with its "Game Plan" and "Edit Squad Number", "Club Team" | the choice of a national squad has no command either (S1E-9) |
| My Team Info | "Info on Entered Competitions", "Player Records" | shown to managers of a national team |
| Database | "Team Info", "Transfer Market News", "Individual Titles", "Club Ranking", "National Team Ranking" | which values the career keeps: to be counted |
| System | "Auto-save", "Save Team Data", "General Settings", "Import a myClub Player" | the last one needs Konami's server: unsupported |
| A competition's question | 11 of 12 entries | tournament tree, group tables, scorers, assists, regulations, titles, team of the season, players, play-off results (UI-P15) |
| Career menu's panels | diary, news, ranking | texts and 3D pictures (S1D-8, graphics milestone) |
| Player | "Development Sheet" (UI-P17), "Offensive Tactic", "Defensive Tactic" (S1b-M4), "Team Role Effect", "Add to Listed Players" (UI-P16) | the two tactic pages wait for the migration |
| Game plan | heat map and team spirit (UI-P26) | wait for the migration |

Also assigned: UI-P12 (rest), UI-P19, UI-P21 (lost key presses), UI-P24, UI-P25, UI-P28.

## 3. Order of work

1. Walk through the start of a career and the missing pages in the lab copy; captures; count the values each page needs and mark those the career does not keep.
2. The start of a career.
3. Movements of the pages, because every later page uses them.
4. The database pages and the competitions' question.
5. System pages: settings, keys, languages, automatic save, the question before leaving, blur, window shapes.
6. "Help" and first visits; the leftovers of the register.
7. Comparison by buttons and by typing, closing as in UI-5.

## 4. The strict count (1 January 2027, on `ui-6`)

**How it was counted.** The original's flow files name every page and which page leads to which. Starting from the career's main menu, only the events its entries really send were followed (its own table of entries), and the other modes were left out: 207 pages. The state of each was set by hand from the code and the register; the lists are `private-reference/ui6/dev/strict.py` and `count.py`. The pages of a new career are reached from the main menu of the game and are counted below on their own.

- **Fully working:** opens, shows and does what the original's page does; differences are at most those of a pixel or named as harmless in the register.
- **Partly:** opens and works, but something named in the register is missing.
- **Not there:** the program says that it is not available, or the way to it is missing.
- **Never appears:** in the flow files, but skipped by a condition in the Master League, or no button or row leads there.

| Entry of the menu | Pages | Full | Partly | Not there | Never | What is missing |
|---|---|---|---|---|---|---|
| The menu itself | 1 | | 1 | | | texts of diary and news, 3D pictures, marks of something new (UI-P11, S1D-8) |
| Next, Skip Match, Skip One Hour, Proceed To Next Season | 21 | 7 | 2 | 3 | 9 | films before a first matchday (UI-P30), story scenes without picture (PH-7), limits of the calendar (UI-P23) |
| To Next Match, Coach Mode, Participant Settings: match menu, sides, keys | 7 | | | 7 | | the match (match engine) |
| System settings, reached from there and from "Options" | 25 | 1 | 1 | 23 | | camera, controls, sound, brightness, users, ports (UI-P6); four pages of languages that our installation does not show (UI-P14) |
| Game Plan | 1 | | 1 | | | team spirit, heat map (UI-P26), marking (UI-P29) |
| Negotiations | 27 | 19 | 7 | 1 | | comments, share of a resale (UI-P24); legends of myClub need Konami's server |
| Training, Skill Training, Youth Team Training | 8 | 6 | | | 2 | |
| Edit Player Number | 2 | 2 | | | | |
| National Teams, Club Team, their numbers and records | 23 | | | 23 | | the squad of a national team has no rule and no command in the career yet (S1E-9) |
| Schedule | 2 | 1 | 1 | | | UI-P13 |
| Squad List | 2 | | 2 | | | tactic pages (S1b-M4), nicknames, 3D player (UI-P16) |
| Player Status, Team Role List | 2 | 1 | 1 | | | bans (the career has no cards) |
| Club Performance with the competitions entered | 15 | 8 | | 6 | 1 | statistics of the club and of the players: grey in the original until a match that was played gave some; ours stay grey (match engine) |
| Club Account Balance, Budget Settings, Budget Report | 11 | 11 | | | | |
| Management Career | 20 | 12 | | | 8 | |
| Favorite Players, Mailbox | 2 | 1 | 1 | | | UI-P14 |
| Competition Info | 13 | 10 | 3 | | | split rounds, groups of the Asian cup, some categories (UI-P15) |
| Team Info, Transfer Market News, Individual Titles, both rankings | 17 | 15 | | | 2 | |
| Save, Auto-save, General Settings | 6 | 6 | | | | |
| Save Team Data, Import a myClub Player | 2 | | | 2 | | a mode this program does not have; Konami's server |
| **Together** | **207** | **100** | **20** | **65** | **22** | |

Of the 185 pages that can appear, 100 work fully, 20 partly, 65 are not there. Of those 65, 36 belong to the match, its statistics and settings that mostly matter with it, 23 to national teams, 3 are films; three are single pages.

**The start of a career** (from the main menu, 31 December): kind of line-up with its notice, choice of the club, choice of a league, choice of the manager with his settings, General Settings, the last question: all there; the manager's figure is a 3D picture and missing (graphics milestone), so his page counts as partly.

**The twelve entries of a competition's question:** all twelve open their page (UI-P15 for what they lack).

## Closing (1 January 2027)

The user's play test passed (eleven tasks, `docs/playtests.md`), pass s162a on `cdd1e4c8` is green, and the user approved the merge. **What is accepted is this stage, not the interface as a whole.** The count of section 4 covers the Master League from its main menu; it does not cover the other modes of the main menu, the editor, the options or the pages of a running match. Those are counted in the audit of the whole interface (`docs/interface-audit.md`), which the user asked for before UI-7.
