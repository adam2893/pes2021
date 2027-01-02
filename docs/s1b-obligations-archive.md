# Archive of the S1 obligations register (closed 2026-12-26)

> **Nothing in this file is outstanding work.** It is kept as evidence: the text of the register from session 118 to session 148, unchanged below the line except that the match engine's table moved to the register. Words such as "open", "mandatory", "M" or "awaiting approval" describe the day a line was written. What is really open is in `docs/s1b-obligations.md`, and only there.

## What became of the lines that still read as open

Checked against the code and the closing reports on 2026-12-26 (S1b, T7, S1c, S1d and S1e are closed milestones).

| Line in this archive | State on 2026-12-26 |
|---|---|
| Rows T7, S145-2, S145-3, S1b-C2, S1b-C3, RANK-1, T7-L2, D2, S1b-D1, S1b-E1, S1c-D2, S1D-1 to S1D-6, S1D-12, S1E-1, S1E-7 | done and merged |
| Rows S1b-C1, T7-L1, S1D-6 (date of one contract), S1D-12 (passed dates), S1E-5 | accepted limits: register, section 6 |
| Rows HOST-1, HOST-3, FL27-1, S1D-7 to S1D-11, S1E-2 to S1E-4, S1E-6, S1E-9, S1E-10, S1b-M1, S1c-V1, T7-L3, ME-A1 to ME-A14 | open or accepted, carried into the register under the same id |
| Row S1E-8 popularity awards | done and merged on 2026-12-26 (references ag8, fd9, ia2ag8, mp2): every player equal on ten captured award days, the fans on four, the original's own code on 360 days in eight states; event 27 (eleven of the month) with emulator evidence only |
| Session 129: user agent's inbox, close of negotiations with other buyers (0x140F3F6E0 / 0x140F3FBB0) | answered by reading (FINDINGS, "Row 27"; static, probable): a purchase of the user closes nothing there; the runtime check is optional (queue row 27) |
| Session 129 and 130: user wake date, "awaiting approval" | merged; `World::user_wake_date` |
| Session 132 (a): a sixth offer of the user at the same time leaves its player searchable | behaviour of the game, kept on purpose; not a gap |
| Session 132 (b): the computer clubs' deals run when agreed | done with T7 and S1e package D: agreed deals wait in the clubs' queue and run at the original's place |
| Session 133: a loan followed by a purchase between the same clubs, "no scenario reaches it" | done: scripted run `loan_buy`, part of every chain |
| Session 133: original check of the exclusion of players under negotiation | done: probe 112 (queue row 31) |
| Session 133: match-triggered competition passes, call ownership unread; user month-turn morale and settlement trigger | the first has no known effect; the other two are register rows S1-A1 and S1-A2 |
| Session 133: unported routines in the August-gated part of the day | awards: S1E-8, done; the transfer-deal scan came with T7; the messages with S1d |
| Session 130: slot lookup, session 127: no rebuild procedure for the PS4 reference databases | merged; the second is a note on tools, register section 7 |
| Session 145: which power function the game's player value calls | register row S1-A4 |
| UI-D1 (scale of layout positions) | done in stage UI-1 on 2026-12-28: twentieths of a pixel, proved on three screens (`docs/ui-study-2026-12-28.md` section 9) |
| UI-P7 (lower part of the main menu cannot be reached; user, play test of 2026-12-29) | done in stage UI-2 on 2026-12-29: reached and left as in the original, 546 of 546 pieces equal to a capture (FINDINGS "below the main menu") |
| PH-8 (a dialog in place of the staff's letter on the last day of the transfer window) | done in stage UI-4 on 2026-12-31: the original's letter with its clock, equal to a capture (FINDINGS, "the letter on the last day of the transfer window") |
| UI-P3 (text too wide for its box) | done in stage UI-3 on 2026-12-29: broken into lines and narrowed by the original's rules, equal to captures of the mailbox, headlines and the player's pages (FINDINGS "how lines are broken", `UIText_Squeeze`). What remains, letters that are pictures and languages without blanks, is in UI-P14 |
| UI-P2 (other colour themes of the main menu) | settled in stage UI-3 on 2026-12-29: they are set only after the online news were fetched (FINDINGS, "the original's keys in menus, and when the main menu changes its colours"); offline the first theme is the original's behaviour |
| S1-A1 morale of the manager's squad, S1-A2 monthly settlement and the days a career stops at, S1-A3 the two exhibition sides (register rows until 2026-12-27) | done with S2 package E, approved 2026-12-27 (`docs/s2e-approval.md`, references ag9, fd10, ia2ag9, mp3). Two rests have rows of their own: S1-A7 and S1-A8 |
| Section A: integrated verification, calendar correction, renewals, wage terms, row 33, `spec_transfersteps` | done |
| Section A: management lifecycle | done with S1e; what stays is S1E-6 |
| Section A: physical saves, restart, migration; load in a running program against load after a restart | done with S2 package A (2026-12-26, FINDINGS "S2 package A"): rows HOST-2 and HOST-4 closed; limits S2-L1 to S2-L3 in the register |
| HOST-1 (creating a career in the program), HOST-3 (the message when a scene waits and nothing can be saved) | done with S2 package B (2026-12-26, FINDINGS "S2 package B"); open rests are the rows S2-B, S2-B-1 to S2-B-3 in the register |
| S2-P3 (the finance screen's notices: prize, match bonus, a gate raised by star players) | done with stage UI-4, step 5 (2026-12-30, FINDINGS "the club's money"): the career keeps the notice, "Budget Report" shows it; the game itself only ever uses one of its two places |
| S2-B (a career played by typed commands), S2-P1 (the scripted manager's offers), S2-P2 (gate receipts) (register rows until 2026-12-27) | done with S2: package B accepted by the project owner after the play test and the check of the corrected program (`docs/playtests.md`); the other two approved the same day (`docs/s2-gate-approval.md`, references ag10, fd11, ia2ag10, mp4). Rests with rows of their own: RV-4, RV-5, S2-P3 |
| Section A: idle-user invariants and the D2b gates | explained in session 145; the counters of the user's matches are part of S1b-M1 |
| Section B, items 1 to 8 | done or carried: settings S131-3 (UI) and S131-4 (ME); "decisions pending" of 2026-12-07 were taken with T7; the PS4 cross-checks T7-A8-1-V1, V5-1-V2 and A1-V2 are optional and in register section 7 |
| Section C, all sessions | limits of code that later packages replaced, or static readings confirmed since by probes 98 to 115 and by the emulator; what stays is in the register under S1b-C1, S1-A1 to S1-A5, S1b-M1 and section 5 |
| Section D, "not in the World yet" | the training entries (versions 5, 8 and 12), the search layers and, in a session save, the club plans (32) and the national post (38) are saved; entry bytes +8 to +0x15 belong to S1b-M1 |

---

# Original text: S1b obligations and limitations register

The open work before S1b closure and playable Master League acceptance, and the explicit limits of merged work. Moved verbatim from `docs/session-handoff.md` at commit 8947b77 (handoff consolidation, session 129, 2026-12-15; `git show 8947b77:docs/session-handoff.md` has the full previous text, sections 1-8). FINDINGS stays authoritative for evidence; the roadmap (guide v5 section 18) for milestone scope; runtime questions that need a capture are in `docs/vm-capture-queue.md` (deferred runtime register). The session handoff lists only the current queue and points here.

Classification: **M** = mandatory before S1b closure / playable ML acceptance; **O** = optional research or improvement (only with a concrete lead or after closure). Section A is mandatory as a whole; section B items are classified inline; section C (limits) records unsupported boundaries: each stays explicit until closed or accepted by the user.

## Handed over at the S1b acceptance (2026-12-23)

S1b is closed (`docs/s1b-closure-report.md`). Every open item has a milestone here; the sections below stay as evidence. An item left as M below and not named here belongs to the milestone of its subject.

| Id | Item | Milestone |
|---|---|---|
| T7 | Original transfer search, its January shortfall and all open criteria; the transfer frequency setting without effect | Done in T7, default since 2026-12-23 (`docs/t7-checklist.md`) |
| S145-2 | Knockout rounds of the European, Asian and American national finals (regs 42, 43, 45) | Done in S1c package B (merged) |
| S145-3 | One loan of a scripted run stayed open after its end date. **Answered (session 146, static, probable):** a short loan agreed after the window closed starts on 1 July with the end date 30 June and is returned on 1 January; the game does the same | closed |
| S1b-C1 | User commands that stop with a report. **Done in S1c package C (session 146):** exchange players when buying, a second negotiation at a buy-out, re-offer of a loan with a buy-out, refusal by a sold player, renewals of eight or more rounds. **Accepted limits (2026-12-24), each stops with a report:** the manager as seller asking the buyer for a player in exchange (the game's menu has it: 0x140BA2970, 0x140F0C6C0); a borrowed player bought with an exchange player; an exchange player whose contract state is 2 to 4 | Accepted; reopened with a capture (runtime register row 34) |
| S1b-C2 | Rare competition cases without a capture. **Done in S1c (session 146):** European play-off places (row 15) and champions of unfinished competitions (row 14) by emulation, August-start leagues by careers of the port, reg 9 lists and reg 131 on captures | closed |
| S1b-C3 | Rules never seen in a capture. **Done in S1c (session 146) by emulation:** owner objectives (157,500 comparisons), training kinds, scouting grades 6 to 8 and the wake date of the scouts (`spec_scout_step.py`, also with `--rare`); by reading: overage youth, queue rows 20 and 21 (probable) | closed |
| RANK-1 | The game rebuilds the club ranking twice a year (26 June, 29 December) | Done in S1c package B (merged); changed every reference |
| FL27-1 | Football Life 2027: every remaining failure (session 146) is a format the original program has no dates or draw for (regs 3 and 5 with one 36-club group, reg 34 with 12 groups, regs 30, 54, 115, 122, 166, 167); reported in `DayReport::unsupported`, not built. The community adds its league phase as native code; needs an extension layer for competition formats | S2 (extension layer) |
| T7-L1 | Accepted limits of the transfer search, cause unknown: summer 2023 releases 66 against 68 to 76; January 2024 loan returns 251 against 210 to 247; new loans in three windows about 8 % above the port's median | Accepted; reopened only with a concrete lead |
| T7-L2 | The transfer deadline day with its twelve hours. **Done in S1c package C (session 146):** hours equal the captures of 31 August 2022; costs by the game's table | closed |
| T7-L3 | No full career played by a person has been run with the port's transfer search; the evidence is captures of games, scripted users and an idle user | Accepted; the first played career in the host (UI) |
| D2 | Star wage adjustment: the extra term of players in season award lists. **Done** (session 147, FINDINGS "S1d package D" and "the players of the year"): +0.10 per league whose best player he is, +0.30 for the World's and +0.15 for each other player of the year, equal to the original in the emulator for every player of class 5 or higher in eight states; all 17,719 renewed wages of four captures equal | closed (integration 2 merged 2026-12-25) |
| S1b-D1 | Delivery place of the computer clubs' offers within the day, event checks that need manager lists, listeners after a player joins, bonus payments. **Done in S1d:** the messages after a player joins and the payments of players' bonus clauses (the game never pays a resale share). **Done in S1e package D:** the rest (S1D-12) | done |
| S1b-E1 | Sackings, job offers, national teams, the calendar refill after a club change. Owner meetings and awards are done in S1d | S1e |
| HOST-1 | The program cannot create a career: `pes_host --ml-days` starts only from a memory capture; new careers come from library code used by the checks | S2, host integration (before the UI) |
| HOST-2 | Physical save files, restart rules, migration of old saves, saving in the middle of a day (decision D4's "host stage") | S2, host integration (before the UI) |
| HOST-3 | A career cannot be saved while a story scene waits for its answer (`save_career` and `save_session` refuse). **Answered 2026-12-25 (laboratory, runtime): the original does not offer it either.** An owner's scene fills the screen with only "Skip"; there is no menu, and System > Save exists only on the career home before and after it. The refusal agrees with the game; nothing remains but the host's message | closed for the rules; message text S2 |
| S1b-M1 | Development phases 1, 2, 20, 21, the match's part of player growth, morale after matches, match level and time | ME |
| S1c-D2 | The players of the year (EditData +0x1824478), read by the wages, the objective of id 40 and the scenes 196 to 199. **Done** (session 147, FINDINGS "the players of the year"): 176 day steps equal to the original, ten captured decisions reproduced | closed (integration 2 merged 2026-12-25) |
| ~~S1D-1~~ | **Closed 2026-12-25 (S1e package B):** the coach market runs in the port (`src/game/ml/coaches.h`); the draws of probe 48 and nine captured rings are equal. Not held: the parts of a coach's record the career does not read (three tactic blocks with coordinates and sliders, the six set-piece takers), which move with him in the game: S1E-4 | done |
| S1D-2 | Match point factor (EditData +0x1798BA4): what the points of `Club_MatchPoints_ForResult` 0x1415895E0 are used for. **Answered** 2026-12-24 (FINDINGS "S1d packages E and F"): followers gained per entry of a stop's report; the factor itself is moved by the scenes and ported | closed (integration 2 merged 2026-12-25) |
| S1D-3 | The user's tracker pass of a date belongs to the step that reaches the date (`MLMode_DailyComponentsStep`). **Done** (session 147, FINDINGS "S1d package D"): messages 0x51, 0x65, 0x6D and 0x76 show on their own stop | closed (integration 2 merged 2026-12-25) |
| S1D-4 | Players healed on a day are left out of its fatigue roll (`Player_InjuryCountdown` 0x14132F870). **Done** (session 147); changes the draws, so the references change with integration 2 | closed (integration 2 merged 2026-12-25) |
| S1D-5 | First July of an August-start career: one day step in the game, 31 in the port. **Done** 2026-12-24 (FINDINGS "S1D-5"), exact on the three careers of probe 115 | closed (integration 1) |
| ~~S1D-6~~ | **Closed 2026-12-25 (S1e package D):** when a player leaves the user club and fewer than 11 players not on loan are left (and fewer than 40 in all), the best free player of his position group signs at once (`emergency_signing`, message 0x1E). Equal to the original in the emulator in 10 of 10 cases (2026-12-26); no capture shows such a club. The signing at a retirement of 30 June carries the date of the switch, 1 July, where the game has 30 June; that can only change the length of his contract | done |
| S1D-7 | Message 0x3A follows a mark the manager sets on a squad player in a menu (0x140AC7170 sets flag 8 of the 80 entries at EditData +0x1719B84; no live entry of 508 captures has it). Neither the entries nor the command are in the World | UI milestone |
| S1D-8 | The report of a stop (0x141275C80) and the followers its entries bring (0x1421847A0). The port's follower total only grows by the scenes; the total is shown, and read by nothing else that is ported | UI milestone (news screens) |
| S1D-9 | Beside the players of the year (the coach of the year is in the port since S1e package B): mail 16 about him, the call 0x132 of 0x1412F7180 when the manager himself wins (not read), the marks a winner gets in the user's squad history and development entries (0x140FCD3E0), the two lists of players in the news the scenes 196 to 199 write (0x144B264D0; only a screen's function was found to read them), and the World's step reading the last season that ended with all its parts, where the port holds the newest award table (a part of a split season only) | UI milestone |
| S1D-10 | Mails and scene texts are there as functions (`ml/career_texts.h`: message to mail to text, scene to conversation), and nothing in the career calls them yet. Open for the screens: the pass that sends mails at a stop (0x14133B1B0; some once in a career, some one for several messages) and the mailbox of 128 mails (EditData +0x181ED6C) with its place in the save; mail 5 (once, with the first signing); the 24 mails that tell a state of the career or of a player's development and no message; the three mails of the manager's career (one for all offers of clubs of a stop, on an offer day also when none came; national offers from 2021 on the day they come, not on 1 August of a career that starts then with a club of the summer cup; the dismissal with the last day for a new club; conditions read in S1e); the draw of the scenes 180, 181 and 184, which the original takes from the career's generator each time the screen builds the text, so it moves every later draw; the fee in the texts of the scenes 67 and 83 (record +0x30, scenes closed today); further conversation texts in 0x140F3D580 (not read) | UI milestone |
| S1D-11 | Presentation-fidelity backlog: 18 story scenes stay closed (`docs/s1d-scenes.tsv`, milestone "UI (S1D-11)"). 16 belong to negotiations (66 to 70, 72, 74, 76 to 84) and read negotiation objects no capture holds; 184 reads a setting of unknown meaning; 204 only chooses a camera. None changes the career, posts a message or opens a scene outside this group. To open one: its condition checked against a capture or the original code, like the others | UI milestone, optional; one capture with an open negotiation serves the 16 |
| ~~S1D-12~~ | **Closed 2026-12-25 (S1e package D):** (1) the day has the order of the original: tracker, scouting posts, answers due, player events, the clubs' agents with their offers (`flush_agent_deals` at the end of that block is the place of the original), the manager's agents, deals due, coach moves, all before the user's stop; probe 99c shows it for the deals, the rest is static. (2) The conditions of all event types, the end of an interest and the tracker's tests run from the career itself (`ml/player_event_career.h`); types 11 and 12 can never hold in the original. The whole daily step equals the original's in the emulator for 54 states and 3,346 draws, with every type that can occur (2026-12-26). (3) The only listener of a buy-out move (0x10C0017) was already ported; every handler of the message range is read. Kept, no effect known: on the dates a step passes without a stop, the player events, scouting and the agents outside a window run once per stop, not per date; a debug parameter that lets one named player's interest mature at once is not in the port | done |
| ~~S1E-1~~ | **Closed 2026-12-25 (S1e package B):** club 5206 (regulation 118, probe 70) was 16th of 18, not 15th: one win each against the club level on points and the worse goal difference in those two matches (criteria mode 2). All 22 captured changes with a known league table fit the rule | done |
| S1E-2 | Change of club: words the original writes and the port does not hold, found by comparing the original's own run with the port (30 June and 31 December 2022, FINDINGS "S1e package E"): two words at +0x181C1A0 and +0x181C1A8, the 40-row player table and the 80 development entries of the club set-up, row pairs from +0x16F0ADC, the squad history from +0x1872AA4, counters at +0x1824474, the pair +0x1798AC0 / +0x1798AC4 and the flag +0x181ED2C. No rule of the port asks for them; which screens do is not read | UI milestone, when the screen that reads them is built |
| S1E-6 | Dismissal: the routine, the conditions of the five scenes and their order are compared with the original in the emulator, and what follows (no matches of his, a club to be chosen by the last day) is static. No capture shows a dismissal at runtime. Not held: the flag +0x1795D3B (cleared) and a counter of seasons in bits 28 to 30 of the dismissal word | optional capture with the played career; the words UI |
| ~~S1E-7~~ | **Closed 2026-12-26 (S1e package G):** the youth list of the new club is filled from players who wait with a count of 0, as at the season switch (`youth_list_intake`). Not rare: every new career has 56 of them until its first 1 January. Three emulated changes of club, one with a star pick, equal in every held field and the generator | done |
| S1E-8 | **Popularity awards** (`ML_FameAwards_OnEvent`, rest of the obligation of session 133): only the call-up day's part is ported (+10 for every national player). In the captures the awards at the end of the season change 3,148 players (30 June to 1 July 2022) and those of early January 309 players by +50 to +140 (2023). Through the squad's popularity they move the fans (Benfica 161,985 in the game, 155,076 in the port on 1 July 2022) and with them the season's income figure (25 per fan) | recommended as the first item after S1e, before the S2 audit; the user decides |
| S1E-9 | National squads: his own changes in the squad menu are not ported (no command); the original's replacement of injured players (with message 0x03) is never reached and is reported if it ever is | menu command with the UI |
| S1E-10 | Line-up setting of the user's club (formation +0x257): the port knows 0, which every new career has. With 2 (the laboratory careers of July to December, probe 98) the original orders the reserves differently after a player joins; who writes the setting is not read | menu command with the UI |
| S1E-3 | At a change of club the original also clears the store of a digest screen (EditData +0x1836AB8) and changes records of the profile outside the career. Not in the port | UI milestone; profile S2 |
| S1E-4 | A coach record of the game holds more than the port: his name, three tactic blocks (positions with coordinates and sliders) and the six set-piece takers. The port keeps positions, the 40 slots and the captain. The rest matters when matches are played with the match engine or tactics are shown; a change of coach must then carry it | match engine / UI |
| S1E-5 | A career loaded from a capture does not know what the game keeps outside EditData: the agreed coach moves between the market's draw and their day (at most nine days in January or July), the offers to the manager that are open, and his own request to a club. An open offer changes which clubs the next offer day can draw. The port's own saves hold all of it | kept, loading captures only |

### S1e's own obligations at a glance (proposed state at closing, 2026-12-26)

| Item | Effect on a career without screens | Belongs to |
|---|---|---|
| S1E-1, S1E-7 | none, closed | done |
| **S1E-8 popularity awards** | **yes:** fans and the season's income, a few per cent | first item after S1e (recommended) |
| S1E-2, S1E-3 words of screens and of the profile | none known | UI, S2 |
| S1E-4 tactics of a coach | none until matches are played | match engine / UI |
| S1E-5 a career loaded from a capture | only for captures with open offers or agreed moves | kept |
| S1E-6 what follows a dismissal | in the port, static | optional capture |
| S1E-9 his own changes in the national squad | command missing | UI |
| S1E-10 line-up setting 2 | order of the reserves in careers that use it; new careers have 0 | UI |

### Obligations inherited from S1d, one by one (state at S1e integration 2, 2026-12-26)

"Done" means in the port and checked as named in the rows above; what is left is named beside it and belongs to one milestone. Source: `docs/s1d-closure-report.md` sections 3, 4 and 6.

| Item | Done | What remains | Belongs to |
|---|---|---|---|
| S1D-1 coach market | yes (S1e package B; captures and emulator) | tactic blocks and set-piece takers of a coach's record (S1E-4) | match engine / UI |
| S1D-2 match point factor | yes | nothing | closed |
| S1D-3 the user's tracker pass on its own date | yes | nothing | closed |
| S1D-4 healed players and the fatigue roll | yes | nothing | closed |
| S1D-5 first July of an August-start career | yes (three captured careers) | nothing | closed |
| S1D-6 emergency signing | yes (S1e package D; 10 of 10 emulated cases, no capture has such a club) | the date of a signing at a retirement of 30 June: 1 July in the port; length of that one contract only | accepted limit |
| S1D-7 message 0x3A | no | the mark a manager sets on a player in a menu | UI |
| S1D-8 report of a stop and its followers | no | the news screen's report; only the shown total of followers depends on it | UI |
| S1D-9 coach of the year and the winners' marks | the coach of the year (S1e package B) | mail 16, the unread call when the manager wins, the marks in the squad history, two news lists, a split season's last part | UI |
| S1D-10 mails and scene texts | as functions | the pass that sends mails, the mailbox in the save, scenes 180, 181 and 184 with their draws | UI |
| S1D-11 18 scenes without effect | no | presentation backlog, optional | UI |
| S1D-12 three rests of S1b-D1 | yes (S1e package D) | on dates passed without a stop, three groups of rules run once per stop and not per date; no effect known | accepted limit |
| Messages given to S1e (9) | 0x1E, 0x30, 0x3B, 0x3C (packages B to D), 0x2D, 0x31, 0x58 (package E) | 0x03 is posted only in a branch the game never reaches (S1E-9); 0x6B belongs to a player's career (Become a Legend) and is not built | closed |
| Scenes given to S1e (5) and the dismissal behind scene 33 | yes (S1e package E; conditions and the dismissal equal in the emulator) | what follows a dismissal is static (S1E-6) | optional capture |
| Messages (4) and scenes (6) of real matches | no | need the match engine | match engine |
| Save version 36 refuses older saves (now 38) | kept | reading and converting old saves (HOST-2) | S2 |
| Star players' wages | yes (17,719 captured renewals) | nothing | closed |
| Automatic careers answer scenes with the first answer | policy, not a rule of the game | nothing; the effect on averages is documented | closed |
| S1c-V1 | Runtime checks of static rules: an exchange deal, a renewal of eight or more rounds, a purchase of a short-loaned player before New Year (scripted run `loan_buy` leaves a training entry of a player whose loan ended: the game's code does the same, probable) | VM, does not block |

## Match engine

The table of slice A is current and moved to the register, section 8.

## Session 145 updates

- **M, done (dff43ce):** the 1 January step with the CPU agents: ageing before the agents' pass, the retirees' youth path last (row 23, probe 114).
- **M, done (f96c5dd; references c27j / fc1i / ia2s145, user approval 2026-12-22):** key 13 (reg 41) fires in 2020, 2023, 2027; reg 46 drawn and filed; filing order of the 5 August step (row 11, probe 114).
- **M, done (T7 W2, W5; merged 2026-12-23):** player values with the parent club's terms, **A1-V3**, renewals with the agent's club plan, the moved bits on 1 July, the winter countdown (FINDINGS "T7 items W2, W4 to W7"). With the search off the old renewal approximation (`club_plan_tiers`) and the late 1 July clear stay, so that the approved references keep their meaning.
- **Done session 146 (FL27-1; S1c package E):** the failures of Football Life 2027 are formats the original program cannot date or draw; the wrong European lists were the port's first-season gap and are fixed (0 wrong lists).
- **O:** which power function the game's `Finance_Player_Value` calls (it decides the last bit for 512 to 1,686 players per state; no compared value differs).
- **M, done (T7 A3; merged 2026-12-23):** January volumes: search cycle in the save, second daily call, kept club plans; both captured Januaries now lie inside ten random courses (FINDINGS "T7 items W3, W1, J2 and A3").
- **O, done on branch `s1b-close` (S145-1):** the 1 January step develops the players after the builds, as the game does (order observed on probe 45, FINDINGS "closure package A"). Moves the default baseline from the step into 2 January 2022.
- **O, done on `s1c-calendar` (S145-2):** regs 42, 43 and 45 (knockouts of the European, Asian and American finals) are filled and dated after their groups. Limit: only the European one is in a capture (July 2021); the other two are checked under emulation.

## Session 129 updates

- **M, done:** IA2 deadline failures: cause = the missing August-start flag clear (ML_DayDriver 0x1413067E6); merged 7767c0d (FINDINGS "session 129").
- **M, open (A7 closure):** user agent inbox close of other-buyer negotiations (0x140F3F6E0 / 0x140F3FBB0): read in session 129 (`private-reference/t7/inbox/notes.md`); the routing (is the user agent a component of the shared sale object?) decides its scope; capture row 27 in the runtime register; nothing ported.
- **M, on branch (session 130, awaiting approval):** user wake date EditData +0x1674D94: all four writers read (sweep and scout no-result write ported; the fourth is the TeamSelectRequest menu command, no producer); the reader consults it only for today (branch `wake-date`; gates SAME except the idle / fresh LOG losing the old issue lines). Capture row 26 would confirm it.
- **M, done (session 133):** AcceptRenewals placement (driver tracker step: sweep, acceptance, scout; skipped while the August-start flag is set) and the CPU player search exclusions (offer-table and queued-deal players; T7 search exact, approximate model behavioural; both static readings, probable, not runtime-confirmed) merged as 9d0d36c (user approval 2026-12-18; FINDINGS "Session 132"). References: see `private-reference/remediation/REFERENCE_PROVENANCE.md`.
- **O, open (session 132; user decision 2026-12-18):** residuals of the search exclusions, kept explicit: (a) a sixth simultaneous user offer has no offer-table entry, so its player stays searchable; this appears to be the game's own behaviour (probable, static), recorded as faithful-unverified, not a port gap, and must not be "fixed"; (b) the CPU side of TransferManager's mode-0 queue (deferred CPU deal execution) does not exist in the port: CPU deals execute when agreed (a port gap); (c) execution against a seller that no longer holds the player keeps its issue line.
- **M, done (session 133, merged 3f9a537):** the registered-loan boundary is ported (PostDeal_B v105 -> ExecuteDeal_B kind 3; unit test E3 (g)); **O, open:** no IA2 scenario reaches it (an integrated loan-then-purchase scenario would). Former text: IA2 retry mode (PES_IA2_RETRY=1) reaches the existing fail-closed `accept_purchase` boundary "registered loan contract for the same clubs" 33 times (default mode 2; the branch before the session 132 fix 22; ia2s131 0). Structural verification (0 violations) is not scenario support: investigate the boundary as part of A7 closure.
- **M, done (session 133, on branch `august-start`):** the fresh step-0 closing Next run is the approximate CPU transfer model (marker trace; count state-dependent through rejection sampling): an expected consequence of the corrected scout draw (FINDINGS "Session 133").
- **O, open (session 133; user decision 2026-12-18):** original-game verification of the negotiation exclusion rule (an outstanding user offer and a queued agreed deal keep the player out of CPU searches during a window) belongs in the grouped VM capture plan where practical (`docs/vm-capture-queue.md`).
- **M, done (session 133, merged 8bb5c60; references fc1g / ia2s133; the bounded audit closed):** the August-start audit: gates for ML_UserClub_DailyStep (growth, weekly roll, points roll), the morale pass, ML_UserClub_DailyUpdate, both objective halves, ML_Finance_DailyUpdate with the monthly settlement, and the summer-window model days (FINDINGS "Session 133"; b82111e).
- **M, done on `s1b-close` (session 145; capture row 30):** the first-July CPU moves of an August-start career are the club pass of 1 August (ComAgent_DailyClubPass with window status 2); ported with either transfer model, exact on probe 115 (25 moves, 555 squads, generator).
- **O, done (session 145; T7 only; merged 2026-12-23):** the second daily search and club pass from MLDay_TrackerComponentsStep (`scout::run_agents_driver_step`).
- **Done session 146 (T7-L2; S1c package C):** the transfer deadline day's clock (EditData +0x1795DBC) is ported; the user's commands spend its hours and the transfer steps run again on the same date.
- **O, done on `s1c-calendar` (RANK-1):** the club ranking is rebuilt on 26 June and 29 December as in the game; it changes every reference.
- **Limit (session 145):** the kept club plans exist only with the search on; the default model still builds a plan at each use. A reader without write access to the World does not store a rebuilt plan (`club_plan.h`).
- **M, done on `s1b-close` (session 145; capture row 29):** "1st window transfers" Disabled now also stops the default model's window days and the player events, and no longer stops the club pass (probe 115, career 3).
- **Removed limit (2026-12-23):** the transfer frequency setting works in a career, because the original search is the default. Only the old behaviour model (`MlOptions{}`, `PES_ML_AGENTS=0`, `PES_AUDIT_AGENTS=0`; kept for the references without the search) ignores it.
  The lines about T7 below stay as its evidence and are no longer S1b obligations.
- **S145-3 (O, found while proofreading the acceptance report, 2026-12-23):** in the IA2 runs with user loans the audit counter `loan_overdue_not_returned` is 1 at one October checkpoint and 0 at the next one
  (ia2s141, ia2s145, ia2s145f; also `loan_buy`). Present before this session, so not a regression. Cause (S1c package A): a short loan offered on 31 January is agreed after the window closed and runs on 1 July with the end date 30 June.
  Open for S1c package C: what the original does with such a deal.
- **M, done on `s1b-close` (session 145, D6):** scouting, player events and the computer clubs' offers for user players on by default (`ml::career_options`).
- **O, open (S131-5, UI):** the settings screen must leave the current day's stop status as it was decided before the change.
- **Done session 146:** 17 of 26 first leagues start in August and have no match before 1 August 2020 (careers of the port). **O, open (session 133):** the call ownership of the match-triggered competition passes (under ML_DailyCompetitionStep or not) is unread.
- **O, open (session 133):** inside ML_UserClub_DailyUpdate, Player_InjuryCountdown also needs byte +0x1787A4D and today other than +0x178946C (taken as met); the port's monthly settlement trigger ("the step reaches a new month") is not Calendar_IsWindowMonthTurn 0x141577530; the user month-turn morale (code not found) is ungated.
- **O, open (session 133; S1d / later):** unimplemented routines in the driver's August-gated regions: ML_FameAwards_OnEvent (now S1E-8), the D1 transfer-deal scan (kind 9, events 0x18 / 0x19), the D3 / D4 message blocks (S1d messages).
- **M, done on `s1b-close` (session 145; S131-2r, B3 scouting residual):** ScoutComponent_CallerA 0x140F1DB90 empties the found list (`scout_post_day`); its search with stops 31 cannot run (event 0x31 is not in the game's event table). The messages it posts wait for S1d.
- **Done session 131 (superseded entry below):** - **M, open (session 130):** UserClubTracker_AcceptRenewals 0x140F04540 placement: the game runs it in ML_DayDriver's MLDay_TrackerComponentsStep after the wake-date sweep, skipped while the August-start flag is set; the port runs it after the tracker daily step (ML_DayStep_Outer). Order and gate differ on event-5 / 8 days.
- **M, gated, on branch:** slot lookup consolidation (`slot-consolidate` cd0064c: one `slot_round_contract`, last round, kind 4 = any); merge after its gates.
- **O, open (recorded, not routed; session 127):** no from-scratch rebuild procedure for the PS4 reference databases (excluded from backup as regenerable; `private-reference/enrichment/curated/` holds a TSV dump of the hand-curated tables). Do not route tasks to the enrichment session without the user's direct request.

## A. Obligations before playable Master League acceptance (mandatory)

- **S1b closure (user decision 2026-12-12, session 119):** comprehensive integrated simulation verification: a five-season audit
  configuration exercising every implemented simulation system (player events, incoming / outgoing negotiations and whatever the
  verification coverage matrix finds excluded), complementing the regression gates. Mandatory, not an A7 residual. Session 120: the
  matrix is written (`docs/verification-coverage-matrix-2026-12-12.md`); IA1 (player events on persistent state, `integrated` policy)
  merged; open: IA2 scripted user policy, IA3 path I generator / completion, IA4 agents on, IA5 save / resume leg. Session 123: FC1
  (fresh career, constructed World) and its save / resume leg merged; I2b's generator available as `PES_AUDIT_OFFERS=1`. Sessions 126-127:
  IA2 done (IA2a + IA2b, all eight scenarios; accept-offer paths stop at the I3b boundary, so IA2 closes for them only with I3b).
- **Calendar correction: DONE (promoted as C27f in session 124).** Original text: (session 123, branch `calendar-refill`): the dated day table and its refill must be promoted (after
  attribution and the user's approval) before any multi-season result counts: without it a constructed career loses every January-June
  event after its first year and dump careers reuse the dump year's rows.
- Gate E management lifecycle (club change, national job, dual jobs, resignation) end to end against captures; S1d N0-N5 and S1e L0-L5
  (`docs/ml-career-lifecycle-plan.md`, VM queue rows 16-18).
- Physical save-file integration (file I/O, host commands), restart semantics (agents' layers on a game load, host boot seeding of both
  generators), save-format migration (older versions are refused today).
- In-process career load vs load after restart: only the restart case is modelled; both need verification.
- Idle-user audit invariants (roster below 18, owner field) and the D2b gates: assessed and explained in session 145 (FINDINGS, closure item I6). Rest: the
  user-match counters of phases 1, 2, 20 and 21 come with the match engine; the join date and the phase-change date with their first user.
- A7 full user lifecycle (T7 criterion A7): offers for the user's players (path I: stage I1 receiving / lapse /
  refusal / acceptance up to the reply ported in session 119; I2 generation ported in sessions 121-123 (I2b opt-in); I3 completion and
  the incoming contracts' release, I4 counters open); purchases with counters
  and later rounds (U2a-U2e) and loans with the buy-out (path L, session 118) are ported (static, probe 101 / 102 outcome agreement).
  Until I3 / I4, an accepted incoming offer and the seller-is-user answers fail closed. Sessions 127-128: the UI pre-check is ported for new offers and commands 2, 3 and 0x12, and run_validated_command gates every user command. Open before A7 closure: the user agent's close of other-buyer negotiations when a deal executes or a player moves (0x140F3F6E0 / 0x140F3FBB0, unread inbox; nothing ported) and the user wake date EditData +0x1674D94 (writers / reader read, not ported). Before A7 closure also CloseSlot / "End negotiations" and the renewal prune correction.
- **User renewal via ComAgent_AnswerOffer (session 140, user decision "Session 140 closure"; mandatory).** The game answers a user
  contract renewal through AnswerOffer with AnswerFromChance kind 2: chance >= 80 (>= 70 when sub_140F7F0F0 < -20) -> !hit, else
  hit ? counter : refused (probe 106: 90 hit -> 3, 72 hit -> 1 with a bonus request). The port models renewals separately
  (`ml/user_renewal`). Compare them: probabilities, RNG consumption, counter thresholds, bonus requests, repeated rounds and termination.
  A separate implementation is acceptable once behavioural equivalence is established.
  Also trace answer 3 downstream to the final negotiation state and the displayed response; do not assume the enumeration is the UI
  outcome. Session 142 (FINDINGS "Session 142", static + probe 106 log): the paths do not overlap. The port has only the automatic
  event-6 renewal (guarded answer 3, no draw); the UI renewal (case 0x14, AnswerFromChance kind 2) is unported and fails closed.
  After answer 3 the probe 106 renewal reached status 3 with a kind-2 round to the next contract window end, the port's shape. A new
  kind-1 round (contract 6, same terms) followed the same day; its creator and the screen shown are unattributed. Probe 109 (session 142): the menu calls the creator (a3 = 0) directly
  from 0x140CC4450; the offer round is {offer day, offer day + 3}; two answers of 3 at chance 90 / 91 (hits); the user's acceptance put
  the contract in force the same day (not instrumented). Classified M (user decision "Session 142 renewal"). **Ported in session 143** (branch `renewal`, FINDINGS "Session 143",
  criteria `docs/a7-menu-renewal-criteria-2026-12-21.md`; branch gates SAME). Session 144 (FINDINGS "Session 144", branch `reoffer`):
  the re-offer after the player's counter is ported (run_user_reoffer list 2); after a refusal a new offer or re-offer is Invalid (probe
  110 lockout; its length not read); a miss at chance >= 80 is settled by the assembly (counter step; no probe). Van Dijk's 85 against
  80 is explained by the wage star term (see the next item); it stays a reported difference until that item is decided. Original plan: (1) static reads: the renewal variant of
  ComAgent_PlayerAcceptChance 0x140F7E040 (base 0x140F7E590, no 0x141538E10 term; option-kind register arguments in assembly), the
  counter builder 0x140F289E0's factor entry for answer kind 2, the refusal's tracker entry state and re-offer rule; (2) port: a
  renewal command on the existing creator (a3 = 0, ml/user_renewal), the U1 commit 0x140F0B060 (draft, registration, round {today,
  today + 3}), AnswerOffer answer kind 2 (AnswerFromChance kind 2, score = renewal_score), the counter, dispatcher case 4 (accept: the
  automatic acceptance's AnswerNegotiation list 2 + PostDeal_B) and case 7 (CloseSlot); tests; (3) probe 110 comparison, gates, IA2
  scenario. Reused, already ported: creator, commit, AnswerOffer front, AnswerGuard, AnswerStepCounterOrDecide, list-2 acceptance and
  activation, CloseSlot, renewal_score, chance tables. Not reconstructed and kept out of scope (recorded residual, O): the consumers
  of bonus option values (payments). Probes 110 / 111 (FINDINGS "Session 142") observed a refusal (chance 0), a counter
  (chance 70, hit: wage x 1.3, round to 31/8, Appearance Bonus 238), answer 3 at chance 80, the menu accepts (list 2, from 0x140CC43BC)
  and the same-day activation (end and wage = the contract's; release fee = payload +0x10). Still unobserved: a miss at chance >= 80.
  Row 31 is not covered (no user transfer offer was made).
- **Wage value: star term (closed in S1d, row D2) and stored-wage scaling (done in session 145, closure I1, FINDINGS "closure package A"; the text below is the state before it; session 145: the scaling is confirmed on probe 114, 15 of 16 wage changes exact, FINDINGS "Session 145, follow-up"; decisions D1 and D2 in `docs/s1b-closure-checklist.md`).** Finance_Player_WageValue
  0x1415681C0 differs from the port's `player_value` / `creation_wage` in two ways (FINDINGS "Session 144", static, asm). (1) Its factor
  adds Finance_Player_StarTerms 0x141568D00 for class >= 5 players (EditData award lists, +30 / +15; the runtime competition award
  tables' key 0, +10 per listing). The port adds 0, which is exact only while no such listing exists (career creation). The value factor's
  star term is 0 in the port too. (2) A stored wage (+0x170) with stored age and rating bytes is scaled by (rating / stored
  rating)^trunc(|age - stored age|); the port returns it unscaled (29 records in the probe 110 dump; equal until the first age increment).
  Effect: mid-career wages (CPU club pass, player events, season switch, CPU renewals, user offers, the renewal reference) of listed
  star players and stored-wage players. Evidence: Van Dijk's renewal chance is exact with +0.10. Fixing (2) is small (a read is
  complete) but changes the multi-season baselines (needs approval). (1) needs the award lists loaded and kept current and the award
  table's writer (season-end awards, not read), so it is a new subsystem.
- **Row 33's unobserved paths (session 141, user decision "Session 141 IA2"; mandatory).** Closed in session 142 (probe 108, FINDINGS
  "Session 142"): runtime corroborated within the observed conditions. (a) No AnswerOffer on a user-sold TeamContract (697 calls);
  probe 107's TeamContract for 0x143 was sold by a CPU club, so `user_incoming.h` step 4 stands. (b) The accept on 1/7/2022 gave
  status 3, activation 2/7, PostDeal_B status 4 dated 2/7, as the port does. Not observed: the PlayerContract at the deal and the
  execution day (the player had left by 3/7).
- Results resting on `spec_transfersteps`: it runs again (session 145, closure item I7); only its instruction limit was too low. Oracle equivalence re-established.
- Constructor research item (session 108): done in session 145 (FINDINGS, closure item I5). PlayerRecord_Init / Copy / Unpack draw nothing; the fields the port does
  not hold have no ported reader. The club-join date (+0x168) enters the World with its first user (phase gates 18 / 19, news).


## B. Open work items (from the work queue, section 2 of the previous handoff)

A7 closure items (from the approved A7 roadmap):

2. U2e done (session 116, merged 2120c57); path L done (session 118, merged c4b2ab6). Open: the "End negotiations" command (CloseSlot
   side effects), the UI term-edit layer (unread), path L's limits (section 3).
3. Done session 133 (merged 3f9a537): the "End negotiations" command (`ml::end_negotiations`; CloseSlot itself ported earlier), the fee fields (+0xC gross, +0x10 net of exchange players) and the response ordering (agent list = contract kind) explained. Earlier text: CloseSlot side effects and the "End negotiations" command (mandatory); the renewal option-vector VM capture
   (done: probe 102), the correction promoted as C27e (session 118). Also tracked: response ordering and the two fee fields.
4. Settings coverage audit (guide 18.12): done session 131 (`docs/settings-audit-2026-12-17.md`; branch `settings131`: constructor defaults, S131-1 first window Disabled, S131-2 stops values, save v30). S131-2r done (session 145). Open: S131-3 (O, UI) salary / currency display; S131-4 (O, ME) Match Level / Time; runtime row 29.
5. Then items 1-7 below (T7 stays off and unpromoted; B3, B7a, B10, S1d, B5 residuals; VM captures).

Residual items 1-7 (classification: 1 T7 = M: S1b includes CPU transfers (guide v5 section 18, S1b row); closure needs A1-A8 (guide 18.8), the final agents-on gate comparison, a recommendation and owner approval to promote (corrected session 129: the consolidation first mislabelled it optional); 2 B3 = M for the user-club parts, O for uncaptured Step cases; 3 B7a = O; 4 B10 D2b gates = M (assess before playable ML), others O; 5 S1d = M for S1d closure; 6 B5 = O; 7 VM captures = see the runtime register):

1. **T7 (CPU agents, `MlOptions::agent_transfers`, default off, not promoted).** Criteria A1-A8 approved with amendments 2026-12-07;
   status table: `docs/t7-promotion-assessment-2026-12-05.md` section 2. Session 94: residuals re-established on C25 (agents-on runs
   byte-identical to sessions 88-89); late July fixed (flagged club-less records freed at the switch, agents on only; 18-26 July free
   127 vs the game's 113, was 63); A3 10-seed spread 90-115 (game inside; provisional, our variability only); A4 agents-on idle audit
   passing (no new invariant category).
   - **Next: A7** static read of the user-club tracker component and the offer lifecycle (incoming bids, user offers, renewals, expiry,
     execution), notes `private-reference/t7/a7/notes.md` (12 decompiles done: ContractLength user rule read; Offer_Check's ML user
     branch needs tracker state not in the World). A7 scope document approved (item 0.4).
   - **A8 FL27 fixture:** `private-reference/fl27/README.md` (database copied and hashed, all tables parse, fits v1.01.00 capacities,
     construct valid without first-season fixtures). Next: vanilla-assumption audit (start from `docs/ml-constructor-plan-2026-11-20.md`
     section 12), then the start state. **Stop for review** before substantial loader changes.
   - **A8 vanilla-assumption classification (done session 135, FINDINGS "Session 135"):** the id literals are original exe
     constants or ids (kept), except **T7-A8-1 (M)**: ProgressionSwitch 0x141345CC0 takes the group -> knockout target from the group
     regulation's +0x78 word, where the port hardcodes 3 -> 4, 9 -> 10, 15 -> 16 and 34 -> 35. Fix: resolve the target from the regulation
     data (`Regulation::next`), with a focused test and a gated integration (identical on vanilla data). Merged c5d26cb (session 136), references re-recorded
     C27i / c27ioff / fc1h with user approval (hash migration; post-merge SAME). Open: **T7-A8-1-V1 (O)** PS4 cross-check of the +0x78
     read; the EL's 5 -> 6 target remains fixed (its case not read); the day step's unsupported-target report has no test. Port assumption kept and
     tracked: day_brackets' 83 / 84 exclusion (the game's fill code is unread).
   - **Decisions pending (asked 2026-12-07):** (a) unconditional club-less release (branch `s94-release-uncond`): NOT neutral with
     agents off (C25/c25off diverge from the 2021 build: player hash, wages; draws equal to STEP 716) - attribute and propose as a
     baseline correction, or keep agents-on only until promotion; (b) FL27 start state: start at a season switch (offline, preferred
     after the audit) or one EditData dump of a fresh FL27 career on the VM (FL_2027.exe is not the pinned exe).
   - **V5-1 (M, session 136):** the station's deferred releases (ContractStation_ProcessDeferred 0x140F57460) run after
     ContractStation_DailyActivate and once per day step in the game; the port runs them before the activation scan and on every
     passed date (probe 103 run A: TC dated 2/9 released 9/9). Fix on `v5-station` (49d53f6): the station block on stops only
     (ML_DayStep_Outer's tail returns early on passed days), activation then the deferred walk in ascending id; merged e02dbd9 (ia2s136, post-merge gates SAME; order corroborated by decompile, PS4 and probe 103, session 137). **V5-1-V1 (O) answered by probe 112** (FINDINGS "Session 144, continued"; bytes set once per stop, untouched on passed days). Was open: who clears the day-advance
     bytes +0x201BC / +0x201BD (the early return's exact condition); **V5-1-V2 (O)** PS4 cross-check: the deferred walk done (0x12523B0, session 137), the stop scheduling open.
   - A1 unread paths (session 135, FINDINGS "Session 135: T7 A1"): FUN_140F5D270 ported (club pass fee, branch `a1-paths`); the
     PostPlayerLeaves countdown was stale (writer TransferManager_OnPlayerLeaves, ported C26b); A1-1 (the age-20 youth leave's
     queued-deal exception and IccEligible gate) fixed and merged 2026-12-19 (gates s135a1b, s136a1 SAME; switch-level test
     youth_departure_gate); A1-2 SignKeptRegens' refusal (a refused kept regen is freed with the Below(2) draw; the tracker-holds refusal
     added) merged 2026-12-20 and promoted as C27h / c27hoff (user approval; attribution in REFERENCE_PROVENANCE.md; fc1g, ia2s133
     unchanged). **A1-V1 done** (probe 113, session 145: forced refusal; append order, last Below(2) draws and states 1 / 2 as ported; each
     offer is checked twice, so squad.h's "shortcut" note on sign_kept_regen is to be corrected with the next code batch). Open
     verification obligations from A1 (M unless noted): **A1-V2** PS4 cross-check of Retirement_YouthPath and ComAgent_Offer_SquadBlocked (O: before any
     promotion to confirmed); **A1-V3** overage youth at no club when the manager's club is not ICC-eligible (done, session 145: 674 of 674 on an
     edited capture); **A1-V4** agents-off winter path: a refused regen stays in state 0 (fitted model, marked approximate; not the game's
     YouthPath Below(2)). A2 probe 73 behavioural only (generator state not captured); A6 club lists after a load (shortcut);
     January permanent deals 219 vs 244 (bounded, only with a concrete lead); consolidate the T7 VM captures (independent game runs for
     A3, club lists, January passes) before asking for VM time; final agents-on gate comparison and promotion recommendation.
2. **B3 residuals (scouting wired behind `MlOptions::scout_day`, host default off):** closed in session 145: the season start writer (+0x178946C is
   the career's first day and never rewritten), the gate date branch (session 131), the scout state of a new career. Left: +0x17B5788 high bits,
   user-club negotiations/offers (A7). Uncaptured Step cases: grades 7/8,
   a preference rejection, a kept tier-1 player, the R shuffle with n > 1. Notes `private-reference/b3/notes.md`.
3. **B7a residuals:** about 95 objective classes static-only (no capture activity); pending rename check of
   `OwnerObjective_NextMatch_GetRegulationKind` 0x140ED6CE0 (returns a regulation id, not a kind; behaviour already correct).
4. **B10 residuals:** D2b gates 1, 2, 18-21 assessed (session 145, FINDINGS closure item I6; user-match counters = match engine); OPEN-1
   tie order deferred (user accepted); mid-season joiners; the match term (needs ME's result record). U9 (DailyPointsRoll, merged
   2026-12-07) residuals, see section 3.
5. **S1d:** the event-0x19 keep purge (needs ML_DayDriver's r13d and cStack_7c7) and message 0x1B's own free are outstanding; do not
   infer them (`private-reference/s1d/notes.md`).
6. **B5:** reg 131 refill done in S1c package B; C2 (European play-off held clubs) deferred to VM queue row 15.
7. **VM captures:** rows not staged in `docs/vm-capture-queue.md` (3, 5, 7, 8, 10, 11, 14-18). The user is at the VM when needed;
   probes via `src/tools/vm.sh` (Unraid VM), restore saves after each probe.
8. **External-reference follow-ups (session 139, from the FootballLife catalogue; leads, not evidence):** (a) Done in session 145 (FINDINGS
   "Session 145"): the regulation close 0x141363210 runs at the New Year turn over the same regulations the build refills, and
   run_year_build models it. O residual: reg 9's group lists stay stale in the port until the February draw. (b) Done in session 140 (FINDINGS
   "Session 140"): 0x141589E90 Club_Followers_ComputeTotal, 0x141794410 Common_EmptyFunction_Retn0. `wage_headroom`'s target fields
   +0x1798BA0 / +0x1798B98 still have no read writer. Catalogue: `private-reference/extref/query.py`.

## C. Outstanding limitations of merged work (keep explicit)

- **Session 138 limits (branch `i3b`, merge pending the IA2 approval).** I3b: the incoming PlayerContract's counter or refusal fails
  closed after its draw (the CPU buyer's handling, OnCounterOffer and the player's counter, is not read); IA2 `mixed` reaches that
  boundary on 2020-07-20 (probe 104: 11 of 11 agreed on one save; the port's chance for these offers is not runtime-checked). The
  kind-9 component's vtable +0x58 ("is the user club") is inferred, not read. I4 / I4b's agreed incoming re-offer runs since session 146
  (the user's round replaces the list-4 copy, `agent_store`). The CPU's own incoming TeamContract is still not queued until the window end (probe
  101; the reason is not read). Done session 139 (branch s139): `agent_on_unregistered`'s LABEL_32 now asks `team_contract_includes`, the TeamContract's ref vector
  (+0x18, exchange players), as TeamContract_IncludesPlayer (0x140F41B40 / PS4 0x12ABEE0) reads; tests I3-4 (corrected), I3-4b, I3-4c.
  Row 27: answered statically (no inbox close on a user purchase; the Agent entity is not the tracker entity); optional runtime check: a
  breakpoint on 0x140F3F570 logging message ids during a purchase. Row 26: the ML slot-18 writer does not write the wake word; probe
  105 watched the kind-10 function; Coach slot 17 (0x140FA6830) unread.

- **Session 128 later limits.** UP2: static, probable (Windows decompile + asm; no capture, no PS4 pair). Exchange players fail closed
  in commands 2 / 3 (the port has no producer); command 2 needs known tracker entries for the fee cap (dump-loaded Worlds: Unsupported);
  the three older `slot_team_contract` copies (identity round, user_answer.cpp / player_event_pick.cpp) are not replaced by
  `slot_round_contract` yet (their call offsets unread). +0x1674D94: writers located by displacement / immediate scans (helpers receiving
  the block pointer not followed); session 130: all writers read and ported on branch `wake-date` (the menu writer 0x140FA80B0 has no
  producer); the over-cautious "event 9 ... needs +0x1674D94" issue is removed there (idle / fresh LOG change only). Competing negotiations: the user agent's inbox semantics unread, no port. The +0x1674D94 /
  deadline cause of the IA2 "no status-2 day within 366 days" failures is open (likely no next-season user fixture with the August-start
  flag; unconfirmed).
- **Session 128 limits.** PostDeal_B scope: static, probable (no capture); where the game closes competing negotiations for a player who
  joined the user club (other slots, CPU agent lists) is unread, the port leaves them to expiry; command 3 with a slot contract not at
  3 / 4 after the answers is Unsupported (the game's partial outcome, answers committed and PostDeal_B skipped, is not ported).
  Pre-check 2 / 0x12: reads started only (notes "Session 128 reads").
- **Session 127 limits.** UP1: static, probable, no capture; covers new offers and command 3 only (2, 0x12 and the rest Unsupported); the
  UI's contract argument for command 3 is a guess (the slot's contracts); a loan offer for a player without a contract fails closed;
  codes 19 / 21 (the deadline day clock +0x1795DBC) are answered since session 146; the Become a Legend term of the squad count is omitted. IA2b: almost all
  `mixed` counts are post-boundary (accept offer reaches I3b on 2020-07-30); failed actions are not retried (PES_IA2_RETRY=1 restores it);
  the exercise refusal "another TeamContract negotiation with the same seller" and the loan re-offer with an enabled buy-out stay
  Unsupported; one 5 -> 2 renewal close under daily retries is unexplained (section 1 item 3b).
- **Session 126 limits.** I4 / I4b: (done in session 146: the list-4 store of later rounds, and the sale after a counter runs at the accept) RunDealStep's status 2
  (OnCounterOffer) branch for kind-2 rounds is not ported; the counter's
  fee cap needs tracker entries (dump-loaded Worlds fail closed). IA2a: the UI pre-check is not ported (a purchase can execute into a
  full squad; the script avoids it); the constructed career holds the setup's scout block since session 145 (the empty-block fixture is gone);
  `incoming_counter` reaches the I3b boundary on 2020-07-17, so most of its counts are post-boundary (internal stability only); 42
  post-boundary list-1 re-offers fail on "round deadline not computable" (cause not logged); executions are counted from 0x10C0015
  messages (preseason window-day moves not seen); `ScriptState::last_offer_week` is not carried across a process restart. PS4
  reference: no from-scratch rebuild procedure (section 1 item 4); the refresh in `rebuild_names.sh` needs the enrich venv and
  `private-reference/enrichment/ps4_work.sqlite` (skipped with a message otherwise).
- **Session 125 limits.** I3b: no code; the accepted incoming offer still stops at `first_unsupported` after the user's answer. The
  static chain (FINDINGS "session 125") and probe 101 disagree on whether the CPU answers its own kind-1 rounds; the incoming PC was never
  captured. H1 (agent lists 0..3 not saved) unverified. I4 draft builder for list-1 slots unread.
- **Session 124 limits.** (Updated in session 145: the 2022 stops of 25 May, 22 and 23 June are confirmed by probe 47; 2023 and 2024 static.) Calendar: the nine even-year 0x15 / 0x16 stops are probable (no runtime capture; VM evidence plan: a stop on
  25 May 2022 from a save dated before it, probe 103 cannot reach it from the 29/8/2022 save); the manager-changed-club refill
  (ML_DayStep_Outer, EditData +0x1795D24) is an S1e requirement. I3: list 4 takes the user's later rounds since session 146,
  the user club is recorded at posting (S1e manager moves), synchronous 0x10C0014 dispatch is probable (probe 103 V5), the sale-object
  test is taken as live; an accepted incoming offer stays registered (owned by list 4) until I3b executes it.
- **Session 123 limits.** I2b: (1) the generator runs only with `MlOptions::player_event_offers` (off by default; audits
  `PES_AUDIT_OFFERS=1`) and only on Worlds whose entries are known; (2) the independent scheduler's place (after the player-event block,
  before the station blocks) and T7's later flush on window days are provisional (criteria 8.1 item 5); a queued entry waits for the
  next flush on a T7 window day T7 does not run (January days other than the switch); (3) the PlayerSearch sale object is taken as
  alive; contract groups (qword_1436FCC88) not modelled beyond one PassDeal; manager message 63 not posted; the generator's second
  hold test not ported (unreachable); OnMatured's `today - 1` on the no-leap table is a guess; (4) T7's flush reports no DealsReport
  (its message-46 posts are not in the day report: audits count them through `offers_posted`); (5) the incoming transfers'
  PlayerContracts stay registered (I1 deviation): station `unreferenced` grows about one per transfer offer (I3). FC1: the idle policy
  issues no user transfers / loans / buy-outs (IA2 needed); FC1's references `fc1` predate the calendar correction (no renewals). Calendar:
  not promoted (branch only); the manager-moved refill site cannot fire; DayDriver's PS4 twin unconfirmed; the yesterday test
  (FUN_140F2D6F0) ported as the dated previous day, unread. Worktree gate runs must set `PESRECOMP_PY` (else `pesemu_relocated` skips).

- **I2a-0 (session 122) limits:** (1) the gates and both audits start from dumps (entries unknown), so the new paths (setup entries,
  handlers, apply step, renewal walk over entries, entry fee cap) run only in `user_entries_test` and constructed careers; an
  integrated-audit step on a constructed career is proposed (user decision). (2) Not modelled: the session-start top-up
  (0x140F087B0), AddSlot's 40-slot table, the job change's second setup call, ContractOption_LoadFromSave, contract kinds 2 / 3.
  (3) Dump-loaded Worlds: the apply step is skipped (the pre-122 shortcut) and the fee cap of a squad player stays unsupported. (4) The
  apply step is a Windows-only reading (no PS4 twin located); probe 98 is one snapshot, no capture of the handlers or the apply step.
  (5) The renewal acceptance's "has a tracker entry" test uses the live entry when known (the 40-slot table stands for it otherwise).

- Session 121: the user squad's tracker-entry contracts (their offer value = UserOffer_FeeCap of a squad player not on loan) are not held; offer_fee_cap returns nullopt there. Blocks an exact record value +0x24, the valuation and the club pick's fee filter (I2a-0). Probe 46 holds no RNG state: the pick's draws cannot be replayed from it (candidate-set checks only).
- Integrated audit IA1 (session 120; `docs/integrated-audit-criteria-2026-12-12.md`): the club pick (PickClubs) is not ported, so every
  roll hit is kept and none of its draws is taken (the stream leaves the game's after the first hit); manager lists of types 1, 2, 4,
  5, 6, 10, 11, 12, 14, 17, 20, the matured-record map, the lineup cancel and the tracker gate keep their defaults (reported per step);
  manager lists 8 / 9 / 13 read only the dump's recorded user matches (the model's matches have no ratings); the pending list starts
  empty (assumption: the probe 38 dump does not carry it); player events run once per stop (per-date shortcut); `matured` is set on the
  hit, not on offer registration (I2b). The `ia1` references are a regression record, not original-game evidence.

- Path I stage I1 (session 119; criteria section 5): no generator yet (I2; the caller supplies the offer terms); an accepted incoming
  offer posts the reply round and marks `first_unsupported` instead of executing (I3); the PlayerContract of an incoming transfer stays
  registered (the game's release from the CPU agent's store is unread); messages 82 / 83 and the follow-up sub_140F06470 after a list-1
  insertion are not reported; command 2 searches list 1 only (`shortcut:`); the tracker step's handle-set removal stays
  PlayerContract-only (TeamContract handle unread); AddNegotiation's list-0 "buyer is the user club -> nothing" branch not added.

- C26b (promoted 2026-12-07, session 97; residuals, each tracked): the state-3 overage youth leave (FUN_140F17080) is ported since session 146 except its message (S1d) (before: those
  records retire by the age rule; session 99: it also posts the user-move message 0x10C0015 -> status 7, examine with A1 for youth
  departures and free-pool counts); dword +0x158 and +0x140 bits 30-31 are not modelled; the winter club-less release gate (user club
  IccEligible == 0) is the summer reading applied to argument 0, without a winter per-record game check. Decisions exact on the probe
  47 switch only; placement draws are the game's rule, not verified generator state.
- Outstanding investigations (user decision 2026-12-12, not completed in session 116): (a) response ordering: probe 101 observed day-step
  answers player before club and submit-time answers club before player; the port reproduces both orders, but why the day step orders
  them that way (agent list order) was not read statically; (b) TeamContract payload +0xC / +0x10: equal in every probe 101 contract,
  the "first fee" reading of +0xC is still a guess; needs a case where they differ (static writer read or a capture). (c) Renewal option
  prune: VM capture scheduled (section 2). (d) CloseSlot side effects ("End negotiations"): mandatory before A7 closure.
- U2e (merged 2026-12-12, session 116; behavioural, static, probable; probe 101 agrees for one run): the option prune ported for user
  drafts only (bonus value 0, default ResellOption); the BuyOutOption prune added in path L (session 118); renewal contracts hold no
  option since C27e (session 118, probe 102); formerly renewal options not pruned
  (probe 102 confirmed the game prunes them all: correction and promotion proposal pending approval; shortcut comment in user_renewal.cpp); the UI flag (status byte +2) is implied by a user-given value;
  the counter's bonus add is static (no capture of a player counter with the add branch); payload copy of options taken as full.
- Path L (merged 2026-12-12, session 118; behavioural, static, probable; probe 102 = outcome check of one run): the game re-registers an
  activated loan contract as a squad entry (new id) and empties its slot; the port keeps the activated contract (apply step not
  ported), so the exercise fails closed until the loan contract is in force and its slot cleared, and contract ids differ from the
  game's. The +24 anchor reaches only the exercise's synchronous answer (not stored in Negotiation). Refused exercises, the queued
  (mode-1) exercise and expiry are static only. Re-offer of a loan with an enabled buy-out refused; an unenabled one re-offered without
  the option (guess). Not ported, reported: 0x10C0017 listeners, the loan TeamContract's end, ContractStation_PostDeal_C/_A's
  unregistration of non-status-4 ids (pre-existing).
- U2d (merged 2026-12-11, session 114; behavioural, static, probable; no capture of a reply or second round): the user's term edits are
  command input (UI edit layer unread; a fee edit writes fee_first and fee: guess); Contract_OptionIsFixed's byte held since U2e; a re-offer while a round waits for the CPU, exchange players and a loan without a BuyOutOption in its
  rounds fail closed. Probe 101 (session 115): re-offer and accept paths observed (outcome compatible, re-offer draws exact on the
  port's world); "End negotiations" = UserClubTracker_CloseSlot from the UI (not ported as a command); options: see U2e (the port's
  drafts hold value-0 options the game drops). No second counter captured.
- U2c (merged 2026-12-11, session 113; behavioural, static, probable; draws not captured, probe 100 outcome compatibility only):
  answered by the user since U2d. The player counter's bonus-kind choice ported in U2e. Not ported: answer kind 2 (unread score; unreachable from path U). ContractStation_Step's kind-2-round side effects are unread;
  the payload copy is taken as full (probable).
- U2a (merged 2026-12-11, session 112; behavioural, static, probable; no runtime replay of the draws): counter-offers are generated
  since U2c (session 113), later rounds answered since U2d (session 114);
  negotiations the port cannot evaluate (exchange players, a previous contract no longer registered) fail closed and set `first_unsupported` (RNG and negotiation state not the game's from there);
  under Option A the tracker's ordinary expiry still closes such slots after date B, beyond the equivalence boundary. Provisional:
  the daily send's position among run_day blocks 5..8, the league-class rank (+4 = position + 1), the posted round date, the sale
  object. Probe 100 is outcome compatibility only. No mid-day save support (a day's answers are one pass).
- U9 (merged 2026-12-07, implemented with residuals; not exact, not runtime-verified as a whole): progress accumulation below 40
  (draws taken, progress unchanged); its inputs, entry bytes +8..+0x15 and match minutes; the Notify history append; no runtime check
  of the eligible-player list, the Below(n) selection draw and the style change; 8 of probe 81 leg B's 30 DailyStep spans (weekly
  young-roll days) not attributed draw by draw; the august_start scheduling shortcut (`ml_day.cpp` step 3, `shortcut:` comment).
- B10b kind (C25): DefaultKind's 30 (record missing) not modelled (unreachable behind KindGate);
  user-selected kinds >= 0x16 are checked by emulation since session 146 (4,620 cases equal), no capture has one (the game resets the kind wherever InitTraining runs; the port does the same,
  only there); PS4 eboot patch identity unresolved (game-version string 1.00.00; user: v1.08 or v1.03); no Windows static reading of
  DefaultKind / DefaultKindHelper (relocated bodies, not allowlisted).
- A7 stage 2b renewals (session 101, merged as C27 in session 102, master a2ddbf5): game-exact for the creator draws (8 vectors), selection, end dates,
  answer and 31 Jan acceptance; wage write and +0x144 bit 30 static (bit 30 not held); offer value not computed; option consumers,
  gate-field meanings, entry-state-3 writer, handle-set readers unread; acceptance-probability model read in outline, not ported (not
  on the automatic path); UI path unsupported; tracker step runs every calendar date in the port while the game skipped some (probes
  96 / 97; harmless for 1 Jan / 31 Jan, both observed). Criteria section 6.
- A7 (sessions 98-99): every reading is static (IDA decompile, assembly scans, Ghidra second reading on the core functions); no runtime
  capture; probable at most; status names provisional; caller-held read scopes checked statically in session 102 (no observable snapshot on
  ported paths; 17 unported functions to check when ported); game save/load of negotiations unknown
  (VM row 22). Stage 1 / 2a port (master 89dd632, user_tracker.{h,cpp}): no producers; shortcuts marked in code: scouting, agents and
  deal execution still once per stop (tracker / station per date), free-list order guessed, apply-on-activation and messages
  118 / 109 / 0x10C00xx reported only, 100-entry set removal reported only, list-0 subject table and list 2 not ported.
- T7 January (session 98): closed in session 145, see above.
- T7 late-July fix: agents on only; with agents off the same release changes C25 (see queue item 1 decision (a)). A3 acceptance is
  provisional: one game run against our seed spread.
- B3: probe 92's scout block is an audit fixture for the probe38/edit38_1 start, not evidence of a career load's scout state. The +0xE8
  ratings are saved in session snapshots only.
- Pinned exe is 1.01.00; the 1.07.02 update exe and the PS4 eboot are other versions: no assumed equivalence.


## D. Persistent state (current requirements)

- Current save version: v36 (accepted by the user on 2026-12-25). Since v32 (session 145): v33 the club ranking's strengths, v34 the next season's continental lists (both S1c), v35 the treble note of the messages (S1d), v36 the awards, monthly elevens, players of the year, story scenes, followers and the manager's job (S1d). A career cannot be saved while a story scene waits for its answer; the original does not let a day pass then either.
  **Compatibility limit:** a save of an older version is refused with a message, not converted, because it lacks these values and guessing them would change the career. A career in progress must be started again; the program cannot create or store careers for a user yet, so no user save is affected. Reading old saves stays with HOST-2 (S2, host integration). The whole version history stands beside `kWorldSaveVersion` in `src/game/ml/world_save.h`.
- Session 128: EditData +0x1674D94 (user wake date) is held only through its scout writer as `World::scout_list_date` (save v11); its
  other writers are not ported (section 3), so the saved value is incomplete for the window-status reader (not used by the port).
  Session 130 (branch `wake-date`): renamed `World::user_wake_date`, same slot; the sweep and the scout no-result write keep it; the
  menu writer (TeamSelectRequest dialogs) is not produced by the port.
- Host save format `src/game/ml/world_save.{h,cpp}`: `save_career` (persistent state, fresh-process values for generators, latch,
  renewal table, agents' layers) and `save_session` (everything). Every new World field: `world_state.h` (hash, size guards), the
  loader, `world_save.cpp` (field saved, `kWorldSaveVersion` raised).
- Not in the World yet: the Agent club plans, the national-team job (+0x1798AB4), user training entry bytes +8..+0x15, the record word at +0x1676324 + 0x186A4 and the second table at +0x72B24.

## UI-4 (2026-12-31)

| Row | What it was | Limit while open |
|---|---|---|
| **UI-P20** | **What the save has no place for** (2026-12-30; **display**): "explained once" of Skip Match, and what the manager has seen (marks of something new). Next save version, **UI-4** | the explanation comes again in each opening; no marks | **Closed 2026-12-31:** the explanations are kept since save version 47; the marks of something new are in UI-P11.
| **UI-P5** | **Windows that are not 16:9:** the stage is fitted in and the rest stays black; what the original does there was not read | the picture in such windows | **Closed 2027-01-01:** the original does the same, seen and captured in the lab copy at 1280 x 1024 and 1720 x 720. |
| **UI-P17** | **Development sheet: the forecast of a player's ratings** (2026-12-30; **display**, probable): the times to come are the ported training growth on a copy of the player; the past half years need the history of ratings, which the career does not keep, and a way back for players without one (0x141532D10, read in part). To be read: who adds to the history. **Not built in UI-4; goes to UI-6** (user, 31 December 2026); the history needs a new save version | the page shows no curve **Solved in UI-6, 1 January 2027: ratings of the half years kept in saves (version 49), forecast from the daily growth's code, both pages compared with captures; FINDINGS of the day.** |
| **UI-P19** | **Affection of players on loan** (2026-12-30; **display or mechanic: open**): the second byte of the squad meter's row; who writes it is not found. No value is shown until it is read. **Not found in UI-4; goes to UI-6** (user, 31 December 2026) | the column stays empty for them **Solved in UI-6, 1 January 2027: 0x141508690 is the writer; display only; built, static, no capture; FINDINGS of the day.** |
| **UI-A15** | **Entries that need Konami's servers:** the original's own answer without a connection | ours said "not available" | **Closed 2027-01-01 (stage UI-8):** eFootball, myClub, Friendly Match Lobby, Team Play Lobby, the live update, Online Settings and the first start show the original's message; "Legal and Privacy" is stepped over as in the original. Nothing here opens a connection |
| S2-B-1 | The second question of the first press conference (scenes 0 to 5): which answer the record keeps | 30 points for the first of the three answers at most | **Closed 2027-01-02 (stage UI-9b):** both are kept; the first moves followers and points, the second is read by the news report only. Save version 51, asked in the menus and in the terminal; static, FINDINGS of the day |
| S1D-8 | The report of a stop (0x141275C80) and the followers its entries bring (0x1421847A0) | the shown total of followers | **Closed 2027-01-02 (stage UI-9b):** built; the rule equals 11 captured reports of three clubs. Stories that are not told bring none: UI-P31 |
