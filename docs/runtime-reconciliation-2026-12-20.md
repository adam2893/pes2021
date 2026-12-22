# Runtime verification reconciliation (session 137, 2026-12-20)

User decision "Session 137 later" (`docs/user-decisions.md`): reconcile every row of the 17 December plan (`docs/vm-capture-queue.md`,
grouped plan of session 131) against the register, `docs/s1b-obligations.md` and the acceptance matrix; static-first means targeting
runtime captures, not replacing them. Formal S1b acceptance is paused until this programme is reviewed.

## Why only two probes ran after the VM returned (2026-12-19)

The VM came back on 2026-12-19. Probe 103 (runs A and 103b) ran that day, the only group A row that was ready. Afterwards the session
work went to offline items (A1 fix, T7-A8-1, V5-1 and its conditions) and no further group was prepared or launched. That deferred
runtime work which the plan had marked mandatory, against the standing authorisation to start staged probes. Corrected from session 137:
probe 104 (I3b) staged and launched the same session, and the register is reconciled below.

## Register corrections found while reconciling

The register (`docs/vm-capture-queue.md`) is stale on several rows: work was captured but the row still reads staged / not staged.
- Row 19 (B10b training growth): **captured 2026-12-04 by probe 81 leg B** and used as confirmed evidence in session 82 (FINDINGS
  "session 82"). Not "ready".
- Row 13, scout part (B3 audit start): **captured by probe 81 leg A** (session 86 replay, FINDINGS "session 86"). Process 23's score map:
  captured in leg B and used in session 87. Only the January variant stays open (no late-December save exists in the lineage).
- Row 6 (probe 77, competitions): **probe 77 ran** (2026-12-02; B5 standings comparator, lifecycle and port read from it). Which of
  C2, C29, C28 and reg 155 its criteria closed needs the row-by-row check (task R1 below).
- Row 1 (probe 66e): emulation (probe 66f) reproduced ScoutComponent_Step exactly on 2026-11-29; game_2 / game_3 outputs exist in
  probe66e/. Probably superseded; confirm against U10 / T1 (task R1).

## Reconciliation by row

Class: **M** mandatory for S1b, **O** useful but non-blocking, **L** later milestone, **S** superseded by sufficient evidence.
Cost: VM wall time including game start under cdb; user = manual steps.

| Row | Purpose / subsystem | Current status | Captured? | Static resolution | Class | Readiness / cost |
|---|---|---|---|---|---|---|
| 0 | 75/76 fatigue-injury roll | done 2026-12-02 | yes | - | closed | - |
| 1 | 66e scout step pre-values (U10/T1) | register: staged | game_2/3 outputs exist; 66f emulation exact | emulation replays the game function exactly | S (confirm R1) | - |
| 2 | 67 user-match squads | done | yes | - | closed | - |
| 3 | U12 gate EditData +0x1787A4E | not staged; writer unread | no | no | O | offline read first |
| 4 | 74 owner objectives | done | yes | - | closed | - |
| 5 | C22 WC qualifier pot order | not staged | no | no | O | needs a career crossing 5 Aug 2020 (group D new career) |
| 6 | 77 competitions (C2, C29, C28, reg 155) | register stale: probe 77 ran 2026-12-02 | yes (partly) | - | O (R1: which criteria remain) | - |
| 7 | U20 / U22 / C32 stamina, trait-10, penalties | not staged | no | no | O | opportunistic, group B |
| 8 | K9-R1..R5, R7 creation branches | not staged; needs edited data | no | no | O | group H |
| 9 | D2b user player table | done offline from dumps | yes (existing dumps) | - | closed | - |
| 10 | UI screenshots | not staged | no | - | L (UI milestone) | 10 min, manual |
| 11 | C21 key 12 (2023 build) | captured (probe 114) | yes | keys 12 and 13 confirmed for 2023; port fixed (f96c5dd) | O | done; the July 2024 knockouts (regs 42, 43, 45) have no capture |
| 12 | 70 agent layer state | done 2026-11-30 | yes | - | closed | - |
| 13 | 73 / 81: January pass (T7), score map, scout block | late-July, score map, scout block captured; January open | partly | no | M (January part, T7 A3 volumes) | no late-December save: a long sim from 26/6/2022 or 29/8/2022 (about 2 h, scripted Proceed) |
| 14 | C28 residual, Copa Argentina row | not staged | no | model's deferred row matches probe 45 | O | group E |
| 15 | C2 play-off held-club rule | not staged; case must occur | no | no | O | group E, opportunistic |
| 16-18 | 78-80 management lifecycle, sacking | not staged; L0 / N5 reads not done | no | no | L (S1d / S1e; matrix row 7, confirm) | later |
| 19 | 81B B10b training growth | register stale: captured 2026-12-04 | yes | - | closed (confirmed, session 82) | - |
| 20 | C26a loan returns post-match draw | not staged | no | static C26a reading | O | group B run B2 (below) |
| 21 | days-out countdown vs growth | not staged | no | no | O | group B run B2 if an injured user player exists |
| 22 | 98 A7 persistence | done 2026-12-09 | yes | - | closed | - |
| 23 | A7 item 3 club-less u21 stock, season 3+ | captured (probe 114) | yes | the game accumulates as the port with agents on; winter reset age fixed (dff43ce) | M | done |
| 24 | 99 path E purchase | done 2026-12-10 | yes | variants static | closed (variants O) | - |
| 25 | 103 V1-V6 (I3b, V5) | run A / 103b analysed; V5 fixed (V5-1 merged e02dbd9) | yes | PC status unanswered after two static passes | M | **probe 104 run 3 done 2026-12-20: answered** (incoming PC status 3 from creation, TC round B = window end; FINDINGS "Session 137"); remaining: the creation writer (static) and the port fix |
| 26 | wake date +0x1674D94 | merged statically (wake-date); capture confirms | partial in probe 104 (daily words) | all four writers read | M | probe 104 logs the daily words; the pending-purchase variant needs a user offer (group A run A2) |
| 27 | inbox routing (other-buyer closes) | not staged | no | routing unread | M | group A run A2 (after a user purchase executes) |
| 28 | even-year calendar 0x15 / 0x16 stops | answered (probe 47, session 145) | yes (2022) | nine stops probable | M | needs a save before 25 May 2022: group D (new career to May 2022, about 1 h scripted) or an older lineage save (check VM backups first) |
| 29 | settings non-default values | not staged | no | per-value consumers read | M | group D: two fresh careers, branches by checkpoint; manual career creation |
| 30 | August-start first July (23 moves) | not staged | no | origin unknown | M | group D: fresh August-start career, daily dumps through July |
| 31 | search exclusions during a user negotiation | not staged; dump list offline | no | rule probable | O | group A run A2 |
| 32 | A1-V1 refused kept regen | probe 113 (forced) | yes | A1-2 corroborated | M | group B run B2: dumps before / after the 1 July 2022 switch; force the roster only if no case occurs |

## New runtime obligations since 17 December

| Item | Purpose | Class | Plan |
|---|---|---|---|
| I3b PC status (row 25 extension) | who sets the incoming PlayerContract to status 3 before ProcessDeal; static failed twice | M | answered by probe 104 run 3 (runs 1-2 failed: probe script errors) |
| V6 move date | the accepted deal's execution date (30/8 inferred) | M (A7 row 5) | EditData d0..d4 captured (runs 1 and 3); roster comparison offline pending |
| V5-1-V1 | who clears the day-advance bytes +0x201BC / +0x201BD | O | write watch on both bytes in any multi-day advance (cheap; add to a group A / B run) — answered by probe 112 (session 144): set once per stop by BeginScene_Update / RefreshTodayEvents, cleared by protected .impdata code; no writes on passed days |
| A1-V3 | overage youth at no club when the club is not ICC-eligible | O | needs a non-ICC user club save; later |
| A1-V4 | agents-off winter refused regen | O | port-side model question; static |
| T7 A3 | independent game volume runs | M (T7 criterion) | group C season-3 dumps double as volume data; January pass = row 13 |
| T7 A8 | FL27 fixture five-season run | M (T7 criterion) | corrected in session 145: offline run on the Mac by the approved criteria (start from a season switch); no VM time |

## Grouped sessions (reassessed)

Ordered by value per user minute. Every run keeps the probe rules: hardware breakpoints only, no hot breakpoints in a shared run,
guarded dumps, simulation closed before the probe stops, saves backed up and restored.

- **A1 (done): probe 104** (three runs; run 3 answered I3b), 29/8/2022 save: rows 25 (I3b PC status), V6 move date, 26 (daily words). 4 breakpoints, none hot.
- **A2 (done 2026-12-20, probe 105):** Davies purchase executed 31/8; rows 26, 27, 31 captured but their criteria are open (observations in FINDINGS "Session 137"); the V5-1-V1 write
  watch was not captured (day-advance object address unknown statically); row 27 needs a
  static read of the executed purchase's handler before a targeted rerun. Original plan: 29/8/2022 save: a user purchase offer placed and left pending (rows 26 variant a, 31), then accepted
  and executed (row 27 inbox close at 0x140F3F6E0); V5-1-V1 write watch. Manual: place and accept one offer.
- **B2:** 26/6/2022 save (probe 68-74 lineage): rows 32 (1 July switch dumps), 20 (loan returns: PostMatchDraw is per player per match,
  so its own run), 21 if an injured user player exists. Mostly Proceed; matches simulated.
- **C:** 7/3/2023 save (probe 51 lineage), no debugger: rows 23, 11, T7 A3 volume dumps; scripted Proceed with timed dumps.
- **B3 (January):** row 13 January part: long sim to January from the C or B lineage, agent-pass breakpoints only in January.
- **D:** new careers (rows 29, 30, 28, 5): manual career creation; two fresh careers with checkpoint branches.
- **E-H:** optional / later (rows 6 remainder, 14, 15, 16-18, 8, 3, 10).

## Tasks

- R1: done in session 145. Row 1 closed (probe 66f and probe 81 leg A); row 6 closed (probe 77: reg 155 and C28; C29 except reg 131's
  refill; C2 is row 15).
- R2: done in session 145 (register rows 1, 6, 13, 19 and 32 corrected).
- After probe 104: analyse, then stage A2; prepare B2 and C in parallel offline.
