# FL27 compatibility fixture (T7 A8): acceptance criteria, written before the audits (2026-12-07, session 95)

Scope: SP Football Life 2027's database under the reconstructed PES 2021 v1.01.00 rules (ours plus the pinned exe tables). Not a test
of FL_2027.exe. Private fixture (`private-reference/fl27/`); the installation and saves are not modified. Start state: the World
constructed from the database, run from a season switch so our build makes the fixtures (approved option a).

Every criterion below is applied per team class, taken from the game's own team fields, never by a universal rule:
- **club**: `is_club_team` (team +0x41C kind non-zero, +0x420 bits 26-28 clear, kind not 0x7B);
- **national**: +0x420 bits 26-28 = 1 (Team.bin bit 671);
- **special**: other non-club sides (bits 26-28 non-zero, e.g. World Selection, class 2), exhibition sides (kind 0x7B);
- **inactive**: kind 0 (no ML record: the game's setup does not map it, as vanilla's 10 kNotMl ids).
Roster, contract and league checks apply to clubs only. National and special sides are checked only for record validity (refs to
used records, no duplicates). Inactive teams are checked only for not entering any competition.

## C1. Static audit (before any run)
1. Fixed-size arrays and capacities: every container our loaders fill from a table is either sized from the data or checked against
   the v1.01.00 capacity it mirrors, failing closed when exceeded (players 30,001, teams 750, regulations 300: **probable**, offset
   arithmetic, not confirmed executable constants; report each as such). FL27: 26,395 / 745 / 196.
2. Vanilla identifiers: each row of `docs/ml-constructor-plan-2026-11-20.md` section 12 and each `shortcut:` in `src/platform/pc` and
   `src/game` that names a vanilla id, count or order gets an FL27 disposition: holds (with the check), does not hold (effect), or
   cannot be decided offline.
3. Record counts and id ranges: no loader assumes a vanilla count or a contiguous id range (player id max 186,534; team id max 71,580).
4. Precedence: the three tables in two CPKs (Player, PlayerAssignment, Team; `private-reference/fl27/README.md`, hashes and record
   differences) are reported with the choice made (data_s26271, **guess**) and its size: 32 players, 8 assignment rows, 13 teams.

## C2. References (constructed World, before the first switch)
- Every roster ref is a used player record; no player in two club rosters; no roster twice in a team.
- Every PlayerAssignment row of a club maps to that club's roster (count and members), except rows the game's own setup drops by
  rules we have read (deleted-player list, kNotMl teams); each dropped row is listed with its rule.
- Every competition entry (CompetitionEntry) names a team that exists; every regulation's team count equals its entry list's count
  as the regulation table builder makes it (`ml::build_regulation_table`, `ml::build_entry_table`).
- National and special squads: valid refs only (their content is a separate, already provisional item in vanilla, K3).

## C3. Meaningful start state (not only valid)
- Each club in a league regulation has a roster, contracts and wages from the rules (no zero wage, no missing contract for a rostered
  club player); counts below the game's own lineup minimum (11) are reported per club with the database's own assignment count, so a
  thin database club is not counted as a loader failure.
- The free-agent population, the youth lists and the users' club (the run's user club, chosen by id) are non-empty where the
  database provides them.
- The calendar: the season switch produces fixtures; for each league regulation the fixture count equals the regulation's format
  (teams x (teams - 1) x legs, from the regulation record) and every fixture's sides are members of that regulation's entry list.
  Cups and continental competitions: every side is an entry of the competition, and each round's pairing count follows the
  regulation's round table.

## C4. Five-season audits (agents on, and agents off as the comparison)
Pass: the audit exits 0 (no crash, no capacity overflow, no fail-closed refusal). The invariant categories are compared with the
vanilla run of the same code and mode (C25 / c25off or the approved successor): a category present in FL27 but not in vanilla is a
finding, attributed to one of: database compatibility (present with agents off too), T7-specific (agents on only), or a vanilla
assumption (C1.2). Reported, not tuned: transfer volumes per window, squad replenishment (clubs below 18 / 11 by season), free-agent
pool size, eligibility (players refused by the offer checks), finances (budgets, wage bills, negatives), competition scheduling
(fixtures per regulation per season, unplayed overdue records), persistence (save and reload at a season boundary gives an equal
state hash), and the audit's invariants.

## Not claimed
No claim of FL27 or mod compatibility beyond what these checks show; resource precedence beyond the three tables is not investigated;
FL_2027.exe behaviour is not tested.
