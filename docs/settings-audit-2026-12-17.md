# Career settings coverage audit (guide v5 18.12; session 131, 2026-12-17)

Scope: user decision 2026-12-17 (`docs/user-decisions.md`). For each career / Master League setting, plus the system settings the
simulation reads: storage, default, permitted values, persistence, readers and writers, effect class, port status and verification
need. Mostly a static audit (Windows exe 1.01.00, IDA 9.5 on a working copy; PS4 EBOOT reference where it was clearer). Every claim
below is static-only: no setting value other than the default has been captured from the game.

Effect classes (guide 18.12): career creation, simulation, presentation, match gameplay, application.

## 1. The ML General Settings screen

Evidence (Windows, IDA, read in full, **confirmed** for the structure; labels from the game's own English text):
- Screen name `ML/MLGeneralSettingsMain` (string compare 0x140B47160; PS4 0xD23E40 uses the same string). Builder 0x140B47580 (until
  now seeded as `MLSettings_StoreLevels`, guess: wrong, it builds the rows; it only reads the bytes). Commit 0x140B471E0: reads the
  selected index of each row and writes all nine fields through the base EditData +0x1787A48 (offsets +0x1A3D .. +0x1A44, +0x19B0,
  +0x1A38, +0 and +4). On a mid-career visit (screen flag +0x90 clear) the commit calls `ML_UserMatch_Prepare(1)` again.
- Defaults: the mode-settings reset 0x1414D64D0 (base +0x1787A48; callers 0x140AF21C0, 0x140AFD660, 0x1412F6D00, 0x141401060,
  0x1414B9830, 0x1414BB970, 0x1414BBE60, not read) stores the dword 0x01020202 at +0x1789485 (bytes 2, 2, 2, 1), +0x178948C = 0,
  +0x17893F8 = 0, +0x1789480 = 0, the word 1 at +0x17893F4 (Club Team Lineup), invalid dates at +0x1789474 / +0x1789478, and 0 at
  +0x178947C / +0x1789484. Struct copy: 0x1413FB8B0. All captured dumps hold 2 / 2 / 2 / 1. **confirmed** (read, constants).
- Rows 3 (first window) and 7 (currency) are disabled on a mid-career visit (row-enable bytes 0x1426A22D8), matching the game's help
  text ("1st window transfers and currency unit settings cannot be changed later on").
- Labels: the game's `eng/string/all.str` (dt20_eng_x64.cpk; WESYS-zlib, then sections {count, group} with records
  {index, bytes, chars, offset}; message id = group << 16 | index). Decoder: `private-reference/settings131/msg.py`.

| Row | Setting (game text) | Storage | Values (default) | Effect class | Readers (Windows) | Port status |
|---|---|---|---|---|---|---|
| 0 | COM transfer frequency ("Set the frequency of transfers by COM teams") | byte +0x1789485 | 0 Low .. 4 High (2) | simulation | PlayerSearch_Layer_Init 0x140F9C0A0, PlayerSearch_Layer_NextClubBatch 0x140F9ADD0 (batch size) | `World::agents.difficulty`, saved; read by the club pass (T7 layers). Constructor: was never set (0 = Low) until branch `settings131`; now a creation setting, default 2 |
| 1 | Negotiation difficulty | byte +0x1789486 | 0 Easy .. 4 Hard (2) | simulation | ComAgent_PlayerAcceptBase 0x140F7E320, ComAgent_ClubAcceptBase 0x140F7EB40 (table 0x1427F8430), UserClub_RenewalScore 0x140F7F230, the event draw gate 0x140F65E70 (> 2) | `World::renewal_setting`, saved; accept_chance and player_event_pick read it. Constructor: was 0 (Easy) until `settings131`; now default 2 |
| 2 | Starting budget ("also impacts the amount of mid-season income") | byte +0x1789487 | 0 Small .. 4 Large (2) | simulation | Finance_InitBudgets 0x141566150 (factors 0x14298A270 = 0.5, 0.7, 1.0, 5.0, 20.0), Finance_Helper_66B80, Finance_PrizePayoutValue 0x1415670E0, Finance_MatchBonus 0x1415671E0 | ported (`finance.level`, saved), constructor input `budget_level` |
| 3 | 1st window transfers | byte +0x1789488 | 1 Enabled / 0 Disabled (1) | simulation | ComAgent_DailyWorkGate 0x141571900 (only simulation reader) | `World::contract_gate`, saved; both values ported (`ml::first_window_open`, scout day and agents' day; S131-1) |
| 4 | Salary display | dword +0x178948C | 0 Annual / 1 Weekly (0) | presentation | 0x1415683F0 / 0x141568470 (wage / 52.0 as float, truncated, clamped ±99,999,999), labels 0x1415684D0 / 0x141568540 (table 0x14298A488); all callers UI (0x140A.. / 0x140B..) | UI milestone (data requirements recorded here) |
| 5 | Match Level | dword +0x1787A48 | Beginner .. Super Star, Legend when unlocked (system flag) | match gameplay | ML_UserMatch_Prepare 0x1415251E0 (match setup), also SystemData +0x3A2EC4 via 0x1414DB7C0 | match engine milestone |
| 6 | Match Time | byte +0x1787A4C | 14-entry list (SystemData +0x130A4) | match gameplay | ML_UserMatch_Prepare | match engine milestone |
| 7 | Currency Unit | dword +0x17893F8 | 0 Yen, 1 Euro, 2 Dollars, 3 Pounds, 4 Real (reset 0; the creation screen proposes a region-derived value, 0x140B470B0) | presentation | money formatter 0x141567760 and its wrappers 0x141567C00 / 0x141567C50, symbols 0x140DE0F30, digits 0x140EA0F80, 0x140EA0BC0, 0x140CBC950; no simulation reader found | UI milestone; conversion below |
| 8 | Stops during transfer window | dword +0x1789480 | choice 0 "Only when there is progress" = 0, 1 "Never" = 31, 2 "Every day" = 1, 3 "Every 5 days" = 5 (0) | simulation and application | Calendar_TransferWindowStatus 0x14150D990 (kind 9: day status; status 2 runs the club pass), UserOffer_RoundDeadline 0x140F02110 (value > 1: walk to +0x1789474 + value days), ScoutComponent caller 0x140F1DB90 | `World::transfer_stops`, saved (v30); all values ported in the status function and the deadline walk (S131-2); CallerA's step for 31 unported (S131-2r) |

**Currency conversion** (display only): 0x141565F50 is a thunk to the relocated eligible body 0x144AF2120 (`db/relocated_ordinary.tsv`).
Displayed amount = internal × rate, with the internal unit 1 = EUR 100 (FINDINGS 2026-11-07): Yen 12,500, Euro 100, Dollars 110, Pounds
90, Real 430; 0 stays 0; a negative value is returned unclamped; a positive value is capped at 999,999,900,000 and raised to a minimum
equal to the rate (the minimums are XOR-encoded constants in `.impdata`, decoded statically: 12,500 / 110 / 90 / 430, Euro 100 in
the clear; index >= 5 has no multiplier and minimum 110). PS4 0x1B44420 has the same rates and cap but no minimum (platform
difference; it matters only for sub-unit amounts). **probable** (Windows read, PS4 corroborated; the XOR-encoded values are static
file values).

## 2. Other creation settings (outside the General Settings screen)

| Setting | Storage | Effect | Port |
|---|---|---|---|
| Start type (Club Team Lineup / Original Lineup) | byte +0x17893F4 (MenuModeStartType_ApplyChoice) | career creation | `CareerSettings::club_team_lineup` (K9) |
| User league regulation (club in no league) | +0x1789400 | career creation | `CareerSettings::user_league` |
| "Own fake slots" | byte +0x1789466 (12 read-only sites) | career creation and simulation | `CareerSettings::own_fake_slots`; menu meaning not established |
| Coach | +0x17B54D4 | career creation | `CareerSettings::coach` |
| Starting budget | see row 2 | | `CareerSettings::budget_level` |

Seed conflict noted (not resolved here): `db/seeds/structs/findings1.tsv` names EditData +0x1787A48 `ml_setup_team_map` (0x80 bytes,
guess, 2026-11-04); the commit and the reset use +0x1787A48 as the base of this settings struct, with the match-level dword at +0 and the
match-time byte at +4. Match Level / Time belong to the match engine milestone; the overlap is left for that reading.

## 3. Port changes (branch `settings131`)

- `platform::CareerSettings` gains `transfer_frequency`, `negotiation`, `first_window` and `stops` with the reset's defaults (2, 2,
  enabled, 0); `construct_world` writes them into the World (provenance Derived) and refuses levels outside 0..4 and stops outside the
  menu values 0 / 1 / 5 / 31; `world_diff` compares the four fields (`settings.*`).
- S131-1: `ml::first_window_open` (ComAgent_DailyWorkGate's +0x1789488 branch), used by the scout day and the agents' day. Session 145: also by the default model's window days and the player events;
  the club pass of a day the game stops on is not behind it (probe 115).
- S131-2: `World::transfer_stops` (+0x1789480; loaded from dumps, saved v30, hashed as `settings_stops` only when non-zero) read by
  `event_day_status` (events 2 / 9 / 0x31) and `offer_round_deadline` (the walk for values above 1).
- Tests (behaviour per value, static): `construct_world_test` (defaults equal probe 52's dump; non-default values; refusals),
  `user_renewal_unit_test` (first-window gate; save round trip of the five settings), `wake_date_test` (status per stops value),
  `user_offer_test` (deadline walk), `user_answer_test` (negotiation 0..4 in both accept bases on probe 100's offers, 5 refused),
  `user_renewal_test` (renewal score -20 per level), `user_finance_unit_test` (budget levels 0..4 in prize and match bonus; transfer
  frequency 0..4 in the batch size).

## 4. Obligations (S1b, `docs/s1b-obligations.md`)

- S131-1 and S131-2: implemented on `settings131` (static, probable).
- **S131-2r: done (session 145, `s1b-close`).** ScoutComponent_CallerA (0x140F1DB90) empties the scouts' found list on the day the step arrives at
  (`scout_post_day`). Its search for stops 31 needs an event-0x31 day, which the event table 0x14298A9E0 does not have and none of 172 dumps holds.
- **Row 29 under emulation (session 145):** `src/tools/oracle/spec_ml_settings.py`; stops, first window and negotiation (FINDINGS, closure package B).
- **S131-3 (O, UI milestone):** salary display and currency formatting from the rules above.
- **S131-4 (O, match engine milestone):** Match Level / Match Time inputs to ML_UserMatch_Prepare.
- **Runtime (done, session 145, probe 115):** stops every day / every 5 days / Never / default, first window Disabled, frequency lowest and highest (FINDINGS). Negotiation difficulty: emulation only.
- **Open limit:** the default transfer model does not read the transfer frequency; only the original search (T7, off by default) does. User decision 2026-12-23: a named limit until the T7 milestone, no workaround.
- **O, UI milestone (S131-5):** a change of the stops setting must not alter the status of the day it is made on: the game decides that status when the stop's menu opens (flag +0x178950D).

## 5. Inventory only (other global settings)

From the menu screen names (PS4 strings; no reading): system settings (language, commentary, in-game text, sound), brightness / HDR,
camera, controller and key configuration, match screen / sound / speed / side / replay-skip settings, auto-save, data-pack settings,
online room settings. Class: presentation or application; no simulation reader was looked for (not in S1b scope).

## 6. Cross-platform coverage

PS4 reference queried first (`ps4ref.py str`, `win`, `const`): the screen string maps (PS4 0xD23E40 → Windows 0x140B47160, string
anchor); the reset 0x1414D64D0 has the PS4 candidate 0x1AC54F0 (constant 0x01020202, unreviewed); the currency conversion maps by
its rate constants (PS4 0x1B44420), which corroborates the relocated Windows body. No Windows-PS4 pair existed for the commit
0x140B471E0, the builder or Calendar_TransferWindowStatus; they were read on Windows only because the Windows bodies are unprotected
and the field offsets are what the port uses. Not done: PS4 reading of the stops and first-window branches (for S131-1 / S131-2).
