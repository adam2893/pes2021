# S1b acceptance matrix (draft, 2026-12-20, session 136)

Status: **preparation draft, not an acceptance claim.** Final S1b acceptance needs the user's approval (user decisions 2026-12-19 and
2026-12-20). This matrix collects the closure requirements of S1b (guide v5 section 18, S1b row; `docs/s1b-obligations.md` section A;
T7 criteria A1-A8, `docs/t7-promotion-assessment-2026-12-05.md`; the settings audit, guide 18.12; the integrated audit,
`docs/integrated-audit-criteria-2026-12-12.md`) and states for each one its status, its evidence level and what blocks it. It points to
the authoritative documents; it does not copy evidence. Obligations are not closed or reclassified here: an item moves only when its own
document records the evidence.

Status vocabulary: **met** (criterion met for its stated scope, recorded in its document), **met-tested-scope** (met on the captures or
fixtures that exist; wider generality not shown), **partial** (some parts met, named parts open), **open** (not met). Evidence levels:
S static reading (decompile / assembly), R regression gates (unchanged behaviour only), D dedicated tests, O original-game capture
comparison, I integrated multi-season audits. Blocker: **local** (offline work), **runtime** (needs a VM capture, register row),
**decision** (needs the user), **later** (belongs to a later milestone by an existing decision).

## 1. Requirements

| # | Requirement (source) | Status | Evidence | Open parts (obligation ids) | Blocker |
|---|---|---|---|---|---|
| 1 | Daily simulation runs multi-season with competitions, condition, contracts, development (guide 18 S1b row) | met-tested-scope | R, D, O (many subsystem captures), I (five-season gates, FC1, IA2) | morale after matches (partial), residual rows of obligations B | local |
| 2 | Comprehensive integrated simulation verification (obligations A, 2026-12-12) | partial | I: gates (CPU, idle), FC1 fresh + save / resume, IA1, IA2 (eight scenarios, both modes); coverage matrix `docs/verification-coverage-matrix-2026-12-12.md` | IA2 accept-offer paths end at the I3b boundary; IA loan-then-buy scenario (approved, not built; new reference needs approval); agents-on integrated run (IA4) | local + runtime (row 25) |
| 3 | Calendar correction promoted before multi-season results count (obligations A) | met | C27f (session 124) and successors | nine even-year 0x15 / 0x16 stops probable (row 28) | runtime |
| 4 | Settings coverage audit (guide 18.12) | partial | S, D (`docs/settings-audit-2026-12-17.md`) | S131-2r ScoutComponent_CallerA (M); row 29 non-default values | local + runtime |
| 5 | A7 full user lifecycle: purchases, counters, loans, renewals, incoming offers, end negotiations (obligations A, T7 A7) | partial | S, D, O (probes 98-103 outcome checks) | I3b execution of an accepted incoming offer (row 25 run B captured; V6 follow-ups open); inbox close of other-buyer negotiations (row 27); wake-date confirmation (row 26) | local + runtime |
| 6 | T7 CPU transfers, criteria A1-A8, agents-on gate comparison, recommendation, approval (guide 18.8; residual 1 = M) | partial | see section 2 | A2 probe 73 generator state (capture); A3 independent game runs; A6 club lists; A7 (row 5); A8 fixture run; promotion decision | local + runtime + decision |
| 7 | Gate E management lifecycle, S1d N0-N5, S1e L0-L5 end to end (obligations A) | open | S (partial reads) | rows 16-18; by decision these belong with S1d / S1e closure | later (confirm with user) |
| 8 | Physical save files, restart semantics, save-format migration (obligations A) | partial | D (save v31 round trips; older versions refused by policy) | file I/O, host commands, agents' layers on a game load, in-process load vs restart | local + decision (migration policy) |
| 9 | Idle-user audit invariants; D2b gates assessed (obligations A) | partial | I (idle audit) | roster below 11 / 18, owner field (pre-existing categories, documented) | local |
| 10 | Constructor record initialisation audit (obligations A, session 108) | open | f147 equal on probe 62 | PlayerRecord_Init / Unpack / Copy bits and order | local |
| 11 | Results resting on spec_transfersteps (obligations A) | open | - | the oracle spins at 0x1414BB790 | local |
| 12 | B3 scouting user-club parts (residual 2 = M) | partial | S, D, O (probe 92 fixture) | season-start writer, gate date branch, career-load initialisation; CallerA (row 4) | local + runtime |
| 13 | B10 D2b gates assessed before playable ML (residual 4 = M) | partial | O (3,728 player-days) | unsupported D2b gates | local |
| 14 | Explicit unsupported boundaries (obligations C) | met (as a register) | the register itself | each boundary stays until closed or accepted by the user | decision |

## 2. T7 criteria (status 2026-12-20)

| Criterion | Status | Change this session |
|---|---|---|
| A1 mechanism | partial | A1 fee fix and A1-1 merged (e161f88); A1-2 merged and promoted C27h (1d05836). Open: A1-V1 done (probe 113, forced), A1-V2 PS4 cross-check, A1-V3 overage youth with an ICC-ineligible manager club, A1-V4 agents-off winter state 0; process 23 partial |
| A2 per-pass | probe 69 exact; probe 73 behavioural | none (capture dependency) |
| A3 volumes | provisional | none (independent game runs needed) |
| A4 invariants | passing (session 133 run) | not rerun after A1-2 / T7-A8-1 / V5-1 (rerun before the promotion recommendation) |
| A5 determinism | passing | none |
| A6 load | index passing; club lists open | none |
| A7 user club | partial (row 5) | V5-1 merged e02dbd9 (ia2s136); I3b answered at runtime by probe 104 (port fix pending) |
| A8 modded inputs | partial | T7-A8-1 merged (c5d26cb; data-driven knockout target); fixture five-season run open (VM) |

## 3. Runtime blockers (reconciled with `docs/vm-capture-queue.md`, 2026-12-20)

Mandatory rows by group (the register's grouped plan, order A -> C -> B -> D). Status as in the register unless noted.

| Group | Row | Blocks | Status | Note (2026-12-20) |
|---|---|---|---|---|
| A | 25 | I3b (accepted incoming offer), V5 | run (probe 103 / 103b, session 135) | V5 analysed: PC synchronous, TC deferred; V5-1 fixed locally. V6 follow-ups (squad-movement date, Mode0 player) still need a roster dump or observation |
| A | 26 | wake date | offline | unchanged |
| A | 27 | inbox close of other-buyer negotiations | not staged | unchanged |
| A | 31 (O) | search exclusions | offline | unchanged |
| C | 23 | club-less under-21 stock, season 3+ | offline | unchanged |
| B | 19 | B10b training growth | ready (probe 81 leg B staged) | unchanged |
| B | 13 | T7 January passes | offline | unchanged |
| B | 32 | A1-V1: a refused kept regen (1 July 2022 switch from the 26 June 2022 save) | done (probe 113, forced; session 145) | needs a CPU club at 40 after the departures when a retiree is kept; force the roster if none occurs |
| D | 28, 29, 30 | calendar stops, settings values, August-start July | offline | unchanged |
| - | V5-1-V1 (O) | who clears the day-advance bytes +0x201BC / +0x201BD | static first | a capture would confirm the stop / passed-day split directly — answered by probe 112 (session 144): set once per stop by BeginScene_Update / RefreshTodayEvents, cleared by protected .impdata code; no writes on passed days |

## 4. Local work before an acceptance request (in order)

1. V5-1 merged (session 137). Runtime programme: `docs/runtime-reconciliation-2026-12-20.md` (S1b acceptance paused until reviewed).
2. V6 follow-ups that need no capture; the IA loan-then-buy scenario (its reference needs approval).
3. S131-2r ScoutComponent_CallerA; the remaining local A7 items; the record-initialisation audit; the spec_transfersteps oracle.
4. T7: rerun A4 on current master; agents-on gate comparison; promotion recommendation (approval).
5. Decide with the user which rows of section 1 belong to later milestones (row 7) and the save-migration policy (row 8).
6. Then the VM groups A -> C -> B -> D, and the final acceptance request with this matrix updated.
