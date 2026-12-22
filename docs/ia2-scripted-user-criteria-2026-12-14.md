# Integrated audit IA2: scripted user scenarios (criteria, session 126, 2026-12-14)

Written before code. Agreed with the user 2026-12-14 (separate scenarios; script isolated from the game RNG). Staged: IA2a = the
driver, the counts, the status-transition invariant and the scenarios `none`, `renewals`, `purchases`, `incoming_counter`; IA2b =
`loans`, `incoming_refuse`, `boundary`, `mixed`.

Start world: the fresh-career constructor (FC1, PES_AUDIT_FRESH): a dump-loaded World has no tracker entries (`entries_known`
false), so the user-squad fee cap and other user paths fail closed there.

## 1. Driver (test code only, tests/game/audit_core.cpp)
- `PES_AUDIT_USER=scripted` (with PES_AUDIT_FRESH) = the integrated fresh-career policy (FC1) plus a script; `PES_AUDIT_SCRIPT=<scenario>` selects it (default `mixed`;
  `none` = driver only). cpu / idle / integrated / FC1 unchanged byte for byte. Incoming offers on (PES_AUDIT_OFFERS implied).
- Runs `run_until(..., max_steps = 1)` in a loop; after each step the script is applied (the user acts between day steps). Observers
  stay read-only. The resume leg (PES_AUDIT_RESUME) keeps working in this loop.
- Script = `std::vector<Action> plan(const World&, const MlTables&, Scenario, ScriptState&)`: const World, no generator in scope (RNG
  isolation by construction). Actions are applied only through the public command entry points: run_user_offer, run_user_reoffer,
  run_user_command (kCmdAcceptPurchase, kCmdAcceptOffer, kCmdExerciseBuyOut). No direct World writes.
- `ScriptState` (per-negotiation re-offer counts) is audit-local and is serialised with the resume leg's save (or re-derived from the
  World) so resume equals the uninterrupted run.

## 2. Scenarios (deterministic rules; choices by lowest id / handle, fixed multipliers)
- `renewals`: no commands; the automatic renewal path (opt.user_renewals) counted.
- `purchases`: window steps: one transfer offer per window week to the cheapest affordable senior of the lowest-handle CPU club in the
  user's league; CPU counter -> re-offer at the counter's terms once, second counter -> let it lapse; agreed -> kCmdAcceptPurchase.
- `loans`: as purchases with kCmdOfferLoan / kCmdOfferShortLoan alternating, half with the buy-out enabled; exercise the buy-out of a
  loaned-in player with an option 30 days after arrival.
- `incoming_refuse`: incoming offers: no action (lapse); counted as user refusals by expiry (the game has no explicit decline command
  in the ported dispatcher: stated).
- `incoming_counter`: incoming offers: re-offer at fee x 1.25 (I4/I4b); CPU counter -> re-offer at its terms once; agreement reaches
  the I3b boundary (first boundary ends fidelity-relevant counting for this scenario; recorded).
- `boundary`: accept the first incoming offer (kCmdAcceptOffer) to exercise the I3b boundary deliberately; then continue (internal
  stability only).
- `mixed`: five seasons: renewals + purchases + loans + incoming_counter on TC id parity, accept on id % 4 == 3.
- `loan_buy` (session 145, closure item I4): loans as in `loans` without the buy-out exercise; 30 days after a loan's activation one transfer bid to the
  owner of the borrowed player, once per loan. Reaches the acceptance route for a player with a registered loan.

## 3. Counts (per scenario; attempted / succeeded / rejected (Invalid, Unsupported) separately; before / after the first boundary)
offers submitted (transfer, loan, short loan), CPU acceptances, CPU refusals, CPU counters, user re-offers (list 0 / 1), repeated rounds
(>= 3 rounds), expired negotiations (list 0 / 1), user acceptances (purchase / incoming), completed purchases, completed loans, loan
returns, buy-outs exercised / executed, renewals (A / B / accepted), released contracts, unsupported boundaries (date, contract, text).
A completed negotiation is not a completed transfer: executions counted from the executed deals only.

## 4. Acceptance criteria
- IA2-0 Driver equivalence: `scripted` + `none` equals the fresh-career run with offers on (PES_AUDIT_FRESH=1 PES_AUDIT_OFFERS=1, same build): METRICS / LOG / STATE (the max_steps = 1 chunking changes nothing).
- IA2-1 Positive counts: every count in 3 positive in at least one scenario before its first boundary (boundary counts in `boundary`
  / `mixed`); a 0 is reported with its reason and is not a pass.
- IA2-2 Integrity every step: station health (FC1 item 2), no orphaned contract, no dangling tracker / agent-list / list-4 reference,
  no duplicate execution, finance ledger balanced, squad limits, negotiation status transitions valid (new invariant: a registered
  contract's status moves only 1 -> 2 / 3, 3 -> 4, and release), all IA1 invariants.
- IA2-3 Determinism: two runs equal; resume leg equals the uninterrupted run (exit 5 otherwise).
- IA2-4 Default unchanged: gates vs C27f / c27foff SAME; ctest all pass, 0 skipped.
- IA2-5 References: per-scenario references (tag ia2-<scenario>); not a baseline, no promotion. Post-boundary results are internal
  stability evidence only, never original-game fidelity.

## 5. Not in IA2
CPU counter on list 0 seller side beyond the ported tables, I3b execution, UI edits, exchange players, list 2, T7 agents (IA4).

## 6. IA2a implementation rules (added by the porter, session 126; tests/game/audit_script.{h,cpp})
Rules the spec left open, chosen as the simplest deterministic ones:
- ScriptState is only `last_offer_week` (day_number / 7 of the last transfer offer, consumed whatever the result). Everything else
  (re-offer counts) is re-derived from the World: list 0 = kind-1 rounds of the slot's first negotiation; list 1 = kind-2 rounds. The state lives in
  the driver loop, so the in-process resume leg (which replaces World, generator and alt only) does not touch it. A restart of the process would lose it.
- `plan` takes `const ScriptState&` (not `&`); `apply` updates it.
- purchases: "senior" = age >= 20, not on loan; candidate clubs = the first `World::league_keys` list holding the user club, sorted by handle,
  the user club and clubs with an open negotiation (a TeamContract of status 1, 3 or 4 naming it as seller) excluded; affordable = fee >
  0 and fee <= `finance.transfer`; cheapest fee wins, ties the lowest record index; the first club with a candidate gets the one offer of the
  week (window open on the step's date, `DayCalendar::window_open`). A slot whose last contracts are PlayerContract + TeamContract with status 3
  is accepted (`kCmdAcceptPurchase`); a slot with no round waiting for the CPU, every last contract status 1 or 3 and at least one 1 is a
  counter: one re-offer at the counter's terms (no override) when the user has made exactly one offer round, none after a second counter.
  Squad limit: no offer or acceptance when roster + queued deals + accepted slots reaches 40. Without it the port executes a purchase into a
  full squad and leaves a player with team0 set and no roster place (structural invariant dup_player_12c_set_without_club, exit 4; the game's
  UI pre-check that prevents it is not ported: finding for the main session, reproduced by removing the limit).
- purchases needs `World::scout` (UserOffer_IsScoutedPlayer); a constructed career holds none, so the scripted purchases run gives it the
  empty block after `scout_day` was decided (scouting stays off as in the fresh run). An audit fixture, not a claim about career creation.
  Without it every offer is Unsupported ("the scout records are not held").
- incoming_counter: a list-1 slot with no kind-2 round waiting, every last contract status 1 and fewer than 3 own re-offers: the first re-offer
  asks fee x 5 / 4 (integer), later ones keep the CPU counter as it stands. Nothing is accepted.
- Counts: CPU answers are counted per answered contract (a purchase has a PlayerContract and a TeamContract, so up to two per offer);
  `user_moves.executed` = station message 0x10C0015 in the command and day reports (the executed moves of the user club); expired = a slot
  that vanished while no last contract had status 3 to 5 at the previous look; vanished = all disappearances; released.contracts =
  DayReport::contracts_released (players whose contract ran out), not the tracker's releases. Every step is looked at once after the step
  and its window days, so a slot opened and closed inside one step is not seen. Phase before / after = `first_unsupported` set at the
  previous look. Boundary text = the issue text of the command, or the step's unsupported lines without the player-event notes.
- Status transitions (IA2-2): the strict set 1>2, 1>3, 3>4 is too narrow for ported paths: CloseSlot sets 2 from 1, 3 and 4, the station step
  sets 4>5 and 5>7, and a renewal passes 3>4>5 inside one step. Violation = a backward move other than a close, or a move out of 2, 6 or 7 except
  to 7; the histogram of all moves is printed (`IA2 status transitions old>new`). Watched in every policy; a default run prints and stores
  nothing unless it counts a violation (then exit 6 applies to scripted runs only).
- Output keys of a scripted run start with `ia2.` / `IA2 ` so IA2-0 can drop them when diffing against the plain fresh run.

## 7. IA2b implementation rules (session 127; tests/game/audit_script.{h,cpp})
- UI pre-check (UP1, ml/user_precheck.h) before every command, against the World as the step's earlier actions left it: a message code
  means the user cannot start it (counted `cmd.<kind>.precheck_refused` and `precheck.<kind>.code<N>`, command not run); Unsupported
  blocks offers and purchase acceptances (fail closed, `precheck_unsupported` with its reason) and lets the commands whose pre-check
  branch is not ported (2 accept offer, 0x12 buy-out) run, counted as such. Offer candidates are filtered by the pre-check (the UI would
  not start a refused offer). The IA2a squad heuristic (roster + queued + accepted < 40) is removed: code 3 of the acceptance replaces it.
- loans: the offer command alternates kCmdOfferLoan / kCmdOfferShortLoan per loan offer; every other pair enables the buy-out (default
  terms). An agreed list-0 slot whose last contracts include a TeamContract with status 3 is accepted (a loan may have no PlayerContract).
  Buy-outs: a loaned-in TeamContract (UserDeals::loaned_in) with a buy-out option not yet exercised (byte +0x10 == 0), 30 days or more
  after its status date -> kCmdExerciseBuyOut.
- incoming_refuse: no action. boundary: the first open incoming offer (no own re-offer) is accepted once (kCmdAcceptOffer).
- mixed: renewals automatic; one offer per window week, transfer on even weeks and a loan on odd weeks; buy-outs as loans; incoming by
  the slot's TeamContract id: id % 4 == 3 accept, other odd ids lapse, even ids re-offer as incoming_counter.
- Every distinct issue text of a non-Done command is printed with its count (`IA2 <scenario> issue xN <kind>.<result>: <text>`).
