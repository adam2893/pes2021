# UI-5: the game plan

Roadmap: `docs/ui-study-2026-12-28.md` section 7. Conditions: the owner's approvals of 28 and 31 December 2026. Begun 31 December 2026, session 149, branch `ui-5`. Estimate: 6 to 9 hours (`docs/ui3-plan.md` section 6), made before the original's page was walked through.

## 1. Accepted when

1. Everything the original's page "Game Plan" of a career lets the manager change is changed by our page: formation, instructions, eleven and bench, positions, takers and captain, the support settings, the stored plans. What is missing is named and registered.
2. The rules behind it (which positions a place on the pitch allows, what a formation from the list contains, what an instruction may be combined with, team spirit, the choice by ability or form) are read from the program, not invented.
3. Every change can also be typed, and the same changes by buttons and by commands give the same career (fingerprints).
4. A changed plan is kept by saving and loading and reaches the match interface (`match::Setup`).
5. Every sub-page with a capture is within one pixel of it, or its differences are named.
6. Reference careers unchanged. If a rule of the career itself turns out to depend on the page (S1E-4a, S1E-10), it is registered for the next migration, not slipped in.
7. The register's items that name this stage are settled: S1E-4a (unknown byte), S1E-10 (line-up setting), S1B's `tactics` command without a screen.
8. The user makes a game plan by the screens and plays on with it.
9. Counted strictly, as in UI-4: fully working, partly, placeholder, unsupported.

## 2. The count (original walked through on 31 December 2026, lab copy, Anderlecht, August 2020)

Fifty captures `private-reference/ui4/cap/c13802` to `c84826`; pictures `private-reference/ui4/sheets/g07` to `g31`. Layouts `gamePlan` and `gamePlanAnime`. The original's classes are named in its own type information (`matchPlan::…`), one for each row.

| # | Sub-page (class) | What it changes | Has | To be read |
|---|---|---|---|---|
| 1 | Frame, pitch, substitutes, five tiles (`Base`, `MainMenu`, `Pitch`, `PitchSubstitute`) | | players, positions, ratings, portraits, captain, form, stamina | place on the picture, name of the formation, team spirit, heat map |
| 2 | Preset Tactics (`TacticsPlan`) | Fluid Formation on or off | three formations of a block | which formation is which, what "on" copies |
| 3 | Formation Change (`TacticsFormation`, `TacticsSelectFormation`) | formation | | the list and its places |
| 4 | Attacking and Defensive Instructions (`TacticsConcept`, moving pictures `TacticsConceptAnime`) | seven switches, sliders | values | which switch is which, ends of the bars |
| 5 | Advanced Instructions (`TacticsTeamTactics…`) | two for attack, two for defence, some with a player | codes, `option_allowed` | names and order of the list, the choice of a player |
| 6 | Tutorial of the first visit (`TutorialFlow`) | | | when it is shown |
| 7 | Team Sheet / Edit Position (`SelectPositionEdit`) | exchange of two players, dragging a place, choice of a position | exact line-up repair | zones of the pitch, marks of fitting partners, preview |
| 8 | Player Details, four pages (`ParameterDetail`, `ParameterAbility…`) | | all values (UI-3) | |
| 9 | Player Settings (`SelectSetPlay`, `SelectCaptain`, `SelectSetPlayKicker`, `SelectSetPlayOverLap`) | captain, six takers, players to join the attack | all but the last | ability shown per role, limit of the last |
| 10 | Support Settings (`SupportSetting`) | Auto-Select Lineup, five automatic settings | the choice of an eleven (`auto_lineup`) | where the settings live, which mode each word means |
| 11 | Simple Settings (`EasyMemberSelect`, `EasyTacticsSelect`) | line-up and one of the ready-made styles | | contents of the styles |
| 12 | Data Management (`DataManage…`) | stored plans, "Default" | | what a stored plan contains |

**Not part of UI-5:** the page during a match, marking (`SelectMark`, only against an opponent), the national team's plan before a call-up exists, sound, movement between pages (UI-6), what a tactic does in a match (match engine).

## 3. Order of work

1. Read the classes; name them; settle the open bytes.
2. Rules and commands in `src/game/ml` with tests, then typed commands.
3. Frame and pitch (row 1), then rows 7, 9, 3, 4, 5, 2, 10, 11, 12, 8, 6.
4. Comparison by buttons and by typing, comparison with the captures, closing as in UI-4.


## 4. Result (31 December 2026)

| # | Sub-page | State | What is missing |
|---|---|---|---|
| 1 | Frame, pitch, substitutes, tiles | partly | team spirit and heat map (UI-P26) |
| 2 | Preset Tactics | complete | |
| 3 | Formation Change | complete | |
| 4 | Attacking and Defensive Instructions | partly | the figures' kit colours (UI-P28) |
| 5 | Advanced Instructions | partly | marking an opponent, which needs a match (UI-P29); the mark "New" (UI-P27) |
| 6 | Explanation of the first visit | complete since UI-6 (1 January 2027) | (UI-P27) |
| 7 | Team Sheet / Edit Position | complete but for row 1's gap | |
| 8 | Player Details, four pages | complete | |
| 9 | Player Settings | complete | |
| 10 | Support Settings | complete as settings | what they do in a match belongs to the match engine |
| 11 | Simple Settings | complete | |
| 12 | Data Management | partly | the button of the heat map (UI-P26) |

Seven complete, four partly, one not built, no placeholder (at the end of UI-5). **Corrected on 1 January 2027:** the count left out the page "Copy Preset Tactics" and the windows after saving, loading and before overwriting; both were missing then and are built in UI-6. "Help" is missing on every page of the program and is not counted here again.

The estimate also named a player's two pages "Offensive Tactic" and "Defensive Tactic". They stay a placeholder (PH-6, UI-P16) until the migration that brings the use of the players for the tactics (S1b-M4).

Acceptance: 1 met but for the named gaps. 2 met; the 22 formations come from the program's tables. 3 met (`menu_game_plan`, 19 stops). 4 met (`career_view`). 5: nine pictures pinned with counted gaps, the other pages compared in walks through the career; the differences are named. 6: see the verification log. 7 met (S1E-4a, S1E-10, command `plan`). 8 is the owner's test (`docs/playtests.md`). 9 this table.
