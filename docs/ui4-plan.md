# UI-4: running the club

Roadmap: `docs/ui-study-2026-12-28.md` section 7. Conditions: the owner's approval of 28 December 2026. Begun 30 December 2026, session 149.

## 1. Accepted when

1. Every command of the career program is reachable by a screen of the original. The exception is `tactics` (UI-5).
2. The same transfer window by buttons and by typed commands gives the same career (fingerprints), as `menu_career` does for a month.
3. The limits of the menus (steps and ends of the bars, which entry is shown when, which clubs a list holds) are read from the program, not invented (UI-T1).
4. Every screen with a capture is within one pixel of it, or its differences are named.
5. Reference careers unchanged; full pass.
6. The user plays a transfer window through the screens.
7. Screens are counted strictly: fully working, partly, placeholder, unsupported.

## 2. How the count was made

On 30 December the original was walked through in the lab copy, career Anderlecht, 16 August 2020, one offer open: every page behind "Team Management", "Manager's Office" and "My Team Info", with its dialogs. Pictures: `private-reference/ui4/sheets` (`w.sh`). Layouts: `private-reference/ui4/tree`. Each value seen was looked up in the career.
"Has": the career holds or computes it. "Read": the state is there, the rule that turns it into what is shown is not read. "Missing": no state or no command.

## 3. The count

| # | Screen (layout) | Kind | Has | Read | Missing |
|---|---|---|---|---|---|
| 0 | Calendar between two stops | **built 30 December** | | | UI-P23 |
| 1 | Negotiations, six tiles (`negotiationMenu`) | **built 30 December** | date, both budgets, the lists | when a tile is closed | marks of something new |
| 2 | My Team, Other Teams, Youth Team (`negotiation`, 6 or 5 pages) | **built 30 December** (partly: UI-P24) | players, offers and terms, market value, contract, clubs in contact, transfer policy, season figures, abilities, positions, skills, role, personality | status line, the sports director's comment | marks of something new; development sheet (UI-P17) |
| 3 | The player's menu on it (dialog) | **built 30 December**, with the staff's letter after a deal | renew, sign, accept, renegotiate, end, transfer policy | which entry when | listed players (their page: row 8) |
| 4 | Offer conditions (`negotiationChange`): transfer, loan, renewal, new offer | **built 30 December** (partly: UI-P24; no capture of a loan or of a later round) | every term and its command; questions before it (`user_precheck`) | **steps and ends of the bars** (UI-T1), comment, "players available to negotiate" | |
| 5 | Choice of an exchange player (`playerListBase`) | **built 30 December** | players | who is offered | |
| 6 | Scouting instructions (`scoutSettingList`) | **built 30 December** | orders and players found | | marks of something new |
| 7 | A scout's order with the map (`scoutSetting`) | **built 30 December** | all six settings | which positions and areas | |
| 8 | Players to Watch, Listed Players, search results | **built 30 December** | players, menu of offers | | |
| 9 | Advanced Search: 15 conditions, their lists and dialogs, the wheel of clubs and countries, presets | **built 30 December** | all of it | | |
| 10 | Letter of the hours on the last day (`staffReport`) | **built 31 December** (exact in one capture; tried in the running game) | hours | the letter that the window is closed was not seen | |
| 11 | Training, Youth Team Training | **built 30 December** | style of each player | | |
| 12 | Choice of a training (`trainingSelect`), focused training | **built 30 December** | styles, points of an area, abilities, progress, arrows | | |
| 13 | Skill Training (`trainingSkillSettingsTeam`) and its members | **built 30 December** | all 41 skills (none is left out), days, requirements, players able to learn | | the staff's words at the first visit (UI-P24) |
| 14 | Club Account Balance and its details (`payment`) | **built 30 December** (five details; the other modes of the layout belong to other pages) | prizes, gate, transfers, salaries | broadcasting, sponsors, fan club, merchandise of the season | |
| 15 | Budget Settings | **built 30 December** | the seven choices are in the career's state | | the command |
| 16 | Budget Report (`budgetReport`) | **built 30 December** | | its lines and when it is open | |
| 17 | Management Career, four tiles | **built 31 December** | | | |
| 18 | Past Glories | **built 31 December** | titles of the last season | | titles of all seasons |
| 19 | Results and Squad List by season | **built 31 December** | this season | | seasons before |
| 20 | Favorite Players (eleven) | **built 31 December** | players | what "registered" does | the list |
| 21 | Manager Offers, acceptance, transfer request with choice of a club (`offerList`, `offerAccept`, `teamSelectSingle`) | **built 31 December** | offers, request, both commands, squads, strengths | | |
| 22 | Player Status, three pages | **built 31 December** (exact in three captures) | national call-ups, injuries, movements | "Help" (UI-P24) | bans: the career has no cards (UI-P24) |
| 23 | Team Role List (`teamRoleList`) | **built 31 December** (exact in four captures) | roles, their players and levels, who is in line for one; save version 46 | | |
| 24 | Edit Player Number (`editUniformNumberSet`) | **built 31 December** (exact in three captures) | the numbers of the files and the rule for who joins, both exact; the exchange; the command `shirt`; save version 45 | "Player Info" from here | the numbers in national teams (UI-P24) |
| 25 | Club Performance, menu | **built 31 December** (menu and Player Results exact in three captures) | competitions entered, a player's figures | | statistics by month (need the match's statistics: UI-6 and the match engine) |

**Together:** 25 screens of the first level, about 40 with their sub-pages, 15 kinds that do not exist yet. Of what they show, the career has the larger part. **Missing in the career are six things** (releasing a player was the seventh, built 30 December): changing a shirt number, the budget settings as a command, listed players, favourite players, titles and squads of past seasons, and what the manager has already seen. The last four need a place in the save: one change of the format (version 42), together with "explained once" (UI-P20).

The greatest part of the reading is in rows 2, 4 and 9: the director's comments, the bars, the search.

Seen on the way: the first mail counts as read when the page opens, and marks stay until it is left, as built (a guess of UI-P14, now confirmed). A dialog with only "OK" is left by confirm, not by return.

## 4. Order and hours

Hours of the session's work, from the pace of UI-3 (known page 10 to 20 minutes, new kind 30 to 50, a missing value more).

| Step | Rows | Hours |
|---|---|---|
| 1 Negotiations: tiles, lists, menu, offer conditions, exchange | 1 to 5 | 3 to 4 |
| 2 Scouting, watched and listed players | 6 to 8 | 1 |
| 3 Search | 9 | 1.5 to 2 |
| 4 Training | 11 to 13 | 1 to 1.5 |
| 5 Money | 14 to 16 | 1 to 1.5 |
| 6 The manager: offers, history, favourites | 17 to 21 | 1 to 1.5 |
| 7 The club: status, roles, numbers, performance | 22 to 25 | 1 to 1.5 |
| 8 The missing commands and save version 42, deadline day | 3, 10, 15, 18 to 20, 24 | 1.5 to 2 |
| 9 Closing: transfer window as a test, play test, documents, full pass | | 1 to 1.5 |
| **Together** | | **12 to 16.5** |

The estimate of 29 December (13 to 18 hours, with the calendar) stands. Uncertain: how the director chooses his comment, and "Special Search".

**Not part of UI-4:** the game plan (UI-5), statistics by month, rankings, titles, transfer news, other teams, system settings (UI-6), diary and news (S1D-8), 3D players, sound, movements of the pages (UI-6).
