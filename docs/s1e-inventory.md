# S1e package A: the manager's career in the original game

Read on 2026-12-25. The plan is `docs/s1e-plan.md`. This file says what the original does, how sure we are, and which part of the career each change of post touches.

**Evidence marks.** **S** = static only: read in the IDA decompile, and the fields, constants and calls named here were found again in the machine code (`asm_check.py`, `asm_base.py`; rows marked guess in the seeds were not checked this way). **C** = agrees with captures of the running game. **E** = the original code was run in the emulator and compared. **L** = seen on the screen of the laboratory copy. This is the reading of package A with the corrections of the later packages; packages B to F have ported it, and what was compared since is marked in the text. "Guess" marks a meaning that was not read.

**Cross-platform note.** Windows (PES2021.exe 1.01.00) was used for everything: the functions decompile cleanly there and it is the authority for Master League. The PS4 reference gives no usable partner for the user's coach components (`ClubUserCoachComponent`, `UserCoachAgentComponent`: no type information found; the club-offer generator has only candidate matches). No PS4 statement is used here.

## 1. Calendar of the manager's career

| Day | Event | What happens | Evidence |
|---|---|---|---|
| 9 May, 7 November | 13 | club offers, class 1: one club of the own league | E |
| 13 June, 12 December | 13 | class 2: one club of the leagues of the own confederation on the same division level | E, C |
| 28 June, 30 December | 13 | class 3: renewal by the own club, one club of the own league, one club of another confederation | E, C |
| 30 June, 31 December | 26 | last day to choose a club offer; a chosen change of club takes effect as the game leaves the day | E, C, L |
| 1 July (not 2020), 1 January | 3, 6 | computer clubs change coaches; the change takes effect 0 to 9 days later | S, C |
| 4 August (not 2020) | 12 | national teams make offers; choice on the same day; it takes effect then | the offers E, the rest C and L (two appointments, one at each career of the laboratory) |
| every day | - | answer to the manager's own transfer request, end of offers past their date, moves that are due | S |

Dates were compared in all captures (`calev.py`).

## 2. Club offers (`0x140FA21B0`)

- Candidates come from the league tables; with several leagues all rows are sorted together by their position, so the order among clubs with the same position is the one the original's sort leaves. The own row is the starting point: the next `n` rows are taken, and when there are too few, the ones before it. One of them is drawn with one draw (Xorshift128). In class 1 the best stand first and `n` is 3: clubs placed below the own club. Otherwise the worst stand first and `n` is 2: clubs placed better, and for a leader the other leaders. A league without a match has position -1 in every row (its rows in the order of the club list) and counts as the worst.
- Left out: clubs whose offer is still open, the club of the last season record, derby opponents and rivals, and clubs of the same league while the new season has not begun.
- The renewal comes only when the winter window is over, the manager is not dismissed and the own club has no open offer.
- Message 0x3B. The offer stays open until the next event-26 day.
- **A chosen offer is agreed when the game leaves the last day, and the move is made in the same step, still with the old date** (corrected 2026-12-25: not in the next day's step). The other open club offers are closed. A chosen renewal changes nothing else. E and C: the changes of 30 June and of 31 December 2022.
- **A renewal that is not answered has no effect** (C: four captures over 30 June; the manager stays).
- **Captures:** 11 offers. Two renewals by the own club; the own-league clubs stand at places 2, 4, 2 and 2, the clubs of other leagues all at place 1, the place of the user's club. Place 4 fits as well: the club at place 2 already had an open offer. All 11 agree with the rule. With the draws of the log (13 and 28 June 2021) the port gives exactly the captured clubs. Club 1207 of 12 December 2021 can only be drawn while a club of the own league has an open offer: the one of 7 November, whose mail is gone by then.
- **Emulator:** 1,248 offer days with the manager at clubs of 26 leagues on eight captured states: clubs, order, mails and draws equal.
- **Own request** ("Transfer Request" in Manager Offers, L): the answer comes on the later of today + 10 days and 45 days before the next window. If the wished club is ranked better than the own club, the chance to be refused grows with the difference of the ranks: accepted when a draw below 100 is not higher than max(10, 100 - difference). Refusal: message 0x3C; otherwise the club makes an offer (0x3B). E (480 answers), the day of the answer S.

## 3. National teams (`0x140FA2D40`)

- On 4 August from 2021: the manager's present national team always asks again. His own country asks after enough time or by a rule with rank and one draw. For the confederations, one team each is drawn from a rank window that follows the rank of his club.
- In years after a World Cup qualification (year modulo 4 = 1) only qualified teams take part.
- When offers were open and none was chosen, the present post ends the same day and the nation gets a free coach. **This is the only way to give up a national team. No text of the game offers to resign from a club or a nation**; leaving a club means accepting another one.
- Club and national team can be held together.
- The squad (23 players, EditData +0x1798AC8) is chosen anew when the post changed. **All national teams choose their squads anew on the call-up days (event 21)**; in some years only the teams of some confederations do (corrected 2026-12-25; ten captured days equal). The replacement of injured players (0x141317150) exists but nothing reaches it.
- The offers E (384 days, with and without a post, 192 of them in World Cup years); the squads C; the appointment C and L; the end of the post S (the laboratory career shows it, section 10).

## 4. Dismissal (`MLUser_Dismissal` 0x141589B10)

| Scene | When | Evidence |
|---|---|---|
| 33 | end of the season, objectives missed | condition E (S1d), effect E |
| 149 ultimatum | from 2021, after round 5 of the league: points not above a limit of 7, 5, 2 or 0 by the club's rank class and its strength in the league | E |
| 150 saved / 151 dismissed | after round 6 of the same league: won / not won | E |
| 152, 153 | on 18 December (the day 14 days before event 6): poor objectives together with a bad place in the league | E |

What it does: it marks the manager as dismissed, empties the club objectives, removes the messages 0x54 to 0x57 and posts 0x58. A national post ends at once, with one draw for its new coach. E: the routine run on a captured career with both posts, every field equal (`manager_posts_test`, part 3). Not held: the flag +0x1795D3B and the season counter in bits 28 to 30.

**A dismissal does not end the career, and the manager keeps the club on paper.** Until he takes another club, the club's matches are simulated, and there are no scenes, reports or renewal. On 30 June and 31 December the game does not go on until an offer is chosen (text 18219646). S.

## 5. Computer clubs change coaches (`0x140FA1AF0`)

- For every country, in the order of the competition table: the first league with more than three rows in its table and at least two clubs left when the user's is taken out of the last three. The table is the current one, or the last finished one while the new season has no position yet. One of these clubs is drawn. The list is shuffled and three clubs are kept. They pass their coaches around in a ring, all on one day, today + a draw below 10.
- 1 July has no market in 2020; 1 January always has one. On 1 July the draws are the last of the day's step, right after those of the released players (C: probe 48's log; the replay from its generator state gives the captured ring and day).
- A free coach (for a club or nation left by the manager) is drawn evenly from all coaches without a team, the manager's own second record left out.
- The move: the club gets the coach with **his line-up record** (positions, slots, captain, tactics); the line-up is then chosen anew for the club's squad; the coach goes to the end of the list of the last 32 coaches; message 0x30 names the club he **leaves**, the coach and the day of the year. A move dated today is made in the draw's own step, later ones in the day's step after the clubs' transfers. A move past its day is dropped.
- **Captures:** 33 changes in 11 rings of three; coaches, positions, list and messages all follow (`coaches_test`). For 22 changes the table is known: all 22 clubs were among the last three. (Club 5206 of probe 70, earlier written here as an exception, was 16th of 18: one win each against the club level on points, and the worse goal difference in those two matches.)
- **L:** the news of early July 2022 reported such a move in the laboratory copy.

## 6. Coach of the year

Block at EditData +0x182D388: published and decided (coach, club, national team), the year, and the coaches of the last winners of the Champions League, the World Cup and the Club World Cup, each with a mark whether he is the user. All code is readable (45 functions); the unreadable body once counted against it (behind 0x140FD9990) belongs to a menu-flow class.

- **Every day:** a final of these three competitions notes the winner's coach.
- **Event 41, later years:** the user's title counts first (World Cup, Club World Cup, Champions League in this order), then a computer coach's World Cup or Champions League. The Club World Cup of a computer coach never counts. The notes are then emptied.
- **Event 41 in 2020:** from the computer clubs of the Champions League's group stage a short list by club ranking, ten places worse for a coach without the mark of Team.bin bit 672 (guess: a coach with his real name). The list is kept in a way of its own: the fourth club always joins the first three, later ones replace the first that is ranked below the head. The best three are taken: 50, 30 and 20 percent.
- **Event 42:** the decision is published and the year written.
- **Captures:** 2020 a computer coach (one the rule can give), 2021 to 2023 the manager; the notes of three finals (`coaches_test`).
- Read elsewhere: mail 16, the menus, and 0x1412F7180, which calls 0x132 of an unread interface when the manager has won (open, S1D-9).

## 7. What a change of post touches

### 7.1 Change of club

Order: the move is due → the club gets the manager's coach reference → `EventContractListener_ManagerJoins` 0x140FB9470 → club set-up (`Finance_UserClubSetup` 0x140EF9580), scouting, agents, sale object, coach component (0x140FACF60). The table was read first (S); since then two changes were run with the original's own code on full memory images (30 June 2022; 31 December 2022 with a national team beside the club), and every field the port holds, the generator and, on the second day, the scouts' block came out equal (E, `manager_posts_test` part 1). The rows whose last column names nothing in the port are still S.

| Part of the career | Treatment | Detail | In the port |
|---|---|---|---|
| User flag of the club (+0x41D) | rebuilt | old club: computer; new club: user | `Team::user` |
| Club job, club left, club of the setup | rebuilt | +0x1798AB0, +8, +0x1787AD4; +0x10 invalid | `club_job`, `manager_club` |
| National post | preserved | not touched by a change of club | `national_job` |
| Manager's history (10 rows for clubs) | extended | old row closed with today, new row opened; nothing is written when all rows are used | `job.clubs` |
| History per season and club (2,020 bytes each) | extended | one entry per season and club: a new one on 1 July and on the first day at another club (corrected 2026-12-25) | `job.season_club`, `job.previous_club` |
| Dismissal mark | reset | | `job.dismissed` |
| Series of wins and defeats | reset | all four counters | `streaks` |
| Counter of seasons (three bits) | preserved | the mask leaves it | none |
| Owner's objectives (100 rows of 44 bytes) | reset | the new club's are written by the daily cycle as at the start of a season; a change on 31 December replays equal | `objectives` |
| Two words +0x181C1A0, +0x181C1A8 | reset | meaning a guess: counters written after a user match | none |
| Followers | rebuilt | total of the new club, previous total 0 | `followers` |
| Own league, calendar type, first month of the season | rebuilt | August start or January start by the new league; every "this season" question depends on it | `season_month`, `august_start` |
| Index of the last own match | reset | so the old club's ultimatum cannot go on | `job.last_match` |
| 205 scene records | reset | as at the start of a season | `scenes` |
| Messages | preserved | 0x2D is added; no handler removes others | `messages` |
| Mailbox | preserved | no write found in the handlers read | `mailbox` |
| Season value and fans | rebuilt | from the new club | `finance` |
| Budgets | rebuilt | `Finance_InitBudgets`, **without draws** (corrected 2026-12-25) | `finance` |
| Training table (100 rows) and its second table (82 rows) | rebuilt | emptied, then new entries for the new squad with draws (889 and 871 in the two emulated changes; the other draws of the step are the search layers', the free coach's and the scouting day's) | `training` |
| Table of 100 rows of 20 bytes, 40 rows of 24 bytes | reset | meaning a guess: planned changes of training | partly `training_hold_key` |
| Contracts he follows (40 + 100 rows), their dates | rebuilt | emptied, then the new squad's contracts entered | `deals` |
| Loaned-out players of the new club | rebuilt | treated as part of the squad | `deals` |
| Open negotiations | reset | every live round is closed; the sale object is told | `deals` |
| Scouting targets (80) | partly preserved | a target stays when a live negotiation has the new club as buyer; the others go | `scout` |
| Scouts' reports and component data | reset | three records without a task, the 32 remembered players gone (E) | `scout` |
| Youth players of the old club | leave, and new ones come | those without an agreed deal leave; players who wait with a count of 0 come in by the rules of the season switch. In a career's first season these are 56 players who are there from its creation (S1E-7, done 2026-12-26) | `player_leaves`, `youth_list_intake` |
| Search layers of the agents | rebuilt | 550 draws | `agents.layers` |
| Calendar | rebuilt | the new league's kind of season; filled again on the first day | `calendar` |
| Squad meters and squad statistics | rebuilt | value of every player of the new squad, at most 100; then a row of 20 for each new youth player (40 rows; when full, row 0 is written over) | `squad_meter` |
| Squad history | rebuilt | a new list with the date and the present squad | none |
| Marks on all players (+0x13C bits 27, 28) | reset | | `Player` words |
| Marks on the new squad (+0x148 bits 17, 18) | reset | | `Player` words |
| Agents' and search object's own club | rebuilt | the club word | `agents` |
| Store of the digest screen (+0x1836AB8) | mostly reset | 40 squad values: entries of 3 and less stay | none, presentation |
| Pending events of players | reset by the next step | the daily step removes players who are not in the club | `player_events` |
| Matches of the club | rebuilt | the game reads the records of the present club | none: read from the match table |
| Left club | rebuilt | a free coach, a new line-up, message 0x30 | `coaches` |
| Squads, tables, results, awards, rankings, market of all clubs | preserved | no write in the handlers | everything else |
| Profile outside the career (counter 5, four stored records) | outside | lies in another object than the career | not planned (S2) |

### 7.2 National post

| | Taken or renewed (0x140FAD5F0) | Given up or lost (0x140FAD850) |
|---|---|---|
| User flag of the nation | user | computer |
| National job, last national team | new; previous team | invalid; the team left |
| History (10 rows) | new row | row closed |
| Squad | chosen anew by the next daily step when the team changed (C) | - |
| Message | 0x31; none at a renewal (corrected 2026-12-25) | 0x30 for the free coach |
| Friendlies (competition 56) | 12 matches of the nation at home on the international days, filed on 5 August (10, 6, 4 or none when a national tournament begins that day) (C, E) | stay until the next 5 August, which takes them away (C) |
| Club, objectives, budgets, training, scenes | preserved | preserved |

**Rules that read the post while it lasts** (all 401 callers of the one function that answers "which team is his" were listed by the kind they ask for, 2026-12-26; the other places that ask for the nation are screens): the national offers of 4 August (E), the call-up days and the stop on them (C), the friendlies (C, E), the condition of the opponent and the draws before his next match, whichever team plays (C), the line-ups with his national players, his nation's and their clubs' (E: 1,313 of 1,313 teams), and the notice before the last rounds of a cup (S, with a test).

### 7.3 Dismissal

| Part | Treatment |
|---|---|
| Club job, squad, budgets, training, scouting, scenes' records | preserved |
| Mark "dismissed" | set; ends with the next club |
| Objectives; messages 0x54 to 0x57; one flag (+0x1795D3B) | reset |
| National post | lost as in 7.2 |
| Own matches | simulated while the mark is set |

## 8. What this means for the port

1. **Three ways to ask for the user's club** exist: `manager_club`, `club_job` and `user_team()` (the first team with the user flag), used in about 28 files. With a national team two teams carry the flag, so `user_team()` could return the nation. Package E starts by giving every reader one question for the club and one for the nation. This changes no result today, and the references prove it.
2. One operation in one module performs a change of post. It calls the parts that already exist for the start of a career (budgets, training, squad meters, contracts), as the original does.
3. **Rules and decisions stay apart**, as with the scenes: the rules list the open offers and the last day to choose; a separate policy chooses. A played career has no policy and waits.
4. New in the career and in the save: national post, history rows, open offers with date and state, own request, dismissal mark, coaches of the clubs and free coaches, national squad.

## 9. Open points

| Point | Kind | Where |
|---|---|---|
| What the game does with 0x132 when the manager is coach of the year (0x1412F7180) | not read | S1D-9 |
| Meaning of a few reset words and of the second training table | guess | S1E-2 |
| A dismissal at runtime | not seen; the routine and the scene conditions ran in the emulator | S1E-6 |
| Digest store and profile records | presentation, outside the career | S1E-3 |

**Protected code:** none of the rules above needs a function that is not on the list of readable ones. The check followed all calls to depth 4 (up to 572 functions). It found one body that the award driver uses (behind 0x140FC7150, known since S1d) and one in the training rules (behind 0x141531250). Neither decides an offer, a change of post, a dismissal, the coach market or the national squad.

## 10. Laboratory copy: loading a career without a person

Tried on 2026-12-25, by agreement with the match-engine session. **It works.** A career save made under the normal account, copied into the documents of the laboratory account, is listed and loads. Keys alone led to the career home, to Manager Offers with its Transfer Request, to System > Save, and "Advance Time" ran several days in less than 40 seconds and came back without a question. The live saves and the original program were compared before and after and are unchanged; the laboratory account is back in its former state.

The save stands on 4 July 2022, so the national offers of 4 August are one month away.

**Two careers were then played by a script** (25 December 2026; `private-reference/s1e/drive.py`, one state of the career per stop, every match skipped, every scene with its first answer):

| Run | Career | What it shows |
|---|---|---|
| r1 | Liverpool, 27 June 2022 to 28 June 2023 | offer of Benfica taken on 30 June 2022 and carried out on 1 July; Germany's offer of 4 August 2022 taken; an offer of 31 December 2022 refused, nothing changed |
| r3 | Liverpool, 26 July 2022 to 21 August 2023 | Spain's offer of 4 August 2022 taken; change to Manchester B on 31 December 2022 with Spain kept; the national offers of 4 August 2023 left to pass: the national post ended |

Three full memory images (30 June, 31 December 2022, 1 January 2023) feed the emulator. A dismissal did not occur. No scene could be left or saved while it waited (HOST-3). The laboratory account, the live saves and the original program are back in or still in their former state (0 of 8 files different).
