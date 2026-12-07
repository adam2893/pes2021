# Master League career lifecycle, news and narrative: status and milestones

Written 2026-12-03 at the user's request. **Approved 2026-12-03** (user): S1e stays a separate stage between S1d and S2; N1-N5
and L1-L5 are mandatory for playable Master League; captures consolidated (VM queue rows 16-18), debugger-forced for rare events,
offline preparation complete before the user is asked. Binding design rules:
- The simulation, event generation, persistent state and management actions are independent of the UI. The original menus and the
  headless verification call the same operations.
- A management transition (club change, national job accepted / resigned, sacking) is one shared lifecycle operation that updates
  every affected system coherently, never separate patches in each consumer. It covers seven mandatory Master League features and where they sit in the roadmap
(S1b, S1c, S1d, then **S1e**, then S2, UI and ME). S1e is new. Playable Master League is not complete until every milestone
below passes its acceptance criteria. These milestones are part of guide section 18's Gate E (management lifecycle) and make it
concrete.

General acceptance rules (from CLAUDE.md and guide 18.5):
- Every behaviour comes from the executable: a static read first, then a capture of the same action in the original game.
- Every new piece of state lives in `ml::World`, is saved by `world_save` (format version raised), is in the state hash and survives
  both a session save/load and a career restart.
- A path that reaches unread behaviour reports it as unsupported. It never substitutes invented behaviour.
- The milestones are headless. Events and messages are data with a lifecycle and no presentation. The UI stage renders them later.

## 1. Status of the seven features

| Feature | Existing implementation | Partial research | Unimplemented |
|---|---|---|---|
| Club job offers (receive, accept) | none | `World::club_job` (EditData +0x1798AB0) is loaded and saved (B7a); `EditData_FindTeamByKind` kind 0 read (FINDINGS 4654) | offer generation, triggers, evaluation, the accept / decline paths, the offer's expiry |
| Changing managed club mid-career | none. The audit harness hands the user club to the CPU for its own purposes; that is not a club change | the club job word, and the list of systems that read kind 0 (objectives, finance, squads, transfers, scouting) | the move itself: what the game resets, keeps or re-derives (objectives, budgets, user flags, training table, scout block, messages) |
| National-team offers (receive, accept, decline) | none. Every system assumes no national job (FINDINGS 4204 shortcut) | +0x1798AB4 = the national job (kind 1). Probe 43's user declined an offer without capturing it (FINDINGS 1598) | offer trigger and timing, payload, accept / decline, the nation selection rule |
| Simultaneous club and national management | none | national duty stamina and window in the day step (`ml_day.h` step 7; CPU side only) | user national squad selection, the national calendar for the user, every kind 0 / kind 1 reader checked under both jobs |
| Resigning the national job | none | none | everything |
| Complete news and messaging system | none. Message 0x5C is identified, not ported (`docs/s1d-inventory.md` N1) | `Manager_Messages_Post` 0x1414DC4E0 (guess): 200 records of 0x38 at manager +0x80A98, kind 0xFF free, kinds 0x36/0x37 capped at 16. Known posters: N1 (qualification), N2 (MLCoach schedule), the owner-objective news posts (B7a, not modelled), the injury event after `Injury_PickType` (unread) | the message catalogue, the posters and triggers, payloads, the lifecycle (post, read, expiry, eviction, replies), news text resources, persistence |
| Owner meetings and narrative events | owner objectives' day cycle and the Judge/Request classes for the evidenced ids (B7a, baseline C12) | `OwnerObjective_AssignSeason` 0x140FB6C60 read (FINDINGS 4632); the objectives' news parameter (`OwnerTaskJudge_Prep`) | AssignSeason after season 1, the owner meeting (when, content, outcomes, effect on objectives and job security), sacking, other narrative events (inventory needed) |

## 2. Milestones

S1d builds the message and news system first. The job lifecycle in S1e delivers offers as messages, so it depends on S1d.

### S1d: news, messages and narrative

**N0. Inventory, read only.** List every caller of `Manager_Messages_Post` and of any other news or message poster (a scan of the
call sites, plus the string and text resource tables), with each poster's trigger, message id, payload fields and reader. Output:
`docs/s1d-inventory.md` complete, with one row per message id.
- Acceptance: every call site of the posters is accounted for (ported later, deferred with a reason, or presentation only). The
  inventory gives the number of message ids found and the number read.

**N1. Message store as World state.** The 200 x 0x38 record layout (kind, date, parameters, read flag, links), the free-slot rule,
the per-kind caps (0x36/0x37 at 16) and eviction when the store is full.
- Acceptance: the loader reads the store from dumps and the store round-trips through save/load. For every dump pair in the
  probes, the store diff is explained by the posts and expiries the model predicts (0 unexplained records).

**N2. Event generation, by poster group.** Port each poster from the inventory with its trigger and payload: qualification
(N1 row), owner objectives (start, progress, result), injuries, transfers and contracts (offers, completions, expiries),
competition results and awards, the board, the national team. Messages that need a reply (offers) carry their pending state and
deadline.
- Acceptance per group: in the five-season audit, the posts are listed day by day. On capture days, the model posts the same
  message ids with the same payloads, in the same order, as the dumps' message store, with 0 mismatches over every day pair of the
  probes. A poster whose trigger state is not modelled reports unsupported.

**N3. Message lifecycle.** Read and unread state, expiry, the effect of an answer (accept / decline) on World state, and the
answer's default when the deadline passes.
- Acceptance: for each reply-type message, a capture (or a static read where no capture exists, marked as such) of the answer and
  of its timeout. Behaviour is the same after a save/load between the post and the answer.

**N4. News text and parameters.** Resolve message ids to the game's text resources and parameter substitution, read from the
user's installed data and not embedded.
- Acceptance: for every ported message id, the resolved text matches the game's text for the same payload (a screenshot or a
  text capture).

**N5. Owner meetings and narrative.** `OwnerObjective_AssignSeason` for every season, the owner meeting (trigger dates, the
evaluation it reports, its outcomes), job security and sacking, plus any other narrative event the inventory finds.
- Acceptance: a five-season run reassigns objectives each season the way the game does (captured at two season starts). The
  meeting's trigger and outcome match a capture. A sacking path is either captured or read statically and reported as
  static-only.

### S1e: management lifecycle (new stage, after S1d and before S2)

**L0. Read.** The offer generators for club and national jobs: trigger dates, eligibility (reputation, results, objectives), the
choice of club or nation, offer payloads and deadlines. The accept, decline and resign handlers, and everything each handler
writes.
- Acceptance: the list of writers of +0x1798AB0 / +0x1798AB4 and of every field those handlers touch, each with an evidence
  level.

**L1. Club job offers and club change.** Offers are generated and delivered as N2 messages. Accepting one moves the manager
(club job, user flags, the training table, the scout block, objectives, budgets, the message store) the way the game does.
- Acceptance: a VM capture of a club offer accepted mid-season, and one at the season boundary. After the change, World state
  equals the dumps on every component the move touches. A five-season audit with a club change keeps every invariant (idle-user
  invariants included) and runs to the end.

**L2. National-team offers, accept and decline.** Generation, the nation, the payload, accept and decline.
- Acceptance: captures of an offer accepted and of an offer declined (probe 43's declined offer was not captured). The national
  job word, the national squad and the calendar after acceptance match the dumps.

**L3. Simultaneous club and national management.** Every kind 0 / kind 1 reader (`EditData_FindTeamByKind` callers) is audited
and correct with both jobs held. The user's national squad selection and national fixtures run inside the day loop.
- Acceptance: a capture spanning an international window while holding both jobs. Club and national state match the dumps
  across the window. The audit runs five seasons holding both jobs.

**L4. Resigning the national job.**
- Acceptance: a capture of the resignation. The state after it matches the dumps, and later offers behave as the game's.

**L5. Lifecycle under save/load.** Every pending offer and every job held survives a session save/load and a career restart.
- Acceptance: `season_run`-style criteria: save on the day an offer is pending and on a day both jobs are held, then continue. The
  run is identical to the uninterrupted one.

## 3. Captures needed (queued 2026-12-03: `docs/vm-capture-queue.md` rows 16-18)

A club offer accepted mid-season; a club offer accepted at the season boundary; a national offer accepted; a national offer
declined; an international window while holding both jobs; a national resignation; owner meetings at two season starts; a
sacking, if one can be produced. Each is a staged probe on the Unraid VM, with saves restored afterwards.

## 4. Order and dependencies

S1b (B10, then B3 wiring, T7 promotion, B2), S1c, then S1d N0 to N5, then S1e L0 to L5, then S2, UI, ME. N0 and L0 are read-only
and may run earlier whenever S1b is blocked on captures (plan section 38 rule). The playable Master League acceptance (guide Gate
E) needs N1 to N5 and L1 to L5 passed.

## 5. Other items to assess before playable Master League acceptance

- B10 D2b special-phase gates 1, 2, 18, 19, 20, 21 (unsupported, taken false): their missing inputs and the cumulative effect on user
  players' development over several seasons (`private-reference/b10/notes.md`).
- B10 (D2b user player table, B10b daily training growth, B10c entry lifecycle): **implemented, behavioural, with residuals** (2026-12-04,
  session 85; not exact, not verified as a whole). Residuals: the entry kind is ported since session 93 (`ml::training_default_kind`, rule
  from the PS4 twins, 4,233/4,233 Windows captured kinds; baseline C25; FINDINGS session 93), but DefaultKind's 30 and user-selected
  kinds (>= 0x16) are not modelled or not covered. U9 (session 94, merged): entry +0x158/+0x15C/+0x160 are World state (save v12,
  hashed) and DailyPointsRoll is ported (`ml::training_points_roll`); its residuals: progress below 40 (entry bytes +8..+0x15, match
  minutes), the Notify history append, no runtime check of the eligible list / selection draw / style change, 8 weekly-roll spans of
  probe 81 leg B not attributed draw by draw, the august_start scheduling shortcut; mid-season joiners (probe 85); the
  match term (needs the match engine's result record); unported DailyStep helpers, the kind-10 path and the param-3/4 table sets;
  growth after creation checked only against the captures held; the manager job-change re-init (`Finance_UserClubSetup`, with
  the job-change path).
- D7: player +0xF0 competition registration / discipline list (15 x {reg id, flags}) held in the World with its writers (July path
  `Player_UpdateDerivedState`, moves, cards) before user matches read suspensions and cup-tied eligibility.
