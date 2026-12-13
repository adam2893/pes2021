# Calendar refill after creation: proposal and criteria (session 123, 2026-12-13; needs user approval before promotion)

Status: **proposal**. Found by the fresh-career audit FC1 (`docs/integrated-audit-criteria-2026-12-12.md` section 3). Pre-existing port
gap, not caused by FC1, I2a-0 or I2a. Fixing it is expected to move gate hashes (C27e / c27eoff), so it needs the baseline approval
procedure (gate diff, earliest-divergence attribution, user decision).

## 1. Evidence (static, Windows IDA native.i64 copy; dumps)

- `Calendar_FillEventSlots` 0x1412E8480 is called from three places: Competition_MLSetup_BuildRankings (creation; ported as
  `fill_creation_calendar`, K8), `ML_DayStep_Outer` 0x1413007D0 on a day with calendar event 1 (and a second site under a setup
  flag, EditData byte +0x1795E24, with v7 == 0), and `ML_DayDriver` 0x141304810 when the stored year word changes after the date
  advance (the year turn).
- The fill walks the 365 rows from today's row to row 364 and then rows 0 .. today - 1, the date one day later per row. Per row:
  `Calendar_EventsForDate`, then `Calendar_PruneDaySlots` 0x1412E6E00 (each of the 18 slots dated neither today nor invalid is cleared
  (type 0x3F, param 0xFFFF, date invalid) when more than 365 day steps (no-leap month table, mask 2640) lie between its date and
  today), then the 0xFFE1 slots whose date is not in the current season (`Date_InCurrentSeason` 0x141576670) get param 0xFFFF, then
  the date's first 9 events are added unless a slot already holds the same type and date. The table is a rolling window of about a
  year on either side of today.
- Probe 58's creation-boundary dumps (`edit58_bs`, `edit58_ret`): rows 0-180 hold 2021 dates (event 6 on row 0, event 8 on row 30).
  Probe 38 (16 March 2021): rows 0-73 dated 2021 only; rows 181-365 hold both the 2020 and the 2021 slots.

## 2. The port today

`World::events` keeps per row only the event types whose slot date is in `w.year` (the EditData loader and `fill_creation_calendar`
alike), and nothing fills or re-projects it after creation, so rows are reused every year. A dump-loaded run inherits the dump
year's rows (and any year-dependent difference is frozen: the odd-year rule for types 0x15 / 0x16 in May and June, the 0xFFE1 season
fix). A career constructed on 1 July 2020 (`w.year` 2020) has no January-June event at all from 2021 on: no event 6, so no user
renewal request ever runs (FC1: 0 in five seasons), no event 8 window end in January, and so on.

## 3. Proposed change

1. `World::calendar`: the dated day table (365 rows x up to 18 slots {type, param, date}), persistent (save version bump), loaded from
   EditData (the slots as they are, no year filter) and written by `fill_creation_calendar`.
2. `fill_calendar(World&, const MlTables&, uint32_t today)` = `Calendar_FillEventSlots` with `Calendar_PruneDaySlots` and the 0xFFE1 fix
   (both read above); `fill_creation_calendar` becomes its creation call (the prune and the fix have nothing to act on there, as K8
   states).
3. `run_day`: the fill at the year turn (the date advance that changes the year, ML_DayDriver's place) and on a day with calendar event 1
   (ML_DayStep_Outer's place); the setup-flag site is read first (its byte's writer) and either ported or reported.
4. `World::events` (and `event_first`) re-projected from `World::calendar` after every fill and at the year turn (the projection rule
   unchanged: the slots dated in `w.year`), so every reader keeps its interface.

## 4. Acceptance (criteria before code)

- CR-1 (unit, synthetic table): the prune clears a slot 366 day steps away and keeps one 365 away (both directions); the 0xFFE1 fix;
  the fill adds no duplicate (type, date); the walk order from today's row.
- CR-2 (creation): `creation_constructed_test` unchanged (the creation fill's result equals today's for every compared field; the
  dated table equals the dump's rows 0-364 for probes 58 and 60).
- CR-3 (dump continuity): from probe 38 (16 March 2021), the projection after the 1 January 2022 fill holds event 6 on row 0 (as the
  reused row does today); every difference from the reused rows over five seasons is listed by row, type and year and attributed to a
  rule read above (expected: types 0x15 / 0x16 in May / June of 2022-2024 and 0xFFE1 slots), nothing unexplained.
- CR-4 (gates): c27e / c27eoff diff documented with the earliest diverging step; the change is promoted only with the user's approval
  (proposed new references, C27e unchanged until then).
- CR-5 (FC1): the fresh audit shows user renewal requests from January 2021 on, station `next_serial` growing, and the integrity
  counts still 0; FC references re-recorded.
- CR-6 (save): the dated table round-trips; the previous save version is refused.

Not in scope: Calendar_DayHasEvent's exact comparison (whether it tests the slot date against today or only the row) is read with the
change; if it compares dates, the projection is replaced by a dated query and the difference is listed under CR-3.

## 5. Implementation (branch `calendar-refill`, session 123) and the consumer inventory

Reads added before code (notes "Session 123: calendar reads"; Windows decompile, PS4 twins): Calendar_DayHasEvent is a **dated**
query (type and full date, PS4 sub_1B6A6F0 the same), so the year-filtered projection is replaced, not kept: `World::calendar` (365
rows x 18 dated slots) is the only calendar state; `World::events` / `event_first` are removed (save v27). Queries (`ml/calendar.h`):
`calendar_has_event` (DayHasEvent), `calendar_day_events` (the dated slots of a date), `calendar_event_date` (Date_FromMonthDay: first
slot of a row, the **last** row wins; the old loader kept the first row), `calendar_row` (Date_ToDayIndex: the port's day index was
already the 365-day one since 2026-11-17, no leap shift). The setup flag +0x1795D24 = "the manager changed club" (set by
EventContractListener_ManagerJoins / _ManagerMoves, cleared by MLScene_ProceedStatus): its refill site cannot fire in the port (no
manager moves). The day-word advance sub_1413069C0 is the 365-day routine the 2026-11-17 entry did not find.

Triggers in `run_day`: event 1 at the step start (`calendar_refill(w.date)`); the year turn as of 1 January whenever the step's
candidate range reaches it, then the stop is recomputed (equivalent to the game's per-date order: the fill adds only slots dated from
1 January on and prunes slots over 365 days old; idempotent).

Consumer inventory (113 sites in `private-reference/t7/a7/s123_calendar_consumers.txt`), what each read before, and the effect:
| Consumer (game function) | Before | Fresh career (July 2020) | Dump career (probe 38, March 2021) |
|---|---|---|---|
| `day_has_event` users: renewal acceptance (events 5 / 8), offer x1.3 and round deadlines, U2 answer window, U1 activation date, I2a draw gate | row of the date, types of `w.year` | Jan-Jun never matched from 2021 | rows reused: matched every year (year rules frozen) |
| renewal requests (event 6, `ml_day` user block) | same | **never ran** (FC1: 0) | ran from January 2022 |
| tracker event 31 (offer table reset, message 109) | same | Jan-Jun 31 missing | reused |
| `event_day_status` (stops, user dev pass, window status), `next_stop_day` | same | Jan-Jun stops missing | reused |
| player-event day flags (events 5 / 8 today / yesterday), roll events 0xE / 0x10 | same | Jan-Jun flags missing | reused |
| owner reward (event 0x20), objectives (event 1, 0x19), ICC (0x32), reg 108 (54), season events (`world_calendar`) | same | Jan-Jun missing | reused |
| `event_first` users (window schemes 3/5/6/8, loan ends 24/25, buy-out end, contract remap, ContractLength, club pass dates, player-event windows) | first row holding the type, any year | first row: creation's | first row of the dump |
| `DayCalendar` (season queries: passed / started this season) | slots rebuilt from the projection, dated by rule | next-year rows unknown (issue) | dated by rule (probable) |

After the change every consumer reads the dated slots the game reads. Expected gate effects (to be attributed in CR-3/CR-4): the January
1 2022 refill's slots replace the reused rows (same types and month-days except year rules: types 0x15 / 0x16 in May / June when
(year & 3) == 1, i.e. 2025 drops them where the reused 2021 rows already lacked them in 2022-2024; 0xFFE1 params), `Date_FromMonthDay`'s
last-row rule, and every state hash (the `calendar` component now holds the dated slots).

## 6. Gate attribution (session 124, 2026-12-13; CR-3 / CR-4)

Run s123cal (branch at 0a5a5ee, before the rebase) against C27e, standard and idle audits:
- **Stop schedule:** the only step-date differences in five seasons are nine extra stops, 25 May, 22 June and 23 June of 2022, 2023
  and 2024. No stop is lost, and 2021 / 2025 are unchanged. The executable's event table (0x14298A9E0, class 4 rows) holds type 0x15 on
  25 May and 22 June and type 0x16 on 26 May and 23 June. `Calendar_EventsForDate` drops both types in May / June when
  `(year & 3) == 1`, so 2021 and 2025 lack them. C27e reused the 2021 rows every year, so 2022-2024 lacked them too.
  `event_day_status` gives 0x15 status 1 and 0x16 status 2, and both are stops. 26 May was already a stop through another event.
- **First divergence:** step 233 (2022-05-26) is the first step after the new 25 May stop. Its RNG differs because the per-stop draws
  (the training points roll Below(100), the development sample, the scout Below(1000); one per stop, probes 38 / 39 / 40) run once
  more. Every later metric, log and state difference descends from the extra stops.
- **Before the first extra stop:** every state component other than `calendar` is identical at every checkpoint up to S2021.feb
  (February 2022): the 1 January 2022 refill and the dated queries change nothing else. The `calendar` hash differs from the start
  (the component now holds the dated slots).
- **Isolation run (s124diag, diagnostic build, not committed):** the branch with types 0x15 / 0x16 suppressed in every May / June
  (C27e's effective table). Result: STEPS SAME, METRICS SAME, LOG SAME vs C27e, and STATE differs only in `calendar` (and `all`) at
  all 20 checkpoints. So every non-calendar difference is due to this year rule. In this run, the other expected effects
  (Date_FromMonthDay's last-row rule, the 0xFFE1 fix, the prune) had no observable effect.
- **Evidence class:** the year rule is static (Windows decompile, PS4 FillEventSlots agrees, session 123). No game capture covers May /
  June of an even year. Probe 38 (2021) shows the odd-year absence only. The new stops are therefore **probable**, not confirmed.

## 7. Promotion proposal (session 124; needs the user's approval, nothing promoted)

Branch `calendar-refill` rebased on master 06ff1c3 (I2b included): save v28 (the dated calendar after v27's deal queue), World 11008.
Proposed baseline **C27f** = C27e + the calendar correction; references = the gate runs s124cal / s124caloff (worktree build-opt,
-O2 -g, asserts on). C27e / c27eoff stay as historical references. Hashes: `private-reference/remediation/s124cal_refs.sha256`.

- **Gates (s124cal vs c27e, s124caloff vs c27eoff):** ctest 148 / 148 passed. `pesemu_relocated` was skipped in the gate run because
  the worktree lacked the game-install path the test defaults to. With a git-excluded symlink to the main install it was run on its own
  on the same build and passed (1 / 1). METRICS, LOG, STATE and STEPS differ in all four comparisons (standard and idle, scouting on and
  off). First diverging step is 233 (2022-05-26) in all four.
- **Attribution (section 6):** nine extra stops (25 May, 22 / 23 June of 2022-2024: types 0x15 / 0x16, the game's odd-year rule no
  longer frozen at 2021). They add per-stop draws, and everything later descends from them. The isolation run s124diag equals C27e
  except for the `calendar` hash. The rebased runs show the same nine dates and the same pattern: no state component other than
  `calendar` differs before S2021.end, in all four runs.
- **Metrics:** about 3,400 of about 5,200 metric rows differ per audit (downstream of the RNG shift; individual attribution of
  downstream rows proposed as not required, as for C26b). Integrity counters: none turns non-zero. Only the informational
  `owner_field_not_current_club` moves (for example S2025.oct 6433 -> 6458).
- **Criteria status:** CR-1, CR-6 (calendar_test), CR-2 (creation_constructed_test: the creation fill's dated table equals the BuildSeason
  return dump, 365 / 365 rows), CR-3 / CR-4 (above). CR-5 and the save / resume leg across the refill days: section 8.
- **Evidence class of the behaviour change:** static (Windows decompile + PS4 FillEventSlots agreement). No game capture of May / June
  in an even year: the extra stops are **probable**. A VM capture of 25 May 2022 (stop or not) would confirm it. Proposed as a VM-queue
  item, not as a promotion blocker.

## 8. Fresh career and save / resume (session 124; CR-5)

- **Fresh five-season audit** (`PES_AUDIT_FRESH=1`, branch build): user renewal requests run (message 101 A 50, accepted 50; FC1 on
  C27e: 0). Station `next_serial` grows 31 -> 41 -> 50 -> 63 (renewals replace contracts, station steady at 31). Orphan, duplicate,
  missing, wrong-kind and unreferenced counts stay 0 at every checkpoint.
- **Save / resume across the refill days:** `PES_AUDIT_RESUME=all` makes a session save / load round trip after every step: 1,077
  round trips, including the 1 January steps (the year-turn refill) and every event-1 day. No round trip changed the state. The
  resumed run's STEPS and STATE are identical to the plain run, and its metrics differ only in `run.resume` / `run.resumes`. Outputs:
  `private-reference/remediation/*5f_s124cal*`. Leap and odd-year boundaries are inside this run (2021-2025 includes leap year 2024 and
  odd years 2021 / 2023 / 2025).
- **FC references:** new `fc1` references to be recorded from this run on promotion (audit5f_s124cal / state5f_s124cal).

**Decision needed:** promote C27f (section 7) and re-record the FC1 references, or not. Nothing is merged before approval.
