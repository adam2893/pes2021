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
