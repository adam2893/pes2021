# S1b inventory: daily and seasonal discrepancies (2026-11-28)

Established before any S1b implementation (user instruction 2026-11-28). Raw rows: sections 1-4 below, compiled read-only from plan section 28, the `shortcut:` markers, the port rows, FINDINGS and the audit (sources per row). Priorities and verification methods were added by the main session.

## Priority order

Rule: fix the earliest divergence of the daily generator chain first; never compensate downstream. Ordinary relocated bodies (db/relocated_ordinary.tsv) are read and run in the Unicorn oracle; unlisted bodies fail closed.

| tier | items | why first | verification |
|---|---|---|---|
| P0-a | U1/T1 (shuffle 0x14475D910: MSVC `std::shuffle` over Xorshift128), U13 (the user-match pass after the Below(100): **ported 2026-11-29 (oracle-exact; gates identical)**), U2 (0x144AEB2C0 Below(3) ported with U13; the 0x144B2DDC0 threshold is kind 10 only: **unreachable in ML**), U10 (scout Below(1000) consumer, the 14-day Below(2) + shuffle) | the chain cannot be exact on any user-match or scout day; all bodies listed ordinary | oracle on each body (function level), then ML_UserMatch_Prepare / ScoutComponent_Step chain runs on probe 38/40 dumps; `ml_day_replay` without per-block resync (new continuity check: first unmatched draw per span) |
| P0-b | U9, U14, U3/U11/U16 (window +0x1789474), U6 | draw presence known, consumer or order not read | static read + oracle; probe 38/40/44 spans |
| P0-c | D1, D2, D3 (in-season development: mark 0x12, PlayerDev_NextPhase, regen pair bytes) | daily dev-sample draws | read 0x141538720, 0x141328ED0, 0x141328070; oracle; probe 40/44 dev fields |
| P0-d | D4 (winter switch draws), T10 (in-season roster_add rebuild) | known wrong draws; move the C2 baseline | probe 45; needs user approval for the baseline change |
| P1 | C3, C4, C8, C16, C21, C22 (season and round draws), C25 (0x144AF18E0, next year's regs 8/9/15), C26 (leap year), C14, C31 (0x144ADC450), T2/T3/T8 (in-season scout state and search), F1 (owner objectives day loop) | seasonal chain and season 2+ | oracle where listed; probe 51 / season-2 dumps; F1 needs a VM capture spanning activation and result |
| P2 | the remaining rows (no draws, unreachable on vanilla data, or policy) | - | as listed |

## K9 residual obligations (tracked, not ported)

| id | branch | status | needed to close |
|---|---|---|---|
| K9-R1 | club pass: offer for a user-club player (FUN_14151F330 user branch of the offer check) | unported, raises a constructor issue | a career whose creation-day pass bids for a user player |
| K9-R2 | club pass: deal with the user club (MLTransfer_PostUserMove) | unported, issue | same |
| K9-R3 | ComAgent_ContractLength's user rule (event 8) | unported, issue | a contract offer from the user club at creation |
| K9-R4 | AddToTeam: state-3 player joining from no club | unported, issue | such a deal at creation |
| K9-R5 | loaned player removed from his owner's squad (Team_Squad_RemovePlayer finds no entry) | unported, issue | a loan deal of a loaned player |
| K9-R6 | AFC cup-row league pick (creation_continental) | **closed 2026-11-29**: the tier key matches base ids (Competition_Entries_CollectHandles mode 2); emulated on 62e, exact on 8 probes | - |
| K9-R7 | MLSetup_CapState3Players (more than 40 state-3 records) | **closed 2026-11-29**: ported (`ml::cap_state3_players`), equal to the emulated function on edited probe 40 records (41 to 200 state-3 records); the sort keeps a stale pivot, so it is not a full sort | - |
| K9-R8 | FUN_141352020 short-list fill; extra list's EditData +0x1789468 skip and variant ranking 0x1428BFB30; BuildTeams' game-mode gate | unported, unreachable on the captured careers | edited data or another mode |
| K9-R9 | super cup 88 (no source record: the game reads its caller's stack) | raises an issue | none on vanilla careers |

None of the eleven captured careers (probes 62, 62b, 62e-62l) reaches R1-R5, R7-R9 (no constructor issue raised).

## S1b open obligations from merged corrections (tracked)

| id | from | obligation | status | needed to close |
|---|---|---|---|---|
| S1b-O1 | C21 (merged 2026-11-29, baseline C4) | reg 0x2E (key 12) gets no list: DrawByRegulation sends it to Competition_Season_DrawPots, whose inputs on this path are not read | open | read DrawPots on this path; VM queue item 11 |
| S1b-O2 | C21 | the tournaments' knockout regs 42, 43, 45 are freed by the key 12/13 step and never refilled | open (unchecked) | read the refill path; VM queue item 11 |
| S1b-O3 | C21 | key 12 (regs 0x2C, 0x68) is **probable**: in no capture | open | VM queue item 11 |
| S1b-O4 | C21 | key 13's year assumes the table was loaded in 2020 or 2021 (the loader bump) | open | the bump's runtime-global condition |
| S1b-O5 | U3 (merged 2026-11-29, baseline C4) | FUN_1414C0430's per-player test in NationalTeam_DutyStamina not read; user assumed to hold no national-team job | open | read 0x1414C0430 |
| S1b-O6 | U3 | per-step stamina residuals: class A and class B both the per-step check not simulating user matches; the full replay simulates the edit38_3 user match exactly (user-match lineup flag, probe 67) | closed 2026-11-29 | - |

## 0. Relocated-body status of every relocated address named below

| address | role | listed ordinary? |
|---|---|---|
| 0x14475D985 (body 0x14475D910-0x14475DA17) | Next-draw shuffle; 4-9 draws in `ML_UserMatch_Prepare`, ~300 in `ScoutComponent_Step` | LISTED (oracle may run) |
| 0x144AEB2F5 (body 0x144AEB2C0-0x144AEB314) | user-match per-player draw | LISTED |
| 0x144B2DDC0 | threshold helper for `Below(100)` | LISTED |
| 0x144AF18E0 | `ProgressionSwitch` cases 10 / 0x10: next year's regs 8, 9, 15; Club World Cup holder to reg 1 | LISTED |
| 0x144ADC450 | `MatchSim_ExtraTime` leg-1 special case | LISTED |
| 0x1447E3190 | tail call of `Finance_ClearClubBlock` | LISTED |
| 0x144ACACE0 | user club-slot bits, `SwapUserClubDivision` (probable) | LISTED |
| 0x144B39840 | runtime-object test at creation | LISTED |
| 0x144ADF700 | `SortRelatedByValue` (read 2026-11-04) | LISTED |
| 0x1447E9090 | read 2026-11-08 | LISTED |
| 0x144B22560 | `Calendar_IsAugustStart` body (`jump_out_of_window`, mutated) | NOT listed: fail closed |
| 0x1447E9530 | behind 0x1413623F0 (`odd:int3`) | NOT listed: fail closed |
| 0x1415774C0 (`FUN_1415774c0`, reg106 eligibility) | SH says "relocated"; address is below 0x144000000, so it is probably a 0x1415 stub or ordinary function: status NOT checked here | unknown (check `relocated_body` in db) |

(FD 3906-3925 is the 2026-11-28 audit entry; its priority order is items R1-R3 below.)

## 1. Item table

Columns: id | subsystem | discrepancy | RNG chain? | cause / dependency | evidence | proposed verification | source.

### 1.1 User match day (`ML_UserMatch_Prepare`, `ml_day.cpp`)

| id | subsystem | discrepancy | RNG? | cause / dependency | evidence | verification | source |
|---|---|---|---|---|---|---|---|
| U1 | user match | **closed (triage 2026-11-29): shuffle 0x14475D910 = competition::shuffle_msvc, user-match pass oracle-exact (FINDINGS 2026-11-28)**; Next-draw shuffle (4-9 draws) not ported; draw chain on user-match days cannot be exact | yes: it IS draws; blocks the chain | relocated 0x14475D985 (LISTED) | probes 38, 40 logs; FD 3916 | unicorn oracle on 0x14475D910; replay vs probes 38/40 (`ml_day_replay`) | FD:3916 |
| U2 | user match | **closed (triage 2026-11-29): 0x144AEB2C0 Below(3) ported; 0x144B2DDC0 kind 10 only, unreachable in ML (FINDINGS 2026-11-29)**; per-player user-match draw 0x144AEB2F5 and threshold helper 0x144B2DDC0 not read; "per-player `Below(100)`" | yes | relocated, LISTED | FD:3917 | oracle on 0x144AEB2C0 and 0x144B2DDC0; `ml_day_replay` | FD:3917 |
| U3 | user match | **closed (triage 2026-11-29): duty window from the status-2 date, merged (baseline C4)**; `ml_day.cpp:165` window from EditData +0x1789474 not read; "below 100" stands in | yes (selects which players draw) | read the +0x1789474 writer/value; moves C2 | PT competition.tsv:61 (fatigue roll draws equal log in 12 of 14 spans; 2 misses start right after a user match) | probe 40/44 replay; `ml_day_replay` span check | SH ml_day.cpp:165; P28 G4 |
| U4 | user match | substitutes not tracked; only starters rise (`ml_day.cpp:197`, `Player.last_played` for final XI only) | unknown (appearance counts, stamina) | match engine / sub model | FD:1701; SH ml_day.cpp:197 | probe 44 stamina replay; needs sub data | SH ml_day.cpp:197, 277 |
| U5 | user match | CPU side's stored starters (slots 0..10) stand for played entries; subs unknown | unknown | as U4 | SH ml_day.cpp:220 | `ml_day_replay` probe 44: CPU stamina 209417/209417 player-days over 13 days (fits) | SH ml_day.cpp:220 |
| U6 | user match | draw order per roster, opponent squad untouched (`ml_day.cpp:245`) | yes (order of draws) | exact roster draw order; U1 | draw counts fit; order unverified | probe 38/40 draw-by-draw compare | SH ml_day.cpp:245 |
| U7 | user match | final XI stands for entries flagged played; players substituted off not tracked | unknown | as U4 | SH ml_day.cpp:277 | probe replay | SH ml_day.cpp:277 |
| U8 | user match | stored XI plays 90 min, nobody else plays (roll counts the XI) | unknown | as U4 | SH ml_day.cpp:294 | probe replay | SH ml_day.cpp:294 |
| U9 | user match | "one draw, effect not modelled" (N was 1 on every logged stop: probe 38 5/5, 39 5/5, 40 19/19) | yes (draw present, effect unknown) | read the draw's consumer | FD/SH | oracle if relocated; else decompile read | SH ml_day.cpp:331 |
| U10 | user match | "draw only, effect not read" (probe 38 5/5, 40 19/19) | yes | as U9 | SH ml_day.cpp:346 | as U9 | SH ml_day.cpp:346 |
| U11 | user match | **closed (triage 2026-11-29): = U3**; national-player rule ignores window start (fits 2346 of 2346 in every dump of probe 40) | unknown | window source (see U3) | SH ml_day.cpp:438 | probe 40 replay | SH ml_day.cpp:438 |
| U12 | user match | gate byte EditData +0x1787A4E (also gates duty stamina) taken as set | unknown | read gate writer | SH ml_day.cpp:466 | probe replay w/ gate clear (needs capture) | SH ml_day.cpp:466 |
| U13 | user match | **closed (triage 2026-11-29): user-match pass ported (FINDINGS 2026-11-29)**; "draw only, the rest not read" (probe 38 days 74, 76, 83; probe 40 days 176, 178) | yes | as U9 | SH ml_day.cpp:501 | as U9 | SH ml_day.cpp:501 |
| U14 | user match | one-sample draw-block rule (day 179 id 103 has both blocks) | yes | replace with game's rule | SH ml_day.cpp:55 | read the rule; replay | SH ml_day.cpp:55 |
| U15 | user match | interim post-match write (record 850: 32) not modelled | no | P2 | SH ml_day.cpp:212 | probe record diff | SH ml_day.cpp:212 |
| U16 | user match | **closed (triage 2026-11-29): = U3**; `ml_day.cpp:409` window start and user match squads ignored | unknown | = U3/U11 | P28 G4 | - | P28 |
| U17 | match result | simulated careers: no match injuries (MatchSim_UserMatchPost never draws in the probe logs; captured injuries fit the fatigue roll, FINDINGS "B1 U17"); stamina loss done (U20); form/ages unchanged | no for simulated matches | match engine (milestone 11) for engine-played matches | SH ml_day.h:18 | done for sim; ME | SH ml_day.h:18 |
| U18 | match day | suspension clause (`+0xF0` discipline) of `MatchSim_PlayerUnavailable` not ported (`match_day.h:23`) | no | discipline subsystem | P28 sect. 30 row | - | SH match_day.h:23 |
| U19 | fatigue roll | roll threshold branch never fired in probes; `Below(100)` vs read threshold | yes | unverified branch | PT competition.tsv:61 | needs probe where branch fires | PT |
| U20 | stamina | `recover_stamina`, `post_match_stamina`: capture-checked 2026-12-02 (B1 check 3): probes 38/40/44/45 user club exact, probe 51 misses only where the XI differs (user lineup, ME) | no | - | PT competition.tsv | done (FINDINGS "B1 check 3") | PT |
| U21 | injuries | `injury_countdown` 6 of 6 injured-player steps (probes 39, 45, 51: the only 3 injuries in any capture) | no | - | PT | more injuries would need a new probe | PT |
| U22 | condition | trait-10 branch of condition boost unmodelled | unknown | read branch | SH condition_boost.h:32; P28 | capture with such player | SH |
| U23 | dev sample | user flag passed instead of team-handle compare (`dev_sample.h:5`) | no | P2 | SH | - | SH |

### 1.2 Day competitions and calendar (`day_competitions.cpp`, competition library)

| id | subsystem | discrepancy | RNG? | cause / dependency | evidence | verification | source |
|---|---|---|---|---|---|---|---|
| C1 | day comps | period-12 split leagues (`FUN_141343D70`, regs 151/159 probe 40) not on day loop; `Competition_Playoff_BuildSplit` not ported | unknown (draws in playoff list builds) | port FUN_141343D70 | FD:1713 (probe 40 block order 18 of 19) | `ml_day_replay` | SH day_competitions.cpp:95; season_lists.cpp:192 |
| C2 | day comps | European-place replacement in playoff not ported | no | `FUN_141352fc0` | AU 125: Libertadores replacement probable, no capture | capture needed | SH :199 |
| C3 | day comps | season-end draws not read (**2026-11-29: draws exact; no EditData effect on probe 40 days 174-175**) | yes | read | P28 | probe replay | SH :279 |
| C4 | day comps | next-round draws only for regs 4 and 6; regs 84, 126 finish otherwise (**2026-11-29: FinishCheck table read; CL/EL final is bracket; branch s1b-pending-c4**) | yes | read `DrawByRegulation` | P28 | probe replay | SH :284 |
| C5 | day comps | restored draw keeps input order; reg 7 holder from loaded list | unknown | - | - | - | SH :353 |
| C6 | day comps | creation day of CL groups assumed from groups' trigger | no | - | - | - | SH :466 |
| C7 | day comps | association key and user-qualification branch (association = league reg with records) | no | read key | - | - | SH :797 |
| C8 | day comps | reg 2 draws without the list (season chain) | yes | needs season chain | - | probe replay | SH :871 |
| C9 | day comps | mode-0x14 branch, unrecorded cup final | no | - | - | - | SH :987 |
| C10 | day comps | pick uses step-start state; game runs on 26 December | unknown | - | - | - | SH :1027 |
| C11 | comps | final-leg rule from date list (`competition_rules.cpp:323`) | no | evaluate `IsSingleLegRound` | P28 | - | SH :323 |
| C12 | comps | rows past the first not read (unreachable, 3+ clubs) | no | P2 | - | - | SH competition_rules.cpp:102 |
| C13 | competition lib | group builder not read (0x1413F3C30 / 0x1413F40F0) | unknown | read | P28 | - | SH fixtures.h:95 |
| C14 | competition lib | knockout draw places from input order, not live group standings | yes (draw inputs) | needs simulated groups | PT knockout_draw (4 of 4 probes 24, 28) | knockouts replay | SH knockout_draw.h:29 |
| C15 | competition lib | reg106 pick: eligibility taken true; user-league kind-5 branch | unknown | `FUN_1415774C0` (relocated status unknown) | P28 | oracle if listed | SH reg106_pick.h:8 |
| C16 | competition lib | **closed 2026-11-29**: record walk and short-pool filler 0x1413624C0 ported (oracle-exact 4 of 4; gates identical to C3) | yes | read | PT | - | PT |
| C17 | competition lib | group_draw super cup without champion (P2) | no | - | - | - | SH group_draw.h:40 |
| C18 | competition lib | fixtures override lists, double byes, final rules; 16-entry/13000 overflow; tables >= 300 | no | P2 for ML | P28 | - | SH fixtures.h:89, 117, 136 |
| C19 | competition lib | league_order: only xorshift path; pre-sorts; team-rating key from caller | yes (other-mode RNG) | P2 for ML | P28 | - | SH league_order.h:35, 52, 63, 72 |
| C20 | competition lib | `order_user_league`: related-list sort is a hook; rival from exe pair table | no | PT behavioural | two captures | - | PT |
| C21 | day comps | keys 12, 13: **merged 2026-11-29 (baseline C4)**; key 13 equal to probe 38 2020 build; reg 0x2E draw path and knockout regs 42, 43, 45 open | yes | read | PT | - | PT competition.tsv |
| C22 | WC qualifiers | `build_wc_qualifiers`: order inside a pot is a draw of our generator (5 Aug 2020 step in no capture) | yes | missing capture | PT; `ml_wc_qual_test` | capture | PT |
| C23 | WC qualifiers | `wc_qualifier_entrants` regs 36-40 only; club-rank and value branches not ported | no | - | PT | - | PT |
| C24 | Italy playoff | bracket and records not built | no | - | PT; AU | - | PT |
| C25 | comps | `ProgressionSwitch` cases 10 / 0x10: next year's regs 8, 9, 15 and CWC holder to reg 1 | unknown | relocated 0x144AF18E0 LISTED | FD:3918 | oracle on 0x144AF18E0 vs probe 51 / season 2 | FD:3918 |
| C26 | leap year | **closed (triage 2026-11-29): 365-day calendar (2026-11-17)**; **resolved 2026-11-17** (365-day ML calendar, `ml_calendar` test; row was stale): 31 December build never ran in a leap year | yes (missing builds => missing draws) | audit hard failure 1 | AU stress, leap year | `ml_audit_test` 20-season | AU 211 |
| C27 | World Cup 2026 | no creator for the tournament itself (only the 2022 one comes from dump) | unknown | probable | AU hard failure 2 | audit family check | AU |
| C28 | continental | `picks_for`: 2 clubs unresolved on probe 47 (one tie-break); incomplete-league branch (`Helper`/FUN_141546C70) not ported; country fill uses lowest-id league | no | - | PT; P28 G5 | `ml_continental_next` | PT; SH continental_next.cpp:21 |
| C29 | CL qualifier | duplicate rule unknown (targets 2, 3); reg 131 no list rule; reg 132 opponent differs | unknown | no reference | AU 125-127 | needs capture | AU |
| C30 | `Match::venue` | **closed (triage 2026-11-29): resolved 2026-11-24**; default fixed host-wide | no | resolved 2026-11-24 | P28 | - | P28 |
| C31 | leg-1 | **closed (triage 2026-11-29): merged (baseline C3)**; `MatchSim_ExtraTime` leg-1 special case not ported | no (result only) | relocated 0x144ADC450 LISTED | PT, FD:3919 | oracle on 0x144ADC450 | SH match_sim.h:52 |
| C32 | match sim | `formation_goal_bonus` no probe with k != 0; `result_allowed`, `penalties` read only, no capture | unknown | - | PT | - | PT |

### 1.3 Finance, objectives

| id | subsystem | discrepancy | RNG? | cause / dependency | evidence | verification | source |
|---|---|---|---|---|---|---|---|
| F1 | owner objectives | `MLObjectives_DayStep` (0x14132DC10) not ported: activation, evaluation, 30-day clearing, event 0x19 re-evaluation (0x14132DFB0); constructed careers stay at state 0, reward never pays; 89 x 2 condition classes; nine code templates | unknown | S1b required; no capture spans activation+result (probe 40 has results only) | FD:3725, 3732, 3771; plan sect. 33 | new capture; condition classes | plan:1145; FD |
| F2 | finance | settlement: item 0 scaling (`FUN_14153BFF0`), pending expense, loanee wages not modelled | no | read items | SH ml_day.cpp:576; P28 | ml_finance_test month starts | SH ml_day.cpp:547/576 |
| F3 | finance | appearance count rule unverified (match, played-XI player pairs) | no | - | SH ml_day.cpp:633 | probe | SH ml_day.cpp:633 |
| F4 | finance | star/named side term (2.0 / 0.5) taken as 1.0 (`FUN_14133D5A0`) | no | read | SH ml_day.cpp:673 | probe | SH |
| F5 | user finance | key 5 rows (extra league test) pay nothing; tier id list (`FUN_140EC2F00`) | no | read | SH user_finance.cpp:192 | `ml_finance_test` | SH |
| F6 | user finance | prize window not modelled (+0x230 filter) | no | read window | SH user_finance.cpp:221 | - | SH |
| F7 | finance | `Finance_ClearClubBlock` tail call 0x1447E3190 unread; block exact on 11 careers | no | relocated LISTED | FD:3920 | oracle (low prio) | FD |
| F8 | finance | **closed (triage 2026-11-29): evidence row: exact on probes 42/43**; probe 44 / ml_finance month starts: exact for probes 42, 43 | - | evidence | FD:1774 | - | FD |

### 1.4 Transfers, scouting, player events (daily loop)

| id | subsystem | discrepancy | RNG? | cause / dependency | evidence | verification | source |
|---|---|---|---|---|---|---|---|
| T1 | scout day | `ScoutComponent_Step` ~300 Next-draws (shuffle 0x14475D985) | yes | = U1 | FD:3916 | oracle + probe replay | FD |
| T2 | scout | exclusion list `FUN_140F97E80` and tracker `FUN_140F993A0` read as empty (creation only) | yes (candidate set) | in-season state | SH player_search.cpp:140; PT | probe 62d replay (one scenario) | SH |
| T3 | scout | league-value flags 0x3800 / kinds 11-13 not built | yes | read club +0x66C / row +0x80 | SH player_search.cpp:165, 203, 210 | - | SH |
| T4 | scout | kind-3 team read as user club; +0x41D != 0 as not-user; kind 10 (second user) not modelled; kind 0x16 as class 7 | unknown | single-player assumption | SH player_search.cpp:72,84,125; club_plan.cpp:109; search_layers.cpp:11 | - | SH |
| T5 | scout | tier clamp 9; none-league 0xFFFF compare | no | P2 | SH player_search.cpp:356, 391 | - | SH |
| T6 | club pass | buyer league reg +0x310 factor assumed 100 | no | - | SH club_pass.cpp:324 | - | SH |
| T7 | transfers | transfer model is open loop (about 385 signings a year whatever the state); approximate by decision | unknown | model, not game | AU 260; P28 | audit metrics | AU |
| T8 | transfers | `squad_need` thresholds only (<18 total; position minima); refilled by a free signing from the pool, not the game's search | yes (game search draws) | read search | PT transfer.tsv | - | PT |
| T9 | player moves | resolved 2026-11-30: return set, loan fields, returnee order and placement equal to the game on probes 42, 47, 48 (summer) and 45 (winter); residuals: same-day relisting and one loan extension (T7) | yes | - | PT | loan_return_test | - |
| T10 | roster | `roster_remove` compaction: read, not replayed; `roster_add` free (not exe-derived): in-season `Team_Squad_AddPlayer` modes 3 and 1 rebuild assigned to S1b | unknown | S1b decision 2026-11-24 | P28 sect. 30:1085 | divergence audit; moves C2 | P28:1085 |
| T11 | player events | type 16 tracker membership taken; heap-sort fallback as stable_sort (unreachable <127) | yes (tracker) | - | PT; probe 49 68/68 draws | `player_event_test` | PT; SH player_event.cpp:33 |
| T12 | loans | resolved 2026-11-30: `ml::build_creation_squads` runs the loader in creation record order with the user-club option (drop_owner) and the returns on the normalised ends; exact on probe 52 (1,021 loans, every loan field equal). Residual: `team::build_ml_squads` (Player.bin order, file ends) behind the legacy `platform::compute_team_keys` (season_cli, match_sim_test), not the career | yes | - | PT ml_squads, career_squads | career_squads_test | SH ml_squads.h:45 (legacy path only) |
| T13 | transfers | idle-user decay: club not refilled/renewed (policy, not a bug) | no | by design | AU 318 | - | AU |
| T14 | retirement | **closed (triage 2026-11-29): fixed (AU 287)**; flag depends on rating: fixed (cause 2, small) | no | fixed | AU 287 | - | AU |

### 1.5 Development, season switch, winter switch

| id | subsystem | discrepancy | RNG? | cause / dependency | evidence | verification | source |
|---|---|---|---|---|---|---|---|
| D1 | dev (S1b) | **closed (triage 2026-11-29): merged (baseline C3)**; daily sample's mark-0x12 branch not ported | yes (daily dev sample draws) | S1b obligation | FD:3564, 3573 | probe dev compare | FD |
| D2 | dev (S1b) | in-season `PlayerDev_NextPhase` logic not ported; phase reset only changes category (phases 1,2,0 => cat 1,2,0; 0xD => 6) | yes if NextPhase draws | readers: 0x141538720, 0x141328ED0, `PlayerDev_RecomputeNoTeam` 0x141328070 under 0x1413E3F50 | FD:3564, 3570 | probe 40/44 dev replay | FD |
| D3 | dev (S1b) | **closed (triage 2026-11-29): merged (baseline C3)**; regen handling of pair bytes and mark; `season_switch` resets phase and progress only | yes | S1b obligation | FD:3564 | - | FD |
| D4 | winter switch | `winter_switch.cpp:56` draws are not the game's; user club untouched; moved players' contracts unchanged | yes (P0; draws) | S1b decision 2026-11-24, moves C2 | P28 G5 P0 | probe 45 (Jan) | SH winter_switch.cpp:56 |
| D5 | season switch | flag rule for the set: month 8 after 30 June winter roll; game posts for every... | no | read | SH season_switch.cpp:171 | - | SH |
| D6 | season switch | resolved 2026-11-30: kept regens' contract end from ml::contract_offer_end (ComAgent_ContractLength via Retirement_SignKeptRegens 0x140F302D0), shared with K9; residual: winter and re-signed regens (T7), regen wage and offer check | yes | - | PT contract_offer.cpp | regen_test 515/515 | - |
| D7 | `Player_UpdateDerivedState` | July path runs for keys 10-13; port check open | unknown | verify | P28 G4 P1 | probe 42 | P28 |
| D8 | calendar | `Calendar_IsAugustStart` 0x144B22560 mutated: out of scope | no | not listed, fail closed | FD:3912 | none (use fit) | FD |
| D9 | calendar | 0x1447E9530 `odd:int3` out of scope | no | not listed | FD:3913 | none | FD |
| D10 | calendar | creation date fixed 2020-07-01; +0x1795D25 true | no | K8 | P28 | - | P28 |

## 2. Audit-test known differences (AT, AU)

| id | metric | known state | RNG? | source |
|---|---|---|---|---|
| A1 | `club_starter_slot_invalid_or_duplicate` | nonzero at every snapshot (3 to 93 clubs), first at first 1 July build; known baseline | unknown | AU 213, 321 |
| A2 | `slots_empty_t2/t3/t5` | 1-3 per season; duplicate-place shortcut | no | AU 213 |
| A3 | `club_roster_above_40` | 1-4 clubs from season 6-10 after pool shrinks | unknown | AU 214 |
| A4 | free pool collapse | 1,150 to 82 by season 20; game ref 1,181-1,358; open-loop signings | no | AU 223 |
| A5 | clubs with 6+ keepers | 10 to 40-53 (game 8-15) | no | AU |
| A6 | mean age / rating drift | 26.0 -> 24.7; rating 68.7 -> 65.4; no game ref after 2022-23 | unknown | AU |
| A7 | `owner_field_not_current_club` | grows 1,750 -> 10,400; game's field stale too | no | AU |
| A8 | idle user decay | by policy | no | AU 318 |
| A9 | audit start | season 2 from different dump (`probe44/edit44_1.bin`), not model's own state | - | AU 14 |
| A10 | leap year / WC 2026 | see C26 / C27 | yes | AU 211-212 |

Test names: `ml_audit_test` (entry `audit_entry_test`, core `audit_core.cpp` 67.8 KB), `ml_season_test`, `ml_consistency_test`, `ml_day_replay_test`, `ml_finance_test`, `ml_deals_test`, `ml_continental_next_test`, `ml_wc_qual_test`, `player_event_test`, `squad_test` (case 9 phase reset).

## 3. Dependencies (fix first)

1. **R1 (U1/T1) Next-draw shuffle 0x14475D985** blocks the daily draw chain on user-match and scout days. Prerequisite for U2, U6, U9, U10, U13, U14, T1, T8 and any exact generator state after a user-match or scout day. Oracle-runnable (LISTED).
2. **U2 / 0x144B2DDC0** after R1 (same body family); U3 (window +0x1789474) feeds U2 and U16.
3. **U4 (substitutes/played entries)** before U5, U7, U8, F3 (appearance count) and U17 (injuries/stamina results).
4. **Match engine (milestone 11)** before U17 and C32.
5. **D2 (`PlayerDev_NextPhase` in-season) and D1 (mark-0x12)** before D3; readers 0x141538720 / 0x141328ED0 first.
6. **D4 (winter switch draws)** after T10 (in-season `roster_add` rebuild); both move C2, need approval per change.
7. **C25 (0x144AF18E0)** before season 2+ competitions (C21, C27, C29); C26 (leap year) before any 20-season audit.
8. **C1 (`Competition_Playoff_BuildSplit`)** before C2/C10.
9. **F1 (objectives day loop)** needs the condition classes (FD 3732, 3771) then a capture spanning activation and result; F6 depends on the same window filter.
10. Fail-closed items (D8, D9) have no oracle path; verify only by probe fit.
11. Every item that "moves C2" needs user approval and a baseline proposal before landing (P28:1087).

## 4. Gaps in this inventory

- ports/*.tsv listed only by non-exact rows seen in the first screen of output (competition, scout, transfer, loadtables1, squad1); `k9.tsv` and `referee.tsv`/`national.tsv` rows were not individually reviewed.
- FINDINGS.md was grepped, not read; "dump-sourced"/"stand-in" day-loop rows were taken from P28 (all creation-time and resolved by the 2026-11-27 S1a closure, plan:1141: "no stand-in remains").
- RNG column is inferred from marker text; none checked against draw logs.
- `FUN_1415774C0` relocated status not looked up.

## B1 evidence (2026-12-01)
- U5, U8, F3: in 20,996 recorded match sides of probes 42, 43, 44 and 74 (user-club matches included) exactly entry slots 0..10 carry the played flag (+0xC bit 22) and slots 11..16 never: the stored XI is the set of played entries; empirical (`private-reference/b1/played_entries.py`, notes `private-reference/b1/notes.md`). U4, U7 (user substitutions) need a match played in the engine: no capture has one; they move to ME.
- U18: discipline entries (player +0xF0) never change value and never carry a suspension in probes 40, 43, 47 and 51 (season switch included); the CPU sim records no cards, so the suspension clause is inert in a simulated career (behaviourally equal); cards come from engine-played matches (ME). Save/load must carry +0xF0 through (notes check 2).
