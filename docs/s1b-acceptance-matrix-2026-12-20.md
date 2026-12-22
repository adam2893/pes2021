# S1b acceptance matrix (draft, 2026-12-20, session 136)

**Final statuses (2026-12-23): `docs/s1b-closure-report.md` section 2.** This table is the state before the closure work.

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
| 2 | Comprehensive integrated simulation verification (obligations A, 2026-12-12) | partial | I: gates (CPU, idle), FC1 fresh + save / resume, IA1, IA2 (nine scenarios, both modes); coverage matrix `docs/verification-coverage-matrix-2026-12-12.md` | IA2 accept-offer paths end at the I3b boundary; loan-then-buy scenario built (session 145; its reference needs approval); agents-on integrated run (IA4) | local + runtime (row 25) |
| 3 | Calendar correction promoted before multi-season results count (obligations A) | met | C27f (session 124) and successors | none for 2022 (row 28 answered from probe 47, session 145); the 2023 and 2024 stops rest on the same rule, static | runtime |
| 4 | Settings coverage audit (guide 18.12) | partial | S, D (`docs/settings-audit-2026-12-17.md`) | S131-2r ported and row 29 checked by emulation for every setting value (session 145); a career with changed settings: probe 115 | runtime |
| 5 | A7 full user lifecycle: purchases, counters, loans, renewals, incoming offers, end negotiations (obligations A, T7 A7) | partial | S, D, O (probes 98-103 outcome checks) | I3b execution of an accepted incoming offer (row 25 run B captured; V6 follow-ups open); inbox close of other-buyer negotiations (row 27); wake-date confirmation (row 26) | local + runtime |
| 6 | T7 CPU transfers, criteria A1-A8, agents-on gate comparison, recommendation, approval (guide 18.8; residual 1 = M) | partial | see section 2 | A2 probe 73 generator state (capture); A3 independent game runs; A6 club lists; A7 (row 5); A8 fixture run; promotion decision | local + runtime + decision |
| 7 | Gate E management lifecycle, S1d N0-N5, S1e L0-L5 end to end (obligations A) | open | S (partial reads) | rows 16-18; by decision these belong with S1d / S1e closure | later (confirm with user) |
| 8 | Physical save files, restart semantics, save-format migration (obligations A) | partial | D (save v31 round trips; older versions refused by policy) | file I/O, host commands, agents' layers on a game load, in-process load vs restart | local + decision (migration policy) |
| 9 | Idle-user audit invariants; D2b gates assessed (obligations A) | met | I (idle audit), O (dump counts) | explained in session 145 (FINDINGS closure item I6) | - |
| 10 | Constructor record initialisation audit (obligations A, session 108) | met | S, O (four dumps) | read in full in session 145 (closure item I5): no draws; the fields not held have no ported reader | - |
| 11 | Results resting on spec_transfersteps (obligations A) | met | D (emulation oracle: end state of the generator equal to probe 65b, 550 calls) | - | - |
| 12 | B3 scouting user-club parts (residual 2 = M) | met-tested-scope | S, D, O (probe 92: start state), I | done in session 145 (closure package B); the find messages' screen is not ported | - |
| 13 | B10 D2b gates assessed before playable ML (residual 4 = M) | met | S, O (3,728 player-days; 36,963 table entries) | phases 1, 2, 20, 21 need user-match counters (match engine) | later |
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

## 3. Remaining work

Replaced on 2026-12-22 by the finite list in `docs/s1b-closure-checklist.md` (runtime captures, implementation, user decisions, deferrable items, acceptance
request). The former sections 3 and 4 are in git: `git show 4a1c037:docs/s1b-acceptance-matrix-2026-12-20.md`.
