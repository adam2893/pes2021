# A7 stage 1: user-club tracker and contract station (data model, daily rules, persistence)

Session 99, 2026-12-09. Track C (port), from the Track B reads in FINDINGS "session 99" and `private-reference/t7/a7/notes.md`
("Session 99 reads", "Session 99 (later)", "Session 99: persistence"). Architecture approved 2026-12-07 (`docs/t7-a7-scope-2026-12-07.md`
section 3); investigation order approved 2026-12-08. Baseline C26b; T7 stays off and unpromoted.

## 1. Scope

In: the persistent state and the day rules that are read well enough to port, with no producer of negotiations yet.
- A contract store (the game's ContractStation): contracts identified by a u16 id, with kind, status and the status date.
- Negotiations: an ordered list of rounds {contract id, round kind, date A, date B}. Identity = the first live round's contract.
- The tracker: three lists, each an ordered vector of slots, each slot an ordered vector of negotiations.
- The rules read so far: register, unregister (now or deferred to a date), slot close, the tracker daily step, the station daily
  activation, compaction, add-or-update of a negotiation.
- World ownership, state hash, `save_session` and `save_career` (version raised), continuation tests.

Out (later stages, each with its own criteria): every producer of negotiations (user commands, incoming bids, DailyStepFirst renewals,
the agents' bids for user players), the apply functions of an activated contract (club change, wages: S1e / T7), manager messages and
news (S1d: the step only reports which message ids it would post), coach contracts (S1e; the store stays generic), UI.

## 2. Semantics to implement (all probable, static; names provisional)

Statuses are kept as numbers with provisional comments, not semantic enum names: 0 created, 1 registered/open, 2 closed without a deal,
3 refused, 4 agreed, 5 in force, 6 withdrawn, 7 ended or superseded.

1. **Register(contract, status):** id from the free list if any, else max id + 1 (ContractStation_RegisterContract 0x140F58050). Status 1
   from the station's queue for a contract whose id is still unset; status 5 for an existing in-force contract.
2. **Unregister(id):** removes the contract; reports listener message 0x10C0014 (ContractStation_Unregister 0x140F58730). Unknown id: no-op,
   returns false. The freed id returns to the free list.
3. **Slot closed (0x10C000E at the station):** collect the ids of the live contracts of every round of the negotiation (unique, round
   order); if the message date is today or invalid, unregister them now; else record them for unregistration on that date
   (ContractStation_OnSlotClosed 0x140F584A0). The deferred list is persistent state. Its processing day is not read: process it on
   the first day whose date equals the recorded date, in the station block (shortcut, marked in code and in the port row).
4. **CloseSlot(list, index, today_flag)** (UserClubTracker_CloseSlot 0x140EF64A0): out of range: false. Date = today when the flag is set,
   else today + 1 day. For each negotiation in the slot whose last round's contract is live: status 2, then message 0x10C000E with
   {negotiation, date} (rule 3). Then the slot is emptied (not removed). List 0 also clears its subject in the five-entry table (keep
   the table only if a consumer is ported in this stage; otherwise record it as unported).
5. **Tracker daily step** (UserClubTracker_DailyStep 0x140F04C70), for list 0, 1, 2 and each slot in order, scanning every negotiation's
   last round first: R = any status 5; E = any status 2 with today > date A (strict); A = any status 4; D = any round's date B < today
   (strict). Dates compare year, then month, then day. Then: R -> empty the slot (no status change, no message); else E -> CloseSlot(flag
   0) and remove the subject player from the owner's 100-entry handle set; else D and not A -> CloseSlot(flag 0), on success report
   manager message 118 with the list number. After each whole list: remove empty slots (compaction). After all lists: if today has
   calendar event 31 and a 118 was reported, report message 109. The list-1 local copy in the game is dead code: not ported.
6. **Station daily activation** (ContractStation_DailyActivate 0x140F566E0): each contract in station order: status 4 with a valid date
   and today >= date -> status 5, then apply by kind (not ported: report the apply request), unregister when applied; status 7 ->
   unregister after the pass. Since apply is not ported, stage 1 keeps the contract registered and reports it (explicit, tested).
7. **Add-or-update** (UserClubTracker_AddNegotiation 0x140F093E0): a same-subject negotiation anywhere (given list first, then the others)
   is replaced in place; else list 1 appends a new slot; list 0 joins the slot whose team contract includes the player; list 2 is not
   read: refuse (return an explicit unsupported result).
8. **Order in the day** (MLMode_DailyComponentsStep 0x140F67630): user-club block (DailyStepFirst [not ported], then the tracker daily
   step) first, before scouting and the agents; the station block after TransferManager_RunDueDeals. Changes become visible at the end
   of each block (single-threaded port: sequential calls give the same result; no snapshot copies needed while no reader spans blocks).

## 3. Acceptance criteria (written before implementation)

- C1 Unit tests for each rule above, including the boundaries: date A == today does not close (E strict); date B == today does not
  close (D strict); activation on date == today does activate; R beats E beats D; A blocks D but not E; compaction only after the
  whole list (indices stable within the pass); unregister covers every round's contract, not only the last; deferred unregister fires
  on the recorded date and not before; free-list id reuse; unknown id no-op.
- C2 Persistence: World state hash covers the station, the deferred list and the tracker; `save_session` and `save_career` round-trip
  them (continuation test: save, load, run N days, identical hash to the uninterrupted run, with a non-empty tracker built by the test
  through the add-or-update API). Save version raised; older versions refused as before. `save_career`'s equivalence to a game reload is
  not claimed (VM queue row 22).
- C3 No behaviour change: with no producer, gates vs c26b / c26boff give METRICS, LOG and STEPS SAME; STATE differs only by the new
  hash components and the save version (the approved "no behavioural change" rule of 2026-12-07). ctest all pass.
- C4 Code rules: `src/game/` only, no platform headers, no raw addresses as data (provenance comments only), no fitted constants, the
  unported parts explicit (`shortcut:` or unsupported result), port rows in `db/seeds/ports/` with fidelity (behavioural, static).

## 4. Runtime verification queued

VM row 22 (persistence across save and load, write scopes at save). A tracker dump series across user actions (scope doc section 5)
stays queued for the producer stages.
