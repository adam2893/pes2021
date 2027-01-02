# Integration of the three development streams

Who keeps it: the graphics session (agreed by all three, 2 January 2027). Requirement: the project owner, 2 January 2027. Branch `integration`, worktree `.claude/worktrees/integration`. It is for joint tests only: nothing goes from it into master. Each stream goes into master by itself, after its full pass, its play test and the project owner's word.

## How it is kept

- Taken in whenever a stream pushes a state that builds and passes its own tests; the heads stand in the table below. A conflict that is more than both sides added is solved by the owner of the file.
- After each taking-in: build, `src/tools/light_checks.sh`, the joint tests below. One heavy job at a time. The full pass is not run here.
- Each stream takes master into its branch after every merge into master.
- One program: `pes_host` of this worktree (`build-opt/pes_host`).

## What it holds (3 January 2027, 01:00)

| Stream | Branch | Commit | State |
|---|---|---|---|
| master | `master` | `ea0b8343` | accepted; interface up to UI-10, match engine slices A to C, no graphics |
| interface | `ui-11` | `8bc80154` | League and Cup, licensed cups to the final, the hook of Local Match; play test passed, its last full pass runs |
| match engine | `worktree-me-slice-d` | `89c06f52` | two whole teams from a setup, computer players; not accepted |
| graphics | `graphics` | `443d4d4e` | players, kits with textures of their own and painted ones, faces of their own and built ones, stadiums, television camera; demonstrations A and B passed, not merged |
| Windows | `windows-fixes` | `6f0d814e` | preliminary |
| resource guard | `guard-budgets` | `c5440cc1` | installed on the machine since 3 January, 01:03; not in master |

What each stream has of the accepted master in its own branch:

| Branch | Newest master in it | Missing |
|---|---|---|
| `graphics` | `69600327`, merge of UI-10 | records only (`ea0b8343`) |
| `ui-11` | `109f9c1b`, the last commit of UI-10 itself | only the merge and that record |
| `worktree-me-slice-d` | `f084de38` | nothing |

None of the three has unaccepted work of another; that meets only here.

## The shared joints

| From | To | Joint | State |
|---|---|---|---|
| interface | match engine | `match::Setup` (`src/game/match/match_interface.h`) | filled by Local Match, League, Cup and careers; Local Match also says kits, ball, grass, controllers, coach and injuries |
| match engine | interface and career | `match::Report`, checked by `report_fault` | given by the stand-in only. Cards have no field yet |
| `match::Setup` | match engine | abilities by `traits_of`; `TeamSheet` from formation and tactics | works since `89c06f52`: `teams_of` (`match/setup_teams.h`). Not yet: the chosen level, the form of the day, the captain, the coach's changes |
| `match::Setup` | graphics | `lineup_of` (`src/platform/match_scene.h`) | clubs, players, chosen kits, stadium, hour and weather. The ball too. Not yet: the length of the grass |
| match engine | graphics | `Practice`, read only | works: every frame is drawn from the match's own state |
| graphics | the window of the menus | a page's `stage()`, a `scene::Scene` | works |
| interface | the running match | `CareerSession::shown_match`, option `--unfinished-match` (`MenuApp::Options::show_match`) | works for Local Match, EURO 2020 and Random Selection. The wiring is on this branch only, until UI-11 is in master |

Rule: no stream keeps players, teams, kits or match data of its own beside these. The number of a man is 11 times his side plus his place in the formation.

## What works together and what does not

Each row is one step of the whole way of a match.

| Step | State |
|---|---|
| Choose teams, rules, stadium, time and weather in the original's pages | works |
| A complete setup of the match | works |
| The engine plays the chosen teams | works: formation, tactics, instructions and every man's abilities come from the setup |
| The picture shows the chosen teams | works, in the chosen kits; one team of the files (5392) has no kit pictures at all |
| The match runs inside the menus' window | works, from the kick-off of Local Match, with the option |
| Kick-off, throw-ins, goal kicks, corners, fouls, cards, score, clock, half time, end | not built (match engine, slice E) |
| A report of a real match; career, League and Cup go on with it | only with the stand-in |
| Menus during a match, pause, substitutions | not built |
| Sound | not built |

Until slice E the demonstration is called unfinished on its page and gives no report. It is offered only with the option; careers, League and Cup never use it.

## Dependencies, incompatibilities and who solves them

| Id | What | Who | When |
|---|---|---|---|
| IN-1 | Both teams, formations, tactics and the abilities of all 22 men from the setup | match engine | done (`89c06f52`), wired here |
| IN-2 | Local Match hands its setup to the demonstration; kits, ball, grass, controllers and coach in the setup | interface | done |
| IN-3 | The page with the running match; the window draws it behind the page | graphics | done |
| IN-4 | Kits painted from patterns and colours (PH-G7) | graphics | done |
| IN-5 | The chosen kit of each side | graphics | done. The goalkeeper's kit is not chosen in the setup; always his first |
| IN-12 | The length of the grass in the picture (the chosen ball is shown since 2 January 2027) | graphics | with the stage on the grass |
| IN-6 | Rules of the match, clock, score and a real report | match engine | slice E |
| IN-7 | League, Cup and careers use the real match | interface, with the match engine | after IN-6 |
| IN-8 | The match view needs about 2 GB in the window (1.85 to 1.96 GB, steady). The 3.3 to 4 GB seen first came only from measuring without a window, where the card's memory was never given back; repaired | graphics | done; smaller with GR-1 |
| IN-9 | Form, fitness, substitutes, weather on the pitch, length and level are in the setup and the match does not use them | match engine | slices D and E |
| IN-10 | Loading a match stops the window for some seconds, as the work is done in the page's own step | graphics | with GR-1 |
| IN-11 | Master with UI-9 to UI-10 in the match engine's branch | match engine | done |

## Joint tests

| Test | What it shows | Last result |
|---|---|---|
| `menu_local_match` | Local Match by buttons, with the stand-in | see the log below |
| `match_scene_golden` | the picture follows the engine's state and does not change it; a setup decides who is drawn | see the log below |
| `match_demonstration_golden` | one setup, engine and picture in the menus' window | see the log below |
| `local_match_shown` | by buttons from the main menu through Local Match to the running match with the chosen clubs and kit, and back without a result | see the log below |
| Setup of Local Match, match engine, `report_fault` | the whole way back | waits for IN-6 |

## Log

| Date | What was taken in | Build and tests |
|---|---|---|
| 2 January 2027 | the six heads above; conflicts in the obligations, CLAUDE.md, the tests of the tools and the incident report, all of them both sides added | layers 1,217 files, 0 faults; names 3,248, 0 gaps; built |
| 2 January 2027 | graphics `d4ca54aa`: the running match in the menus' window | joint tests 10 of 10: `practice`, `menu_window`, `menu_renderer`, `menu_start`, `random_selection`, `menu_local_match`, `menu_match_day`, `television_camera_unit`, `match_scene_golden`, `match_demonstration_golden` |
| 2 January 2027 | the match engine's teams from the setup and the lasting mathematics (`89c06f52`), `ui-11` with the hook of Local Match, graphics `760ea94a`: near limit of the television camera, chosen kits and ball | joint tests 11 of 12; the twelfth was a bound of the check (a foot lifted 16 cm in a fall), corrected. All 49 grounds photographed from the television camera: no stand stands in the way |
| 2 January 2027 | graphics `4ac49b78` | `29e809c7`: `match_scene_golden`, `match_demonstration_golden`, `local_match_shown` 3 of 3; packed as demonstration C (`docs/playtests.md`) |
| 2 January 2027 | Windows, the same state of the sources: all nine recorded matches frame by frame | 80,461 states equal on Windows and Mac, no difference (WIN-1) |
| 3 January 2027 | master `ea0b8343`, `ui-11` `8bc80154`, graphics `443d4d4e` (built faces) | `dbefc273`: joint tests 12 of 12; 300 pictures of 2560 x 1440 at 52.5 a second; packed as demonstration C |
