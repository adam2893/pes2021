# S1d inventory (news, messages and narrative)

Started 2026-12-02. Each row is a game behaviour that produces a message, news item or narrative event, found while working on another
stage and kept here so it is not lost when presentation and news systems are implemented. Rows carry their evidence and status; the
plan for S1d (plan section 38) decides the order. Milestones and acceptance criteria: `docs/ml-career-lifecycle-plan.md` (N0-N5).

| ID | Behaviour | Game code (evidence) | State the model already holds | Status |
|---|---|---|---|---|
| N1 | Qualification message: on calendar event 0x34 or 0x32 days, ML_DayDriver checks whether the user's club (EditData_FindTeamByKind kind 3) is in the stored next-season list of one of three regulations (table 0x1428D4144), and on the first hit posts `Manager_Messages_Post` message 0x5C to the manager record (EditData +0x1798AB0). | ML_DayDriver 0x141304810 -> `Competition_Regulation_StoredListHasTeam` 0x141547550 (row +0x234, count +0x30C bits 22..28); decompile 2026-12-02, FINDINGS "B5 C8" consumers. probable | `World::next_entrants` (the stored lists; loaded from row +0x234, saved by world_save). The three regulation ids at 0x1428D4144 are not read yet. | not implemented; read the table and the message 0x5C payload first |
| N2 | MLCoach schedule entries: for each regulation of a static table (events 0x39 / 0x3A strings), when a team is in its stored next list, 0x1413B09F0 adds a dated entry to MLCoachComponent +0x2C8 (Competition_Team_IccEligible picks the date word). | `MLCoach_ScheduleStoredListEntries` 0x1413B09F0 (guess name); decompile 2026-12-02. guess | `World::next_entrants` | not implemented; purpose not read (may be UI/calendar rather than news) |
| N3 | Owner objective news posts, AssignSeason and the owner meeting. | handoff section 2 (B7a "not done"), B7b | objectives state (`World::objectives`) | not implemented (B7b) |

Rule for adding rows: name the game function and its evidence level, the World state the message needs, and whether that state is
already persistent (saved by `world_save`). A message whose state is not persistent needs that state added first.

## N0 scan (2026-12-04): every call site of `Manager_Messages_Post` 0x1414DC4E0

Tool `private-reference/s1d/scan_msgpost.py` (results `private-reference/s1d/msgpost_sites*.tsv`): 83 direct call sites in 54 functions;
the message id (`*r8`, record +0) resolved by a window scan on 81 sites (60 distinct ids; heuristic: the dword stored into the r8 slot), `?` = not resolved (register or
computed id: read the site). Record layout (0x38 bytes at manager +0x80A98, 200 slots, id 0xFF free; ids 0x36 capped at 16 and 0x37 at
10 live records): +0 id, +4 / +0xC / +0x14 three u64 payloads (player keys or values), +0x1C team handle, +0x20 six bytes, +0x28 /
+0x2A / +0x30 u16, +0x2C u32, the post date (today when the argument is Date_Invalid). Next for N0: per function, read the trigger and
the payload, then group (owner, transfers/contracts, youth/retirement, injuries, scouting, competitions, management lifecycle).

| poster function | message ids @ call site |
|---|---|
| FUN_140b6f170 | 0x37@140b6f400 |
| FUN_140cc19d0 | 0x6e@140cc2320, 0x71@140cc262c, 0x70@140cc2768 |
| FUN_140efc120 | 0x36@140efcd77, 0x1d@140efcf2e |
| FUN_140f03f20 | 0x4f@140f041d6, 0x51@140f044ed |
| FUN_140f04c70 | 0x76@140f05636, 0x6d@140f0577e |
| FUN_140f05e60 | 0x65@140f06412 |
| TransferManager_ExecuteDeal_Mode0 | 0x1c@140f165b5 |
| FUN_140f1b6d0 | 0x2f@140f1b85a |
| ScoutComponent_Step | 0xb@140f2017f |
| FUN_140f2a530 | 0x66@140f2b23e |
| ComAgent_Unk_PostsSingleDeal_B | 0x6a@140f2e562, 0x67@140f2e704 |
| PlayerEvent_DailyStep_K10 | 0x66@140f2f260 |
| ComAgent_Unk_PostsSingleDeal_A | 0x66@140f30058, 0x68@140f3027b |
| FUN_140f6a830 | 0x30@140f6aa6a |
| FUN_140fa21b0 | 0x3b@140fa2839, 0x3b@140fa2998, 0x3b@140fa2b03, 0x3b@140fa2caa |
| FUN_140fa4820 | 0x3b@140fa4abb, 0x3c@140fa4bf7 |
| FUN_140fa7c90 | 0x69@140fa7fe1 |
| YouthManager_PostPlayerLeaves | 0x16@140fac4b4, 0x16@140fac920, 0x16@140facabe |
| FUN_140fad736 | 0x31@140fad81e |
| EventContractListener_ManagerJoins | 0x2d@140fb96f8 |
| EventContractListener_ManagerMoves | 0x6b@140fb9ce1 |
| FUN_140fc4130 | 0x11@140fc44df |
| FUN_140fc4bf4 | 0xf@140fc4d0b |
| FUN_140fc7290 | 0x5d@140fc7782 |
| FUN_140fcd5f2 | 0x3a@140fcd6fc |
| Retirement_RollFlags | 1@140fd0799, 1@140fd0855, 1@140fd09d0, 1@140fd0e5a |
| FUN_1412dcb1f | 0x34@1412dcc48, 0@1412dcd4e |
| ML_YoungPlayer_WeeklyRoll | 0x33@1412de221 |
| FUN_1412e0221 | 0x25@1412e0300 |
| FUN_1412e0a0d | 0x33@1412e0b07 |
| FUN_1412e0bab | 0x26@1412e0c91 |
| FUN_1412e13eb | 0x32@1412e1531 |
| MLUser_WeeklyStep_Kind2 | 0x33@1412e196b, 0x32@1412e1bd9 |
| FUN_1412e1c80 | 0x33@1412e2020, 0x32@1412e228f |
| ML_DayStep_Outer | 0x1b@14130147e |
| ML_DayDriver | 0x38@1413057a4, ?@141305b8b, 0x5c@14130643d |
| FUN_14130bad0 | 0x62@14130bb6d |
| FUN_14130c940 | 0x63@14130d0f7 |
| UserNationalSquad_Update | 3@1413186a5 |
| FUN_14131a330 | 0x3e@14131be46 |
| FUN_14132480d | 0x46@141324bc6, 0x47@141324c42 |
| FUN_1413254c0 | 0x5b@1413259fe |
| FUN_141325d00 | 0x49@141325f88, 0x4c@141326583 |
| FUN_141328af7 | 0x39@141328bc8 |
| MLObjectives_EvaluateActive | 0x56@14132d37e, 0x57@14132d413 |
| MLObjectives_EvaluateFlagged | 0x56@14132d6ca, 0x57@14132d75e |
| MLObjectives_EvaluateMatchTasks | 0x57@14132da0d |
| MLObjectives_DayStep | 0x54@14132def5 |
| Player_InjuryCountdown | 9@14132fa5f, 4@14132ffa6, 8@14133007e |
| ML_UserClub_DailyUpdate | 0x29@14133071e |
| ML_Finance_DailyGameMode9 | 0x72@14133d409 |
| FUN_14134aafa | 4@14134b43c, ?@14134b4d6 |
| FUN_141589b64 | 0x58@141589c6f, 0x30@141589e4a |
| FUN_14218e350 | 0x73@14218e3d6 |

**Message store in the dumps (2026-12-04):** the manager record is EditData +0x1798AB0, so the store is EditData +0x1819548 (200 x
0x38). Probe 40 dump 19: 79 live (all id 0x1B); probe 43 dump 30: 62 (61 x 0x1B, one 0x42); probe 45 dump 19: 68 (66 x 0x1B, 0x3F,
0x46). N1 (store in the World, loaded/saved/hashed) and N2's per-day checks can therefore run offline on the existing probes.

**N2 triage (2026-12-04, `private-reference/s1d/msg_days.py`, probes 38/40/42/43/44/45, consecutive dumps incl. multi-day pairs):**
posted by id: 0x1B 94, 0x16 20, 0x33 15, 0x76 10, 0x3F 9, 0x3B 9, 0x54 8, 0x42 8, 0x2A/0x1F 4, 0x2E/0x30/0x2F 3, 0x63/0x46/0x23/0x36
2, nine others 1. Freed: 0x1B 46, 0x16 20, 0x3F/0x42 11, 0x33/0x2E/0x76 10, ... (the store has an expiry or read-delete path). Slots
also change id in place (0x2E->0x56, 0x33->0x2E/0x42/0x57, ...): records are rewritten, not only posted. Ids seen in captures but not
resolved by the N0 scan (0x1B, 0x3F, 0x42, 0x2A, 0x1F, 0x2E, 0x23, 0x46, 0x41, 0x47, 0x1A, 0x54, 0x13, 0x0F, 0x72): posted through the
12 unresolved sites or another writer; read those next. Order for N2: 0x1B (most frequent), 0x16 (YouthManager_PostPlayerLeaves),
0x33 (weekly user training), 0x76, 0x3B (FUN_140FA21B0 / FUN_140FA4820), 0x3F/0x42.

**Lifecycle skeleton (2026-12-04, `private-reference/s1d/notes.md`):** a second poster FUN_1414DC330 (31 call sites, not yet in the N0
table), remove-by-ids FUN_1414DC910 called once from ML_DayDriver (0x1413060C6: the daily purge), record clear FUN_140AC6EA0 (15 call
sites: reply/read paths). Message 0x1B (competition finished) poster read in ML_DayStep_Outer.

## N0 second scan (2026-12-24, session 146): the call sites of `Manager_Messages_PostRecord` 0x1414DC330

The second poster takes a ready-made record of 0x38 bytes whose first word is the message id; it uses the same free-slot rule and the same caps as `Manager_Messages_Post` (decompile, probable).
Tool `private-reference/s1d/scan_postrec.py` (result `postrec_sites.tsv`): 31 direct call sites, 30 resolved. Method: the last constant stored into the record before the call; static, not checked on captures yet.

| Function | Message ids at the call sites |
|---|---|
| FUN_140b865f0 | 0x6F |
| FUN_140cc19d0 | 0x6F (three sites) |
| FUN_140ef91e4 | not resolved (the record comes from elsewhere) |
| SdComponent_OnDealExecuted_StatusSeven 0x140EFAB50 | 0x40 |
| SdComponent_OnUserMove_StatusSeven 0x140EFC120 | 0x1F, 0x23, 0x41, 0x1C |
| UserClubTracker_AddNegotiation 0x140F093E0 | 0x2E, 0x52, 0x53 |
| TransferManager_ExecuteDeal_Mode0 0x140F15770 | 0x42 |
| FUN_140f62b3a | 0x3F |
| FUN_1412eddb0 | 0x75 |
| 0x141338290 and 14 functions from 0x142196370 to 0x1421A38C0 | 0x74 |

With this scan the ids 0x1F, 0x23, 0x2E, 0x3F, 0x41 and 0x42, which captures show and the first scan could not place, have a poster. The last three without one (0x13, 0x1A, 0x2A) are the second outcome of sites already listed (package A below).

## Story scenes (2026-12-24): the classes that decide when a scene is shown

14 of the 15 posters of id 0x74 are virtual function 2 of classes in the namespace `mode::offline::ScenarioJudge`; the fifteenth is `process::InfoEventML` (function 1). The program's type information names 205 such judge classes in 17 groups
(tool `private-reference/s1d/rtti_scenes.py`, list `scenario_judge_classes.txt`). Confirmed: the class names and which functions belong to them. What each class tests and what a scene changes: package A below.

| Group | Classes | Group | Classes |
|---|---|---|---|
| SeasonObjective | 27 | DerbysFootsteps | 10 |
| LockerRoom | 28 | Turnover | 8 |
| LateLeague | 24 | FirstConference | 7 |
| Other | 23 | InjuredPerson | 7 |
| DerbyAgain | 22 | PreSeason | 7 |
| LeagueHasBegun | 17 | Dismiss | 6 |
| AcquisitionNegotiation | 5 | DeadlineDay | 5 |
| Robbery | 4 | ContractRenewal | 3 |
| ReleaseNegotiation | 2 | | |

Related classes for the reading: `mode::offline::ScenarioFuncJudge`, `ScenarioFuncObj`, `ScenarioPostProcess`, `ScenarioTaskInfo`, `OfferControlChapterDeadLineScenario`, and the mails `process::mail::ScenarioSeasonTaskFirst` and `ScenarioSeasonTaskBonus`.


## Package A result (2026-12-24, session 147)

Two tables hold one row per item; the columns are explained here. Both are generated from private tools (`private-reference/s1d/make_messages.py`, `make_scenes.py`); evidence and addresses: FINDINGS, entry of 2026-12-24 "S1d package A".

- `docs/s1d-messages.tsv`: 88 message ids. `lifetime` = which purges the message survives, `mode` = ML, BAL (Become a Legend) or both, `port_today` = whether the rule behind the message exists in the port, `package` = where it is handled, `mail_class` = the game's class that shows it. `mail` = the number of the mail that tells the message (position in the game's list of 100), with static or capture (number of captured mails equal field by field); none = no mail condition looks at it; empty = the message belongs to a later stage and its mail was not read.
- `docs/s1d-scenes.tsv`: 205 story scenes. `stage` = who can support it, `pass` = 0 for the daily pass and 1 for the second pass (31 scenes, 28 of them locker room), `series` / `next_series` = the story line, `start` = open or locked at career start, `effect_values` = the effect row (f followers in percent, a match point factor, b morale, one value per answer; c = who gets the credit), `inputs` = the named career values the test reads, `unnamed_inputs` = how many more functions it calls, `status` / `career_effect` / `evidence` / `milestone` = how the port stands (next section "Accounting of the 205 scenes").

### Messages

| Package | Ids | What is needed |
|---|---|---|
| B | 41 | the rule exists or needs only existing state; the message has to be stored |
| C | 5 | posted by a user action on a screen (transfer list, negotiation); needs an input, not a rule |
| D | 13 | the rule itself is missing: awards of a match day (0x0F also raises the player's rating), condition check (0x29 to 0x2C), position training (0x34, 0x35), emergency signing (0x1E), role change (0x39), monthly best eleven (0x63), 0x3A |
| F | 2 | story scenes (0x73, 0x74) |
| S1e | 9 | job offers, manager moves, dismissal, national team, coach market |
| ME | 2 | injuries inside a played match |
| BAL | 16 | never posted in a Master League career |

No id seen in a capture is without a poster. Every message is removed at the next stop of the day loop except 0x03, 0x1B, 0x37, 0x6E, 0x6F and 0x70. Still open: what frees 0x1B after 70 to 85 days.

### Story scenes: how they work

1. A pass (the game's `process::InfoEventML`) goes through the 205 scenes in id order: the id is the priority. Every open scene of the pass whose test holds is shown; there is no draw. After a dismissal no scene is shown. Of the locker room series only one scene per pass is shown.
2. A shown scene stores its state, date, players, clubs and competition in a record of 0x88 bytes. Its siblings of the same series are closed and the next series of the story line opens (15 story lines; two series are free).
3. The career changes when the manager closes the scene's screen (`menu::MenuModeReportEvent`), with the answer chosen there: follower total, match point factor (0 to 100), morale of the scene's player, and for some scenes the season's objective or the dismissal.
4. The follower change also names a star player or a club. That is the condition of the doubled income per player, which finding F4 of 2026-12-02 had left open.

| | Scenes |
|---|---|
| Test is the constant "no": never shown | 67 |
| Existing career state is enough | 122 |
| of these: change followers, points or morale | 35 |
| of these: set the season's objective | 17 |
| of these: only shown, recorded and read by later scenes | 69 |
| of these: lead to a dismissal (S1e) | 1 |
| Dismissal group (S1e) | 5 |
| Need a player's match statistics (match engine) | 6 |
| Become a Legend only | 5 |

### Accounting of the 205 scenes (2026-12-25, for the closing of S1d)

Every scene has one status in `docs/s1d-scenes.tsv`; the numbers below are counted from that table by its generator.

| Status | Scenes | Changes the career | Milestone of what is missing |
|---|---|---|---|
| **Implemented** | **104** | 54: 35 followers, match point factor or morale; 17 the season's objective; 1 the price of a player (71); 1 the dismissal (33: shown, its effect is not ported) | none; scene 33's effect S1e |
| **Deferred: match engine** | 6 | all 6 (followers, factor) | match engine: 46, 47, 62 to 65 need a player's match statistics |
| **Deferred: dismissal** | 5 | 3 of 5 (149 and 150 only tell it) | S1e: 149 to 153 |
| **Deferred: presentation backlog** | 18 | none | UI milestone, obligation S1D-11: 66 to 70, 72, 74, 76 to 84, 184, 204 |
| **Unsupported: other game mode** | 5 | none | none: 180, 181 and 200 to 202 are shown in Become a Legend only |
| **Never shown by the original** | 67 | none | none: the test is the constant "no" |
| **Together** | **205** | | |

Evidence, kept apart (column `evidence`):

| Part | Runtime-confirmed (captures) | Emulator-confirmed | Static only |
|---|---|---|---|
| Condition of the 104 | 4: scenes 2 and 9 (probe 56), 4 and 11 (probe 115); these are in the emulator's count too | 103 | 1: scene 71 (reading and unit test) |
| Effect at the close | the same 4 | none | the others that have one: effect table and disassembly |
| Order, series rule, records | first stop of two careers: all 205 states equal | | the opening of the next series: PS4 build and captures, probable |
| Status of the 101 others | | | all: the test's code was read |

Of the 104, 40 are only shown, recorded and read by later scenes; 10 more only post a message.

| Group (real / all) | When |
|---|---|
| FirstConference (7/7) | career start; by the club's licence, star band and tier |
| SeasonObjective (27/27) | _1: first day or season start, by tier and confederation; _2: event 6 day, by table place and qualification; _3: event 32, by the result of the objectives |
| PreSeason (5/7) | _1: pre-season tournaments (regulations 105 to 107), a player above 21 or below 22 with the best rating; _2: tournament over, the player's growth after the first scene |
| LeagueHasBegun (12/17) | _1: before the first league match; _2: after it, by result; _3: semi-final or table position |
| Turnover (7/8) | _1: before a match, by the standings against the opponent and a player's morale; _2: after it |
| DeadlineDay (5/5) | last day of the window; three of them only in 2020 |
| Robbery (3/4), AcquisitionNegotiation (4/5), ContractRenewal (3/3), ReleaseNegotiation (2/2) | state of the user's negotiations and messages 0x6E to 0x70 |
| DerbysFootsteps (8/10), DerbyAgain (17/22) | before and after a derby of the user's club, earlier scenes, results |
| LateLeague (3/24) | end of the league: remaining matches and table |
| InjuredPerson (0/7) | never |
| Dismiss (5/6) | from 2021: league result, table place, tier (S1e) |
| LockerRoom (12/28) | second pass: competition round, leg and results; two are Become a Legend |
| Other (18/23) | award days (events 27 to 30), club period, messages; three are Become a Legend |

Shared code: the 205 tests have the same frame and 127 distinct bodies; about 40 shared conditions cover them (calendar event, next match, table place, league tier, round, result, derby kind, negotiation state). 169 of 205 effects are the same function with a table row, 5 are empty, 31 use 24 special bodies, 17 of these only pass the answer to `OwnerObjective_AssignSeason`.

### Coach market (found on the way, handed to S1e)

At the start of a transfer window three clubs swap their coaches in a ring (message 0x30; 33 changes in the captures, three per window). Each club also takes the coach's tactics and a new line-up. The port does not do this. It shares its component with the manager's job offers, so it belongs to S1e (`docs/s1b-obligations.md`, S1D-1).
