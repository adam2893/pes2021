# Session handoff (start a fresh session from this file)

Consolidated 2026-12-06 (session 93, after C25); updated 2026-12-07 (session 94: U9 merged, T7 late-July fix, A1-A8 criteria approved, FL27 fixture started; session 96: C26a promoted, days-out proposed; session 97: C26b promoted, T7 rebased; session 98: A7 transaction and status reads, January 10 seeds, guide v5 authoritative; session 99, 2026-12-09: A7 status writers and tracker semantics complete, persistence static part, A7 stage 1 and stage 2a merged, save v16, renewal reads started; session 100, 2026-12-08: renewal creation read, probes 95 / 96 observed the renewal lifecycle, criteria draft blocked pending rewrite, no code change, master 10765ec; session 101, 2026-12-08: probe 97, renewal lifecycle settled, criteria rewritten, A7 stage 2b implemented on branch a7-stage2b-renewals-r2, gates run, C27 conditionally approved pending the roster-cap investigation, master 0f20620; session 102, 2026-12-08: roster-cap cause fixed, C27 promoted, master a2ddbf5; session 102 later, 2026-12-09: A7 item 1 (read scopes) done, item 2 needs VM row 22, master aa041eb; session 103, 2026-12-09: probe 98 = VM row 22 done, negotiations persist across save/load, P98 test, C27a promoted (station ids, save v18), A7 item 3 mechanism identified, item 4 planned, master c2e10c2; session 104-105, 2026-12-09: path E read and implemented, C27b promoted, master 5dc59e2; session 106, 2026-12-10: E6 done on the VM (probes 99, 99b, 99c), finance fields loaded and cleared, C27c promoted, roadmap 18.12 / 18.13 recorded, master 8bc0d0a; session 107, 2026-12-10: path U read and staged (U1 / U2), U1 implemented on branch a7-path-u1 (not merged; 3 ctest failures on the +0x144 bit 30 flag, Option A approved for session 108), master c89a257; session 108, 2026-12-10 / 11: Option A, probe 100 (U1-6) and two fixes, numerical policy (guide 18.14), C27d promoted, master dac86a9; sessions 109-110, 2026-12-11: U2 plan, status 3 corrected, club and player acceptance chances read, 12 PS4 twins, cross-platform policy made mandatory, CLAUDE.md tracked again, no code change, master 35861e4). session 111, 2026-12-11: U2a reads, criteria and implementation on branch a7-path-u2a (885f9b7; gated, not merged), no code on master (9bf69ac)); session 112, 2026-12-11: U2a merge corrections, gates all SAME, merged without promotion (master 08abc37); session 113, 2026-12-11: U2c read and implemented (first-round counter-offer), gates all SAME, merged without promotion. session 114, 2026-12-11: U2d read and implemented (accepting a counter, the user's later rounds, previous-contract terms), gates all SAME, merged without promotion (master bc66250); session 115, 2026-12-12: gate-runner fix, probe 101 (re-offer, accept, cancel observed; option-presence discrepancy), test on branch s115-probe101, no production change; session 116, 2026-12-12: U2e read and implemented (submit option prune, the counter's bonus option, fixed options), gates all SAME, merged without promotion (master 2120c57); session 117, 2026-12-12: path L reads, probe 102 (loan, buy-out exercise, renewal option capture), criteria on branch a7-path-l, no code; session 118, 2026-12-12: path L implemented (loans with an optional buy-out, acceptance, exercise, expiry; save v23), gates all SAME, merged without promotion (master c4b2ab6); session 119, 2026-12-12: path I reads (generator = player events, list-1 routing, probe 101 incoming offers never answered by the CPU) and stage I1 implemented (posting, lapse, refusal, acceptance up to the posted round), gates all SAME, merged without promotion (master 967dd95); session 120, 2026-12-12: verification coverage matrix, integrated audit step IA1 (World::player_events, save v24, `integrated` policy; gates all SAME), I2 reads (OnMatured, generator flagging), PickClubs found to be an I2 prerequisite; session 121, 2026-12-12: I2a reads (PickClubs, candidates, finish, valuation helpers, roll hit order), PS4 twins, I2a / I2a-0 criteria; the user squad's entry contracts found to be an I2a prerequisite (I2a-0), no code (master 18e9a5a). session 122, 2026-12-12/13: I2a-0 implemented (the tracker's held contracts: setup pass, deal handlers, station apply step, renewal walk, fee cap; save v25), gates all SAME, merged (master 8ad73dc); session 126, 2026-12-14: I4 and I4b merged (incoming counter-offers; list-1 round kind corrected), IA2a scripted user audit merged, PS4 reference made a standing resource, dashboard overhaul merged (master 0657d70); session 127 (with its continuation 128), 2026-12-14: PostDeal_B close scope fixed (cdfeb81); session 128 later: UP2 pre-checks 2 / 0x12 and run_validated_command merged (28f8330), +0x1674D94 read and deferred; UP1 (the UI offer pre-check, read-only, shared Team_SquadCountWithLoans with the user queue term) and IA2b (loans, incoming_refuse, boundary, mixed) merged (master 6283076); session 125, 2026-12-13: clean gate rerun SAME, I3b read (execution blocked on probe 103 V6), I4 reads 3-4, no code; session 124, 2026-12-13: calendar correction promoted as C27f (user approval), fc1b recorded, I3 implemented and merged (c6feb9e), ps4ref merged; session 123, 2026-12-13: FC1 fresh-career audit merged (65a9d26), I2b merged (shared agent deal queue + FlushDeals, opt-in generator; master 7c52d3d), Negotiation_SameSubject corrected, calendar correction implemented on branch `calendar-refill` (approved for implementation, not for promotion; gates differ, attribution pending). This file holds only the current state and the work queue. History is in `FINDINGS.md`
and git: the previous long-form handoff (sessions up to 93, every per-session "NEXT SESSION START" block, B5/B6/B7/B10 histories) is
`git show 8f033a4:docs/session-handoff.md`; the one before the 2026-12-01 consolidation is `git show f37a691:docs/session-handoff.md`.

## Continuation prompt (paste as the first message of a new session)

```
Continue the PES 2021 portable reconstruction.

Read CLAUDE.md and docs/session-handoff.md first. pes-workflow-guide-v5.md is the authoritative specification; read only the sections a task needs.

Check the repo, branch, worktree state and the current baseline (gates.sh default, c27f; preserve c27f and c27foff). Then resume at section 1 "NEXT (session 129)" of the handoff and follow the user decisions of 2026-12-15 in section 6.

Order for this session (each bounded item at most one session; record open remainders as obligations):
1. IA2 deadline cause: deterministic reproduction and trace of UserOffer_RoundDeadline and the fixture lookup (August-start / next-season fixture hypothesis); no fallback deadline.
2. User agent inbox: full reading (structure, producers, contents, eligibility, triggers, release, save / load, relation to tracker and agent lists); then the competing-negotiation close if established and reachable in the port; never the old broad same-player close.
3. User wake date EditData +0x1674D94 on a separate branch, only with all four writers established (else the reader stays off, explicitly); standard and idle audits, every difference explained, baseline change presented for approval, not promoted.
4. Slot lookup consolidation where the call offsets show equivalence (a difference is a gated behaviour fix); remove merged worktrees after checking for unique work.
5. Then the career settings coverage audit in a fresh session, then the remaining T7 local items. I3b stays deferred until probe 103 V6; do not retry the VM repeatedly.

Static research uses both binaries (CLAUDE.md "Cross-platform static research", guide v5 18.13): use the enriched PS4 reference early and report cross-platform coverage.

Keep strict fidelity: behaviour taken from the executable, no fitted rules, persistent state, shared implementations. Report default and PES_IA2_RETRY=1 results separately.

Use the optimised verification workflow: build-opt, focused tests while working, and the full gates.sh run at each integration (never edit a worktree while its gate runs). Keep the verification log, seeds, handoff, runtime register and public dashboard current. Give me short progress summaries and keep working. Stop only for blockers, VM interaction, significant regressions, baseline approvals or material architectural decisions.
```

## Handoff completeness (before saying "handoff updated")

Run `python3 -I src/tools/handoff_check.py` (must print `ok`), then read sections 1, 2 "Current order", 3, 4, 5, 6, 7 and 8 against
what the session did: new state, decisions, limitations, repo / branch / backup, verification. The script checks only mechanical facts.
Dashboard (CLAUDE.md "Public progress records"): every gate of the session is in `docs/verification-log.tsv` (`gate_record.py`); the
registry `docs/public-progress.json` describes what the session changed (subsystems, roadmap, focus, changelog); each `DASHBOARD
review flag` line the script prints is resolved or consciously confirmed.
Then, after the handoff and FINDINGS are committed, refresh the Hindsight bank `pes2021` (user decision 2026-12-12; one command, about
25 parts, replaces the earlier copies by document id; log in `logs/hindsight_sync.log`, every part must say `accepted`):
`python3 -I private-reference/hindsight_push.py state docs/session-handoff.md > logs/hindsight_sync.log 2>&1 && python3 -I private-reference/hindsight_push.py findings FINDINGS.md >> logs/hindsight_sync.log 2>&1; grep -c accepted logs/hindsight_sync.log`
Add any new or changed memory file, criteria doc or plan to the same command. Hindsight is a recall aid: the repo files stay authoritative.

## 0. Report template for static research sessions (guide v5 18.4, 18.13)

Each session bullet below that includes static research ends with one compact **Cross-platform coverage** line:
Windows functions / groups read; PS4 mappings attempted (method), succeeded, failed; PS4 functions read; useful findings or
differences; reason for any Windows-only analysis. Acceptance criteria for a new mechanism name the static sources and verification.

## 1. Current state

- **NEXT (session 129), in this order (user decision 2026-12-15, section 6; each bounded item time-boxed to one session, open
  remainders recorded as obligations; the settings audit then starts on schedule in a fresh session):**
  1. **IA2 deadline cause** (independent of the wake date): deterministic reproduction of "offer round deadline: no transfer-window
     status-2 day within 366 days" (IA2 mixed, after the boundary); trace UserOffer_RoundDeadline 0x140F02110 and the fixture lookup
     (FUN_14151CC70) against the hypothesis "August start turns event status 2 into 1 and no next-season user fixture exists yet".
     No fallback deadline.
  2. **User agent inbox** (before any cleanup): structure and capacity, initialisation and ownership, producers (UserAgent_InboxInsert
     0x140F40F50 via UserAgentComponentBase_HandleMessage 0x140F3F570), negotiation and contract kinds, eligible buyers and statuses, the
     triggers 0x10C0016 / 19 (UserAgent_OnDealExecuted 0x140F3F6E0) and 0x10C0015 / 18 (UserAgent_OnUserMove 0x140F3FBB0), release of
     entries and contracts, save / load, relation to the tracker and agent lists; ps4ref early. Then port the close if the semantics are
     established; if the inbox has no producer in the port, document it and leave the close unported (no dead code). Never reintroduce
     the old broad same-player close.
  3. **User wake date +0x1674D94** (approved to implement on a separate branch; NOT approved to promote): implement only when all four
     writers are established (0x140FA80B0's caller via vtable 0x1427FBB38 and its payload first; UserClubTracker_SweepWakeDate 0x140F05840;
     ScoutComponent_StampListDate; ScoutComponent_Step's no-result branch), with initialisation, persistence (rename / extend
     `World::scout_list_date`) and the window-status reader; otherwise the reader stays off with an explicit unsupported marker. Also
     correct the over-restrictive "event 2 / 9 ... needs +0x1674D94" issue for dates other than today. Run the standard and idle audits,
     explain every difference, present the baseline change for approval; preserve c27f / c27foff.
  4. **Maintenance:** merge the older `slot_team_contract` copies (user_answer.cpp, player_event_pick.cpp: identity round) into
     `slot_round_contract` only after reading each call site's round offset; where they differ it is a behaviour fix (gate + regression
     test), not a refactor. Remove merged worktrees (`ia2`, `i4`, `i4b`, `cal`, `i3`, agent-* etc.) after checking each for unique commits
     and needed evidence. Keep default and PES_IA2_RETRY=1 results reported apart.
  5. **Career settings coverage audit** (guide 18.12) in a fresh session, then **T7 local items**. I3b stays blocked on probe 103 V6.

- **Session 128 later (2026-12-14; Tracks B, C, verification).** (1) **UP2** (branch `precheck-212` 8ba4c53, 0f72aed, 8682c44; merged
  28f8330): the UI argument of commands 2 / 3 is the whole tracker slot (UI object +0xA8, sub_140CC4730); UserClub_TrackerHoldsPlayer's
  third argument is a round offset (code 9 = exchange player elsewhere; a plain incoming offer never gives 9); commands 2 and 0x12 ported
  (`offer_precheck(w, t, cmd, player, slot)`, shared `slot_round_contract`), `run_validated_command` (Validated / Rejected / Unsupported;
  only Validated runs the unchanged dispatcher) used by the IA2 script. Defect found by IA2 boundary and fixed (command 2 for ordinary
  squad players: Player_BelongsToUserClub is nibble 3). Criteria `docs/up2-precheck-2-12-criteria-2026-12-14.md`; seeds up2s128 (+ 3
  rows updated, struct EditData +0x1674D94). Gates s128up2b / s128up2boff SAME (section 8). (2) **+0x1674D94 read**: "user wake date"
  (writers UserClubTracker_SweepWakeDate, 0x140FA80B0, scout stamp, scout no-result; reader window status only for today): no effect
  on negotiation deadlines; port deferred (baseline change; capture requirements in FINDINGS). The session-127 claim that it caused the
  IA2 deadline failures is corrected. (3) **Competing negotiations**: CPU agents have no 0x10C0015 / 16 handler; the user agent
  (0x140F3F6E0 / 0x140F3FBB0) closes its slot inbox's other-buyer negotiations; obligation recorded, nothing ported. (4) IA2 reruns
  default and retry, all exit 0, no violations (FINDINGS). **Cross-platform coverage:** Windows for every claim; ps4ref `win` gave no pair
  for the UI functions; `const 0x10C0015 / 16` found one unrelated PS4 listener; Windows-only because the questions were argument and
  offset semantics settled by assembly.

- **(Superseded by session 129 above) NEXT (session 128), in this order (continues the session-127 order; UP1 and IA2b done):**
  1. **IA2 findings (user order, section 6):** (a) DONE (session 128, merged cdfeb81): PostDeal_B closes only its own slot; port fixed,
     regression tests, IA2 loans default and retry 0 violations (FINDINGS "session 128: PostDeal_B"). (b) Pre-check
     branches for commands 2 and 0x12 (the UI's contract argument first), plus `run_validated_command` (section 6 conditions) used by
     the IA2 script. Started: `private-reference/t7/up1/notes.md` "Session 128 reads" (callers by command id; 0x12 passes an empty
     vector, so its branch = codes 4 / 5 only; 2 and 3 pass UI object +0xA8, unread; next: UserClub_TrackerHoldsPlayer 0x140EE9BB0 args
     for code 9, MLSetup_PlayerWage port status, the +0xA8 fill). (c) EditData +0x1674D94 in Calendar_TransferWindowStatus (readers, writers, init, save); static limit -> defer
     with capture requirements. Then rerun the IA2 scenarios (default and, separately, PES_IA2_RETRY=1) and fix the FINDINGS wording
     that mixed default and retry results.
  2. **Career settings coverage audit** (guide 18.12) in a fresh session: storage, default, values, save / load, readers / writers,
     simulation effect, port status, verification need, for every career / ML setting.
  3. **T7 local items** (T7 stays off and unpromoted): split done / static / local verification / runtime / blockers.
  4. I3b stays blocked on probe 103 V6 (VM 100.88.38.86 unreachable on 2026-12-14 again). Open (recorded, not routed): PS4 reference
     rebuild procedure (session-127 item 4 below).

- **Session 127 (2026-12-14; Tracks B, C, verification).** (1) **UP1** (5f924e0): UI_TransferOffer_PreCheck 0x140EE44E0 read (probable;
  code-10 sites checked in assembly) and ported as `offer_precheck` (src/game/ml/user_precheck.h, read-only, never called by the
  dispatcher): new offers 0xB / 0x13 / 0xC / 0xD and command 3 (codes 2, 3, 4, 5, 10, 12, 14, 15, 18); other commands, contracts on a new
  offer, exchange players, EditData +0x1795DBC != 0 fail closed. Team_SquadCountWithLoans 0x140EE2AA0 counts the user club's queued
  agreed deals: one shared `squad_count_with_loans` now under `squad_change_allowed` (CPU clubs unchanged). Criteria
  `docs/up1-offer-precheck-criteria-2026-12-14.md`; seeds up1s127. (2) **IA2b** (789bfe8): the script asks the pre-check before each
  command (the IA2a heuristic removed); scenarios loans / incoming_refuse / boundary / mixed; all exit 0, 0 violations; the full-squad
  break is gone (16 acceptances refused with code 3 in purchases). Inner cause of the deadline failures found (window status +0x1674D94).
  Gates s127up1 / s127up1off (789bfe8) SAME; merged 6283076; post-merge section 8. **Cross-platform coverage:** no ps4ref pair for the
  pre-check or its neighbours (session-126 attempt); callees short, read on Windows with assembly checks; Windows only.

- **Session 128 start (2026-12-14, same conversation as 127; Tracks B, C).** PostDeal_B's close scope read (0x140EF73D0: one slot only)
  and fixed on branch `postdeal-scope` (7c79b65; gates s128pd / s128pdoff SAME; merged cdfeb81; post-merge section 8). Test
  expectations changed on this evidence (E2 / A3 rival stays open; E4 b own proposal at 3; new E4 b2 and list-2 renewal test). Commands
  2 / 0x12 pre-check callers read (notes). **Cross-platform coverage:** Windows only (slot scope read directly at decompile line 233).

- **(Superseded by session 128 above) NEXT (session 127), in this order (user decisions 2026-12-14, section 6):**
  1. **UP1, the UI offer pre-check** (0x140EE44E0; start from `private-reference/t7/up1/notes.md` (structure, cases 0x14 / 1 / 3 read, next steps; full decompile there); older notes.md line 868: codes 2
     seller squad below 12, 3 squad above 40, 4 / 5 budgets, 7, 9, 10, 13 / 22, 14, 19, 23 ...): read in full (Windows + ps4ref), criteria,
     port as a UI eligibility function in src/game/ml (the dispatcher does not call it: never refuse inside the commands), decidable codes
     only, others fail closed. Also read what execution does with a full squad (IA2a found a purchase executed into a 40-player squad
     breaking `dup_player_12c_set_without_club`; the script now avoids it).
  2. **IA2b** (`docs/ia2-scripted-user-criteria-2026-12-14.md`): the script calls UP1 before each command; scenarios `loans` (with
     buy-outs), `incoming_refuse`, `boundary`, `mixed` (five seasons); log the inner issue of Unsupported commands (42 post-boundary
     list-1 re-offers "round deadline not computable" in IA2a: find the cause); gates; merge.
  3. Career settings coverage audit (guide 18.12; preferably a fresh session), then T7 local items. I3b stays blocked on probe 103 V6.
  4. Open (recorded, not routed): no from-scratch rebuild procedure for the PS4 reference databases (excluded from backup as
     "regenerable"; the user stopped the runbook task in the enrichment session; `private-reference/enrichment/curated/` holds a TSV
     dump of the hand-curated tables). Do not route tasks to the enrichment session without the user's direct request.

- **Session 126 (2026-12-14; Tracks B, C, verification).** Merged to master, each gated on an unchanged worktree and post-merge on the
  detached `gate125` worktree (all SAME vs c27f / c27foff, 149 / 149, 0 skipped, inputs unchanged; rows in `docs/verification-log.tsv`):
  (1) **I4** (6778b00; gates s126i4 at 9e518a5): user re-offer on incoming offers, seller-is-user club chance. (2) **I4b** (bab3f22;
  e6afa62): correction: the list-1 re-offer is a kind-2 round (SubmitReOffer v14 = 2; PS4 0x1277620 v26 = 2), delivered through
  RunDealStep's status-1 branch (agent list kind + 2), SendNegotiation's excluded test by stage; the CPU counter is the shared
  sub_140F289E0 builder with k = 1 (no seller branch): only agreement stops (I3b boundary). (3) **IA2a** (0657d70; abb3521): scripted
  user audit (`PES_AUDIT_USER=scripted`, fresh career, scenarios none / renewals / purchases / incoming_counter), status-transition
  invariant; found the squad-size gap. (4) **PS4 reference as standing resource** (a82e121): policy folded into CLAUDE.md /
  guide 18.13 steps 2, 7, 8; `rebuild_names.sh` step 6 runs `refresh.sh --no-export`. (5) Enrichment merges: enrich-ps4ref-v5 (9c29238),
  enrich-dashboard-v1 (0fafd5b, public ps4-eboot.json: user approval), enrichment tools (dae4bdc), dashboard-auto-r2 (8bcf8cf:
  registry schema 2, `gate_record.py`, build_data --check in handoff_check; user approval). Post-merge gates: s126pm (9c29238),
  s126pm2 (8bcf8cf), s126pm3 (0657d70). **Cross-platform coverage:** PS4 (ps4ref) settled the I4b round kind in one query; Windows
  authoritative for every ported step; IA2a test harness only.

- **(Superseded by session 127 above) NEXT (session 126), in this order (user instructions of 2026-12-13, session 125 prompt):**
  1. **I4 implementation up to the answer** (reads done: `private-reference/t7/i4/notes.md` reads 1-4): criteria first; ReOffer gains the
     list (SubmitReOffer works on any selected list < 3), answer_offer gains the seller-is-user t2 branch (sign -1, pending-record
     valuation, no fee-cap short-circuit). Refusal, counter, repeated counters, expiry, RNG, save / resume testable without I3b; an
     answer 3 must stop at the I3b boundary (explicit unsupported). Open read: the draft builder for a list-1 slot.
  2. **I3b execution: BLOCKED on probe 103 V6** (`private-reference/probe103/README103.md`, session 125). Static chain read
     (`private-reference/t7/i3b/notes.md`, FINDINGS "session 125"): execution needs the PlayerContract at status 3; whether the CPU
     answers it (AnswerGuard would accept with no draw, deal on B) conflicts with probe 101 (its own TCs unanswered). No code until V6.
     Execution, once settled, reuses path E's PostDeal_B / ExecuteDealList / execute_moves (ComAgent_PostDeal_B read).
  3. Integrated audit policies (accept / refuse / expire / counter) for the parts that do not need I3b; the settings coverage audit
     (guide 18.12); T7 integration requirements.
  4. Probe 103 (V1-V6) when the VM answers; do not retry repeatedly. Hindsight pending list when the server answers.

- **Session 125 (2026-12-13; Tracks B, verification).** (1) Clean rerun of the post-merge gate in an unchanged checkout: detached worktree
  `.claude/worktrees/gate125` at master 95fda66 (code = c6feb9e), own build-opt (PESRECOMP_PY set, install symlink), nothing edited
  during the run: s125clean / s125cleanoff vs c27f / c27foff every comparison SAME, ctest 148 / 148, 0 skipped, INPUTS UNCHANGED
  (594b3be6161ebf62); outputs `private-reference/remediation/gate125_s125clean{,off}.out`. The concurrent-edit uncertainty of session 124
  is closed. (2) I3b reads (no code; blocked, above). (3) I4 reads 3-4 (AnswerGuard complete, agrees with the port; SubmitReOffer
  list-agnostic). Seeds a7s125.tsv and four PS4 rows (OnRoundKind1 sub_1228870, RunDealStep sub_1228B70 guess, ProcessDeal sub_122A210).
  **Cross-platform coverage (session 125):** Windows: HandleMessage, OnMessage_Deal, OnRoundKind1, RunDealStep, ProcessDeal,
  EvaluateNegotiation return, 0x140F90710, 0x140F905E0, SendDueNegotiations, AnswerOffer returns, PostDeal_B, AnswerGuard, SubmitReOffer
  selection, user agent inbox. PS4 (ps4ref graph): ProcessDeal / OnRoundKind1 twins mapped (OnRoundKind1 read: same branches, no
  filter); RunDealStep guess; PostDeal twins candidates only. The blocker is runtime ordering, not resolvable from PS4 statics.

- **(Superseded by session 126 above) NEXT (session 125), in this order (user decisions 2026-12-13, section 6; C27f promoted, I3 merged):**
  1. **I3b**: the CPU agent's handling of an accepted incoming offer (ComAgent_RunDealStep kind-2 upsert of list 4, ProcessDeal /
     PostDeal with the user as seller, TransferManager execution: squad removal, buyer records, loans). Read first (Windows + ps4ref);
     criteria before code; keep the generator and T7 off by default.
  2. **I4** (counter-offers / later rounds on incoming offers): plan and reads 1-2 in `private-reference/t7/i4/notes.md` (t2's
     seller-is-user reference = the pending record's valuation or Transfer_OfferFee, all ported). Next reads: ComAgent_AnswerGuard
     0x140F2D830 seller branches, UserClubTracker_SubmitReOffer (PS4 0x1277620), sharing ml/user_answer's AnswerOffer.
  3. **Probe 103** (VM unreachable since 2026-12-13): staged files regenerated (Unregister stack k 14, V5 for I3's synchronous release,
     calendar note); run per `private-reference/probe103/README103.md` when 100.88.38.86 answers. Do not wait for it.
  4. Integrated audit coverage (IA2-IA5) and S1b closure; the settings coverage audit (guide 18.12).
  5. Hindsight: retry `private-reference/hindsight_pending.txt` when the server answers (HTTP 523 / 520 on 2026-12-13).

- **Session 124 (later; Tracks B and C). C27f PROMOTED (user approval), fc1b recorded, I3 merged.** Calendar merged as b08a34f; references
  c27f / c27foff (= s124cal / s124caloff, `c27f_refs.sha256`, read-only), fc1b (`fc1b_refs.sha256`); C27e / c27eoff / fc1 / fc1a kept
  read-only (checksums verified). Provenance `private-reference/remediation/REFERENCE_PROVENANCE.md` (C27f entry); FINDINGS "session 124"
  (isolation run, first divergence, the nine stops **probable**: Windows + PS4 static, not runtime). Post-merge s124pm / s124pmoff SAME,
  148 / 148, nothing skipped. fc1b: renewals 50 / 50, integrity 0 (fc1's below-11-players invariant gone), resume SAME. ps4ref-query
  merged (5f6b24c; `python3 src/tools/ps4ref.py`, the stable PS4 query interface in the main repo). I3 (criteria
  `docs/a7-path-i3-criteria-2026-12-13.md`): LABEL_32 = the TeamContract owner guard (assembly), PS4 twins sub_1226C50 / sub_122BE50;
  `release_contract` + `UserDeals::agent_posted` (list 4, save v29), tests I3-1..10; fresh with offers + per-step resume: 127 offers,
  unreferenced 0 everywhere; branch gates s124i3 / s124i3off SAME; merged c6feb9e; post-merge s124i3pm / s124i3pmoff SAME, fresh
  s124i3fc SAME vs fc1b. Incident: once during the C27f post-merge gate I edited and built the main tree; the build failed before any
  relink (gate binaries dated from the gate's own build, verified) and the tree was restored at once; the I3 work moved to worktree
  `.claude/worktrees/i3`. Rule kept: during a main-tree gate, work only in worktrees.
  **Cross-platform coverage (session 124, later):** Windows: sub_140F93210 LABEL_32 (assembly), TeamContract_HasPlayer 0x140F41B40,
  Negotiation_GetRound 0x140EE2100.. (0x140EE2310), PlayerEvent_GetPendingRecord 0x140EE2100, t2 sub_140F7D8A0. PS4 (ps4ref): handler
  sub_1226C50 and purge sub_122BE50 (identity / equivalence probable), five enrichment-review pairs registered.

- **Session 124 (2026-12-13; Tracks B and C). Calendar correction AWAITING USER APPROVAL (C27f); I3 read, criteria written, no code.**
  Calendar: branch rebased on master 06ff1c3 as `calendar-refill-r2` (b9b35e3; worktree `.claude/worktrees/cal`, local branch
  `calendar-refill`; the old remote `calendar-refill` is the pre-rebase copy, ignore). Save v28 (calendar after v27's deal queue), World
  11008; agent_queue / player_event_pick tests moved to the dated calendar. Attribution (proposal doc section 6): every gate difference
  comes from nine extra stops (types 0x15 / 0x16 on 25 May, 22 / 23 June 2022-2024; Calendar_EventsForDate's odd-year rule no longer
  frozen at 2021) and the per-stop draws they add; isolation run s124diag (the year rule applied in all years) = C27e except the
  `calendar` hash. Gates s124cal / s124caloff vs c27e / c27eoff: ctest 148 / 148, first divergence step 233 (2022-05-26) in all four runs,
  no integrity counter turns non-zero; `pesemu_relocated` skipped in the gate (worktree lacked the install path), then run alone on the
  same build with a git-excluded symlink: passed. CR-2 added to creation_constructed_test (365 / 365 rows). Fresh 5 seasons: renewals 50 /
  50, integrity 0; `PES_AUDIT_RESUME=all` (new: round trip every step) 1,077 round trips, STEPS / STATE SAME. Proposal sections 7-8:
  promote C27f (refs s124cal / s124caloff, hashes `private-reference/remediation/s124cal_refs.sha256`) and re-record fc1, **pending
  approval**. The new stops are probable (static; no even-year May / June capture: VM queue item).
  I3: `docs/a7-path-i3-criteria-2026-12-13.md`, notes `private-reference/t7/i3/notes.md`. ComAgent list 4 (*(agent+0x128)+0x60) holds
  every posted negotiation; purge sub_140F960E0 by contract id; the 0x10C0014 handler sub_140F93210 closes same-group negotiations
  (the transfer's PlayerContract) on the TeamContract's unregistration. Remaining before code: LABEL_32 assembly check, synchronous
  dispatch (probe 103), PS4 handler twins. VM 100.88.38.86 unreachable all session (probe 103 not staged).
  **Cross-platform coverage (session 124):** Windows: PostDealMessage, list-4 push / purge / upsert, the 0x10C0014 and 0x10C000E
  handlers, EvaluateNegotiation (collection), sub_140F93DA0, sub_140F918A0, sub_140F779B0, sub_140F01FA0, list-4 accessor scan (15,732
  functions); calendar table 0x14298A9E0 rows. PS4 (ref.py): ContractStation_Unregister = sub_1251FB0 (unique 0x10C0014 immediate, 14
  callers both), PostDealMessage = sub_12254B0 (list 4 at +0x80, agrees); purge / handler twins not mapped.

- **Session 123 (2026-12-13; Tracks B and C).** FC1 (fresh-career integrated audit; `docs/integrated-audit-criteria-2026-12-12.md` 3):
  harness merged 65a9d26, references `fc1` (`audit5f_fc1.*`, `state5f_fc1.tsv`), deterministic resume (16 round trips SAME), integrity
  0; found the calendar gap (no renewals in a constructed career). Transfer_OfferFee unified (`ml::transfer_offer_fee`). I2b merged
  (7c52d3d): `ml/agent_queue` (one queue `World::agents.deal_queue`, save v27; one flush shared by run_day's opt-in scheduler and T7's
  run_agents_day), the generator (`event_offer_date` = OnMatured, `build_event_offer`, `PlayerEventHooks::on_matured`,
  `MlOptions::player_event_offers`, audit `PES_AUDIT_OFFERS=1`), Offer_Check's user branch shared (`user_offer_check_refuses`),
  Negotiation_SameSubject corrected (identity contracts; six tracker tests rewritten to the read rule). Verification: queued 27 = posted
  27 (T7 off), 25 = 25 (T7 on, 8 of them by T7's flush), up to 10 simultaneous list-1 slots, save / resume with offers SAME. Calendar
  correction on its branch (item 1 above). Infra: disk 4.9 -> 19 GB free (six merged clean worktrees removed, build-a7s2), brew
  clean (`brew missing` empty; all project tools present). Decisions of 2026-12-13 recorded (section 6).
  **Cross-platform coverage (session 123):** Windows read: DailyClubPass, FlushDeals, the queue push, ContractGroups_FindOrAdd,
  BuildContractOffer, Offer_Check's user branch, PostDealMessage, OnMatured, RollHelper, TrackerHoldsPlayer, Negotiation_SameSubject,
  Calendar_DayHasEvent / FromMonthDay / ToDayIndex / FromYearDay / InCurrentSeason / FillEventSlots / PruneDaySlots / EventsForDate,
  the day-word advance sub_1413069C0, the refill callers, the setup flag's 17 sites. PS4 mapped by data (Date_MonthTable 0x339DE00,
  event table 0x33ACB80) and xrefs: ToDayIndex sub_1AD15C0, DayHasEvent sub_1B6A6F0 (dated, agrees), EventsForDate sub_1B6A2A0, table
  copy sub_1B6A160, FillEventSlots sub_17EAEA0 and prune sub_17EA420 (agree), DayStep_Outer sub_17FAC60 (agrees), next-dated-slot
  query sub_1B6B200; DayDriver sub_17D5BC0 identity guess. I2b's queue functions Windows only (short, unambiguous; FINDINGS states it).

- **(DONE session 123) NEXT (session 123): path I stage I2b, the generator** (criteria `docs/a7-path-i-criteria-2026-12-12.md` section 6 / I2b: OnMatured,
  the fee builder, the flag on success, the drop, the agent queue, FlushDeals); write I2b criteria first. I2a merged (62276eb + 8eac4fe):
  the pick runs in the integrated audit only on decidable caps (dump Worlds: user-squad hits keep the pre-I2a behaviour, reported).
  Open from I2a: criteria 7.3 items 2 / 3 blocked on probe 103 (VM, proposal below); unify the two Transfer_OfferFee copies; the
  constructed-career integrated-audit proposal (user decision).

- **(DONE session 122, merged) NEXT (session 123): path I stage I2a, the club pick and the valuation** (criteria `docs/a7-path-i-criteria-2026-12-12.md` 7.2 /
  7.3; new branch from master 8ad73dc). PS4 PickClubs 0x1242C30 and valuation 0x1243F10 already read and identical (notes "Session 122";
  FINDINGS "session 122"): implement PendingEvent's five clubs + value (save v26), Roll's hit order, PickClubs / Candidates / Finish, the
  manager's two per-step lists, the valuation (its draw gate and the tracker-slot early exit), then verify on probe 46 / 47 as 7.3 says.
  The fee cap now comes from the entries (constructed careers); dump-loaded fixtures keep nullopt (entries unknown): the probe 46 / 47
  checks need the record value from the log or a seeded entry, stated as such. Then I2b.
  **State (session 122, later):** branch `a7-i2a` (6a64af4, worktree `.claude/worktrees/agent-a1a757b7191ccff56`, build dir
  `build-i2a`) holds the pure functions from a pes-porter (brief `private-reference/t7/a7/s122_porter_brief.md`): `ml/player_event_pick`
  (pick_candidates, pick_clubs, finish_pick, the manager lists, event_valuation, event_valid), the type-table row fields +0x10 / +0x14 /
  +0x18 / +0x1E, `renewal_player_class_term` exported; `player_event_pick_test` (synthetic) and 20 related tests pass, full build ok.
  Later (4b0fc4b on `a7-i2a`): PendingEvent's five clubs + value (save v26) and the Roll hit order wired to the pick through
  `PlayerEventHooks::pick` (MlOptions::player_event_step only; an undecidable fee cap or candidate list keeps the hit without a pick,
  reported); 20 / 20 focused tests pass; gates s122i2a / s122i2aoff on the worktree's build-i2a (flags matched to build-opt: -O2 -g, no
  NDEBUG) running at handoff time; then the integrated audit vs ia1 (differences expected where a non-squad state-3 player hits: new
  references, not promoted). Remaining: FINDINGS / seeds / ports for I2a, merge after clean gates.
  **Criteria 7.3 items 2 / 3 blocked (needs a VM probe, proposal):** the probe 46 / 47 logs hold no pending-record bytes (only club0 via
  the EditData interest message) and the dump Worlds' fee cap is undecidable for user-squad players, so candidate membership cannot be
  checked without inventing the value. Proposed probe 103 (VM, user plays a few days of an existing ML save in a window): cdb break after
  PlayerEvent_PickClubs returns inside PlayerEvent_Roll (0x140F62770; the call site to 0x140F66610), dump the 44-byte record (ref, five
  clubs, type, days, date, value +0x24, matured) and the generator words before and after the pick; also dump the user tracker's +0x68
  entry vector (station ids, payload +0 / +8 / +0x10) once at start. Then: replay each hit's candidate list and draws exactly (RNG state
  known), and the fee cap from the entries. Deferred: needs the user at the VM. Porter notes to carry: the validity test keeps a hit when v < o (session 121 note was
  inverted; corrected); a second Transfer_OfferFee copy (`transfer_offer_fee` in player_event_pick.cpp vs `Pass::fee` in
  scout/club_pass.cpp: unify); list-1 slot TeamContract mode 4 read as mode 1 (sub_140EE3CE0 unread); pass C with no league compares
  against 0xFFFFFFFF (guess); plan flags via plan_flags_of (differs from FUN_140F5D270 only when the player is in the candidate's squad);
  object 71 and the tracker slot byte +12 unported (explicit).
  Pending proposal (needs the user): an integrated-audit step on a constructed career (the gates and audits start from dumps, so the
  I2a-0 paths run only in dedicated tests).

- **Session 122 (2026-12-12/13, overnight): I2a-0 done and merged (master 8ad73dc; Tracks B and C).** Reads (FINDINGS "session 122",
  notes "Session 122"): weak handles (Unregister kills every reference), the held-contract object's three vectors, the setup pass at
  creation (PS4 0x1285A20 identical), the 0x10C0015 / 16 / 17 handlers, DailyActivate's apply step (replaces the shortcut), the renewal
  walk over the live entries and the creator's entry value. Port: `ml/user_entries` (setup pass in construct_world after the record
  fields), `ml/user_tracker` (references, handlers, apply step), renewal walk / creator / execution, `offer_fee_cap` from the entry, save
  v25; dump-loaded Worlds: entries unknown, new paths skipped (fee cap unsupported as before). Runtime: probe 98's station ids 0..4, 8, 9
  equal the setup pass exactly (player, end, wage, offer value). Tests: `user_entries` (new), user_* ok. Gates s122a / s122aoff vs c27e /
  c27eoff all SAME (145/145), integrated s122ia vs ia1 SAME; post-merge s122pm / s122pmoff: see section 8. No baseline change.
  Incident: the data volume was full (548 MB); freed ~7 GB of regenerable output (IDA unpacked leftovers, wt/s105 build, Homebrew
  cache); `brew cleanup` autoremoved coreutils (timeout), reinstalled; other autoremoved formulae unknown (tell the user).
  **Cross-platform coverage (session 122):** Windows setup pass, handlers, apply step, walk, creator read; PS4 setup pass 0x1285A20 read
  (identical), top-up 0x12955B0 and FindEntry 0x127A390 mapped; PickClubs 0x1242C30 and valuation 0x1243F10 read (identical; OfferFee
  argument (type | 0x10) == 20 equals row byte +0x1E). Apply step Windows only (twin not reached via FindEntry callers; plain date
  compares).

- **(DONE session 122) NEXT (session 122): path I stage I2a-0, the user squad's entry contracts** (criteria `docs/a7-path-i-criteria-2026-12-12.md`
  section 7.1; new branch from master). Finish the reads first (notes `t7/a7/notes.md` "Session 121", last bullet "I2a-0 read plan"):
  every push-back to the tracker entry vector (0x140F0F340 from the setup pass 0x140F0A230 (read), the top-up sub_140F087B0 (read; its
  caller sub_140AF22F0 is reached through a vtable: find when it runs) and ContractOption_LoadFromSave; 0x140F0F3F0 from 0x140EFAB50
  (0x10C0016, deal executed: does the renewal / moved PlayerContract become the entry?), 0x140EFB430, OnUserMove 0x140EFC120 (join: add
  or replace, old status 7), sub_140F067D0, sub_140F17B90) and every erase (leaves, loan returns). Then port: per user-squad (and
  loaned-out) player the entry PlayerContract's offer value in `UserDeals` (save v25), written at setup, top-up, renewal execution, joins;
  unknown for dump-loaded Worlds (readers report an unsupported boundary); `offer_fee_cap` reads it. Then **I2a** (section 7.2 / 7.3):
  PendingEvent with five clubs and the value, Roll's hit order, PickClubs / Candidates / Finish, the manager's two per-step lists, the
  valuation; verification on probe 46 (11 hits: logged clubs in the port's candidate list, value = cap) and probe 47; then I2b (OnMatured,
  fee builder, flag on success, drop, agent queue, FlushDeals). Baseline C27e / c27eoff; T7 off; save v24. Gates unaffected.

- **User directive 2026-12-12 (end of session 121; accepted session 121 research and the I2a criteria), binding for I2a-0 / I2a:**
  1. I2a-0: establish the ownership, identity and lifecycle of the tracker-entry PlayerContracts before choosing the representation.
     Decide whether entries are independent contracts or references to registered station contracts; no duplicated authoritative state.
     Evidence so far: the entry vector holds handles to PlayerContract objects and the join (0x140EFC120) replaces the entry with the
     moved (registered) contract, old one status 7, so prefer a reference (station id) where registered; whether setup / top-up entries
     are ever registered decides if an own value is needed. Read every creation, renewal, transfer, departure, loan and loan-return
     writer first; PS4 twins proactively; verify initialisation for bit 30 set and clear including the constructor default. Tests:
     repeated renewals, permanent transfers, loans, loan returns, departures, deterministic save / resume; check stale entries, orphaned
     contracts, duplicate ownership, wrong fee caps. Keep explicit unsupported reporting for dump-loaded Worlds with unknown values.
  2. Expected regression impact: the gates start from a created career, so the setup pass creates entries for the whole squad and
     `UserDeals` (hashed when non-empty) will likely change the gate hashes from day 1. Plan for it: document the exact differences and
     request baseline approval; never exclude the state from the hash to avoid it. C27e / c27eoff and the IA1 references stay as they are.
  3. I2a: follow criteria section 7. Read the PS4 PickClubs (0x1242C30) and valuation (0x1243F10) bodies before implementing and
     corroborate branches, constants, pass order and RNG consumption (the PS4 PickClubs is the best independent check of the draw count,
     probe 46 being unreplayable). Exact candidate filtering, iteration order, dedup, sort, shuffle and draw counts. Object 71 and the
     tracker validity byte +12 stay explicit unresolved conditions. Probe 46 / 47 candidate membership is partial behavioural
     verification, not exact replay.
  4. Then I2b, I3, I4 under the established workflow; all A7 and S1b closure requirements stay. Exhaust captures and both executables
     before asking for VM interaction. Clean pre- and post-merge gates, docs, dashboard, verified backups.

- **Session 121 (2026-12-12): I2a reads, criteria, no code (Track B).** Read (FINDINGS "session 121", notes "Session 121"): Roll's hit
  order (record value +0x24 = UserOffer_FeeCap before the param draw; picked clubs appended to the manager's excluded list; drop on no club
  or failed validity); PickClubs' four passes (Below(100) < 20 per passing candidate, need check per slot, Below(|C|) fill), Finish (sort
  by team index, unique, shuffle above the count, copy at most five), Candidates (all-clubs and excluded lists, plan flags, tier
  tolerance, bigger club, fee limit vs the valuation), the validity test, the valuation's draw gate and trait-13 factor, the type table's
  remaining fields (row club counts 1..5: FINDINGS 2026-11-14 corrected). Gap: the fee cap of a user-squad player = his tracker-entry
  contract's offer value, not held -> stage I2a-0. Commit 18e9a5a; rebuild_names 1,750 cited, 0 gaps.
  **Cross-platform coverage (session 121):** PS4 twins mapped through the FeeCap twin's callers: Roll 0x12425F0 (read in full, same hit
  order), PickClubs 0x1242C30, validity 0x1243A30, valuation 0x1243F10, draw gate 0x1244230 (call structure only; bodies not compared).
  Windows primary for the rest (decompiles unambiguous; plan tier offset from the asm).

- **(DONE end of session 120: s121m / s121moff on master a3dedf5 all SAME, 144/144, 0 skipped, inputs unchanged; section 8) Former first item of session 121: clean gates on master 7d51274** (`gates.sh s121m` vs c27e and `gates.sh s121moff ... c27eoff`, one
  after another; every comparison SAME, ctest all pass, 0 skipped, "INPUTS UNCHANGED"; no seed / FINDINGS edits while they run). This
  replaces session 120's c27eoff result (143/144 on a stale names db) and the skipped post-merge run (section 6, end of session 120).
- **(Superseded by "NEXT (session 122)": I2a-0 found first) NEXT (session 121): path I stage I2a, the club pick and the valuation** (criteria `docs/a7-path-i-criteria-2026-12-12.md` section
  6; write I2a acceptance criteria there before code, new branch from master). Order: map the PS4 twins of PickClubs 0x140F66610,
  PickClubs_Candidates 0x140F635B0, PickClubs_Finish 0x140F66D30 and the valuation sub_140F646B0 early (the candidate list is complex);
  read the valuation helpers (0x1415394A0, 0x140F65E70, 0x141540B00, 0x141536DC0, sub_140F46460(71), the record value +0x24 and its
  writer) and the three pick functions (IDA caches `t7/a7/ida/s120/{win,txt}` hold the pick functions; s119 caches hold the valuation
  and helpers); port PickClubs into `roll_player_events` (replacing the `valid_hit` default with the port's rule and filling
  `PendingEvent::club0..`), verify against probe 46 / 47 records (club0 on 945 record-days) and probe 45 / 46 draw logs (the pick's
  draws are not logged: expect the chained draw counts to move, explain them). Then I2b: OnMatured (read, session 120), the fee builder
  sub_140F2A2B0, the flag on success only (port correction), the drop, the agent queue and FlushDeals into `post_incoming_offer`.
  Verification: focused tests, gates (unaffected: no player-event step there), the integrated audit vs `ia1` (differences expected and
  explained; record new references, never promoted). Baseline C27e / c27eoff; T7 off; save v24. Notes `t7/a7/notes.md` "Session 120".
  Remaining items of the session 120 directive: integrated audit steps IA2-IA5 (`docs/integrated-audit-criteria-2026-12-12.md`
  section 2), I3, I4, the A7 closure list (directive item 4 below).

- **Session 120 (2026-12-12): coverage matrix, integrated audit IA1, I2 reads (Track B reads, Track C code; merged without promotion).**
  (1) `docs/verification-coverage-matrix-2026-12-12.md`: the gates exercise no player events (pending list not in World, manager lists
  need ratings, turning it on shifts the stream), no T7 agents, no user command (paths E, U, L, I are dedicated-test-only); section 6
  lists what a comprehensive integrated audit needs (IA1-IA5). (2) IA1 on branch `s1b-integrated-audit`: `World::player_events`
  (save v24, state component `player_events` only when non-empty), `MlOptions::player_event_step` (block 9 on the World's vector,
  World-derived in-scope rule, manager lists 8 / 9 / 13 from `manager_input`, unported hooks reported), audit policy
  `PES_AUDIT_USER=integrated`, runner `private-reference/remediation/integrated.sh`; first references `ia1` (5 seasons, exit 0; 328
  posts: types 8 1, 9 7, 16 90, 18 183, 19 47; 5 unsupported classes). Tests: `player_event` IA1-3 (12 / 12 steps equal to the hook
  path), `world_save_unit` IA1-2. (3) Reads (FINDINGS "session 120", notes "Session 120"): OnMatured = the loan end date (one
  Below(100) < 70; asm: NextContractWindowEnd(today - 1)); the generator flags a record only after both Offer_Checks pass (the port
  flags on the hit); PickClubs is an I2 prerequisite (buyer, own draws, calls the valuation).
  **Cross-platform coverage (session 120):** Windows only (decompile and asm unambiguous for OnMatured and the generator); PS4 twins
  not mapped yet, deferred to the start of I2a where the candidate list is complex.

- **(Session 120: items 1 done, 2 started with IA1; 3-5 continue in section 1 "NEXT (session 121)") NEXT (session 120), user directive 2026-12-12 (after accepting and closing I1), in this order:**
  1. **Verification coverage investigation (before substantial I2 work; documentation, not an audit rewrite).** Establish why the
     five-season audits supply no player-event hooks (`MlOptions::player_events` null in `tests/game/ml_audit_test.cpp`; only
     `ml_day_replay_test` / `player_event_test` set them); which implemented player-event behaviours are therefore excluded; which other
     implemented ML systems are excluded, disabled or bypassed in the audits (start from every `MlOptions` flag and hook in
     `ml/ml_day.h`: agent_transfers (T7), scout_day, player_events, alt_random, present / on_block overrides, user commands never issued
     by the idle user, path U / L / I, CPU-CPU flush shortcuts); which dedicated tests and original-game captures verify each. Write
     `docs/verification-coverage-matrix-<date>.md` distinguishing regression (gates), dedicated tests, original-game behavioural
     verification and unverified. State what a comprehensive integrated five-season audit needs. Comprehensive integrated simulation
     verification is a **mandatory S1b closure requirement** (section 4), not an A7 residual.
  2. **Additional integrated audit configuration** (complements, never replaces, gates.sh): player events, incoming negotiations and the
     other systems the matrix finds missing; its own references, no promotion of C27e / c27eoff, T7 off, no baseline change without approval.
  3. **Path I I2, I3, I4** (next bullet). I2 dedicated tests must cover: player-event maturation, eligibility and valuation, exact RNG
     consumption, offer registration, failed Offer_Checks, record cleanup, deterministic save / resume. Both binaries proactively. Fresh
     sessions where appropriate; no routine approvals.
  4. **Mandatory A7 closure items (A7 is not complete when I4 is):** incoming PlayerContract release and ownership lifecycle; manager
     messages 82 / 83; CloseSlot side effects; path L limitations; response ordering; the two fee fields; every remaining unsupported
     branch, provisional assumption and incomplete negotiation pathway; end-to-end verification of incoming and outgoing negotiations.
  5. Working rules: exhaust captures, automated instrumentation and cross-platform static evidence before manual VM interaction; consolidate
     runtime questions into as few manual probes as practical; usual gates, evidence standards, docs, naming, dashboard, verified backups.
     Stop for material architecture, contradictory evidence, unexplained regressions, baseline promotion.

- **(Superseded by "NEXT (session 121)": I2 split into I2a / I2b) NEXT (session 120): path I stage I2, generation** (criteria `docs/a7-path-i-criteria-2026-12-12.md` section 2; add I2 acceptance
  criteria there before code, on a new branch from master). Read and port, Windows and PS4: PlayerEvent_OnMatured 0x140F63EE0 (252 lines),
  the valuation PlayerEvent_OfferValue 0x140F646B0 (read; draws one Below(10000) in one branch) and its helpers 0x1415394A0,
  0x140F65E70, 0x141540B00, 0x141536DC0, 0x140F62520 -> 0x140F665A0 -> 0x140F62540, sub_140EEBDC0 (UserOffer_FeeCap), sub_140F16C40,
  sub_140F46460(71), sub_140F64690; the fee builder sub_140F2A2B0 with a value (85 lines; compare club_pass `fee`); the drop path
  sub_140EE8300; ComAgent_BuildContractOffer's draw on this path; ComAgent_FlushDeals feeding `post_incoming_offer`. Hook it into the
  port's player-event step (`roll_player_events` maturity: today a hit only flags the record; the game posts the offer and sets byte
  +40 only when both Offer_Checks pass, else drops the record). The audits supply no player-event hooks, so gates stay unaffected; wiring
  player events into the audit is a separate baseline decision (not requested). Then I3 (the CPU's handling of an accepted offer:
  RunDealStep / ProcessDeal / execution with the user as seller) and I4 (counter-offers, AcceptChance's seller-is-user t2). Baseline
  C27e / c27eoff; T7 off; save v23 (I1 added no state). Notes `private-reference/t7/a7/notes.md` "Session 119".

- **Session 119 (2026-12-12): path I reads and stage I1 (Track B reads, Track C code; merged without promotion).** Branch `a7-path-i`
  d4708ad merged into master at 967dd95 (tree identical). Reads (notes "Session 119", FINDINGS "session 119"): the generator of CPU
  offers for user players is PlayerEvent_DailyStep_ML's maturity branch (value 0x140F646B0 = one of the eight deferred functions; the
  two PostSingleDeal callers are Become-a-Legend only); FlushDeals posts round {1, today, deadline}; UserClub_RouteNegotiation
  0x140FAB0D0 sends kind-1 TeamContracts to list 1; AddNegotiation inserts only TeamContracts there (message 46; port corrected);
  Offer_Check's user branch; AnswerNegotiation / CommitAnswer for list 1 (seller credit at the answer); refusal = UI CloseSlot(list,
  slot). Probe 101's existing dumps: 11 incoming offers, status 1, due 31/8/2022, unanswered by the CPU on and after the due date, lapsing
  on 1/9. Port: `ml/user_incoming` post_incoming_offer, command 2 (kCmdAcceptOffer; the CPU's handling unsupported ->
  first_unsupported), commit_answer seller branch. Tests `user_incoming` (new, A1-A7), `user_tracker_unit` (list-1 fixtures moved to
  TeamContracts). Gates pre-merge s119i / s119ioff and post-merge s119ipm / s119ipmoff (section 8). Public progress updated.
  **Cross-platform coverage (session 119):** Windows primary (clear decompiles, Windows capture); PS4 receiver 0x132FE50 / 0x132FE90
  mapped (message immediates, shape) and routing read identical; AddNegotiation twin 0x1286E50 by call position. Valuation / player-event
  step PS4 pass deferred to I2.

- **(Done in session 119: reads and stage I1) Former NEXT (session 119): path I.**
  Original text: **path I** (offers for the user's players; the eight seller-is-user functions deferred from U2a; criteria doc
  first, on a new branch from master). Baseline C27e / c27eoff; T7 off; save v23. Reuse the shared negotiation architecture
  (tracker, station, answers, finance, execution); both binaries proactively. **C27e promoted** (user approval 2026-12-12, session
  118): the renewal prune correction merged at 4d39f1c; post-merge gates s119pm / s119pmoff all SAME, ctest 143/143, 0 skipped.

- **(Done in session 118: correction branch and proposal) Former NEXT (session 119): renewal option prune correction, then path I.** Start from master c4b2ab6. On a new branch (user
  authorisation 2026-12-12, end of session 117): renewal PlayerContracts lose every option at the submit (probe 102: four renewals on
  1/1/2023, 0 options each; the game's SubmitDraft prune 0x140F07DB0 also runs for the creator's draft; `shortcut:` comment in
  user_renewal.cpp near line 265). Implement through the shared `prune_draft_options`, run one gate set at a time vs C27d / c27doff,
  explain every difference with its earliest divergence (options feed the renewal chances, so outcomes and RNG may shift), write a
  promotion proposal; no merge or promotion without approval. Then path I (offers for the user's players; the eight seller-is-user
  functions deferred from U2a) in a fresh session. Baseline C27d / c27doff; T7 off; save v23.

- **Session 118 (2026-12-12): path L implemented (Track B reads, Track C code; merged without promotion).** Branch `a7-path-l`
  64800c4 merged into master at c4b2ab6. Reads (notes "Session 118", FINDINGS "session 118"): PostDeal_B's held set (the loan
  BuyOutOptions' PlayerContracts: status 4 with Date_Invalid) and ContractStation_PostDeal_C erasing them from the posted deal (pure loan
  move); the exercise's list-0 slot {new TC, held PC}; the negotiation's +24 contract read by ComAgent_AnswerGuard (answer 3, no draw);
  SdComponent_PostDeal_A in full; the pending reservation kept after ExecuteDeal_B (probe 102 dumps); ContractExpiry_PostMove (held PC
  status 7); RunDueDeals' order (mode 2, 0, 1). Port: buy-out terms on loan commands (enable / value / wage), the prune at the draft,
  `BuyOut::held` (save v23), command 3's loan form, command 0x12 `run_exercise`, `execute_buyout` (player_moves.cpp), the mode-1 queue
  `UserDeals::queued_b`, the expiry status 7. Tests: new `user_loan_unit` (A3, A4, A5, expiry), `user_offer` (A1, A2). Gates pre-merge
  s118l / s118loff and post-merge s118pm / s118pmoff: all SAME, ctest 143/143, 0 skipped. Criteria section 4 lists deviations.
  **Cross-platform coverage (session 118):** Windows only (decompiles unambiguous, probe 102 corroborates the outcomes); no PS4 pass
  for PostDeal_A/B/C, ContractExpiry_PostMove or the guard. No difference.

- **(Done in session 118) NEXT (session 118): implement path L on branch `a7-path-l`** from `docs/a7-path-l-criteria-2026-12-12.md` (section 2 port
  changes, section 3 acceptance A1-A6). Short reads first, during implementation: SdComponent_PostDeal_B's kind-6 held-contract set
  (the invalid date), the exercise deal's tracker registration (sub_140F0F790) and the seller agent's answer to it, loan expiry
  (ContractExpiry_PostMove 0x140FCFAF0, the loan TeamContract's unregistration, the port's `return_due_loans`). Reuse `execute_moves`,
  `activation_date`, `commit_answer`, the answer code; ExecuteDeal_B as a new shared function next to `execute_moves`. Separately
  (needs user approval before merging): the renewal option prune correction (probe 102 confirmed) with a baseline promotion proposal.
  Then path I. Baseline C27d / c27doff; T7 off; save v22.

- **Session 117 (2026-12-12): path L reads and probe 102 (Track B reads and runtime; no production code change).** Branch `a7-path-l`
  (criteria, seeds a7s117 + three rows raised to probable, FINDINGS "session 117"). Reads: the UI writer of option byte +2
  (UI_OfferEditor_CommitOptions 0x140B9DA20), ExerciseBuyOut 0x140EFDCA0, PostDeal_A 0x140EF6FE0, ExecuteDeal_B 0x140F14770 (the
  buy-out conversion), Mode0's TC-only loan move; correction: the re-offer builder clears byte +2 in one case. Probe 102 (VM, one run;
  scripts and log `private-reference/probe102/`, saves restored and MD5-verified, probe saves in save-backup-post-probe102, task
  deleted): ticked loan registers TC + held PC; accepted and executed 31/8 as a pure loan; exercise sets byte +0x10 itself, accepted,
  converted the same day (player record matches); 1/1/2023 renewal contracts hold no option after the submit (port keeps them).
  **Cross-platform coverage (session 117):** Windows first; PS4 BuyOutOption ctor / vtable / setter slot mapped; PS4 call scan
  inconclusive, answered by probe 102. No difference.

- **(Done in session 117: reads and probe) NEXT (session 117): path L (the user club's loans), then path I.** Start from master 2120c57 (U2e merged). Criteria doc first, on a
  new branch. Baseline C27d / c27doff; T7 off; save v22. Starting points: the "Path L" bullet below, plus session 116's loan reading:
  the offer builder's BuyOutOption is created with status byte +2 = 0, so SubmitDraft's prune (0x140F07DB0) removes it unless the UI
  enables it, and erases its held PlayerContract from the draft (candidate explanation of probe 100's one id per loan; static). Read
  where the loan screen sets byte +2 (UI near 0x140B9E680, the draft editor), then drop the U2e shortcut in `prune_draft_options`
  (BuyOutOption kept). Probe 100's loan TCs: check their option vectors if a dump with heap contracts exists, else a short probe.
  Path L scope (user decision 2026-12-12, end of session 116): buy-out option construction, UI enablement, submit cleanup,
  registration, execution, expiry and exercise (UserClub_ExerciseBuyOutOption 0x140EFDCA0). Reuse the station, tracker, option prune,
  negotiation, finance and execution code; no second implementation of shared rules. Both binaries throughout. Directives: section 6
  (end of session 116).

- **Session 116 (2026-12-12): U2e read and implemented (Track B reads, Track C code; merged without promotion).** Branch `a7-path-u2e`
  d926660 merged into master at 2120c57. Reads: both submits run UserClubTracker_PruneDraftOptions 0x140F07DB0 (PS4 0x1273F70) on the
  draft before registration: a never-registered option is removed when its status byte +2 is 0 (set only by the UI or copied), a bonus
  value is 0, a ResellOption's byte +0xC is 0, a BuyOutOption's value is 0 (its held contract erased too), or kind 4; capacity kept
  (probe 101). The counter's wage draw 0x140F31280 (PS4 0x121C440 read, identical; constants from PS4, Windows .rdata encrypted on
  disk) adds the lowest-chance bonus option (value max(5, trunc(wage x 0.002 / 0.003 / 0.004 / 0.004)), payload byte +12 = fixed) when
  absent and draws (lo, hi); present -> (lo2, hi2). Port: `prune_draft_options` (user_offer, both submits; BuyOutOption kept:
  shortcut), `Contract::option_fixed` (save v22, state component `user_option_fixed` only when set), `build_counter` bonus add via the
  shared `renewal_option_chance` (extracted from `create_renewal`), `option_term` fixed refusal. Transfer offers' club chance lost the
  resell term (the game prunes the default ResellOption). Static discrepancy candidate kept unported: renewal options would all be
  pruned in the game (would change C27d idle state; needs a capture and approval). Directive items 5-7 documented only; "End
  negotiations" command deferred (CloseSlot side effects unread). Test `user_answer` U2e block; ResellOption expectations updated in
  `user_offer` and the U2d re-offer test. Criteria `docs/a7-path-u2e-criteria-2026-12-12.md`; seeds a7s116 (+ PS4 rows, ports a7u2e);
  rebuild_names 1,720 cited / 0 gaps. Gates s116u2e / s116u2eoff: all SAME, ctest 142 / 142, 0 skipped. Public progress updated.
  **Cross-platform coverage (session 116):** Windows first (submits, prune, option helpers clear); PS4 0x121C440 read in full (needed
  for the constants), 0x1273F70 mapped from 0x1277620's call order (structure checked); chance twins by call position. No difference.

- **(Done in session 116) NEXT (session 116): U2e, option presence (probe 101 discrepancy), then path L, then path I.** Start from master (bc66250 + handoff
  commits); branch `s115-probe101` (043d182: probe 101 re-offer replay test only, not merged, no gate run) can be merged with U2e or
  first. Criteria doc first, on a new branch. Evidence (notes "Session 115"): the game's submitted contracts hold only the options the
  user gave a value (first-offer PC: option vector capacity 4, size 0; TC: capacity 1, size 0, no ResellOption; re-offer PC: one
  AppearanceBonus of 40, vt 0x1427F7A18 from 0x140F784B0). The port's U1 draft holds all four bonus options at value 0
  (`user_offer.cpp` pc.options) and `user_answer.cpp`'s wage-counter shortcut rests on that: with no options the game's flag != 0
  branch of sub_140F31280 adds the lowest-chance bonus option (unported). Reads: where the value-0 options are dropped (SubmitDraft
  0x140F0B060 shows no erase; candidate UI draft editor near 0x140B9E680 / 0x140B9EABF), the ResellOption's absence vs the port's
  `resell`, sub_140F31280's add path; then model option presence (save version bump), keep chances unchanged (absent = value 0 in
  every term read so far), implement the add. Map PS4 twins early. Baseline C27d / c27doff; T7 off. Scope and directives: section 6
  "end of session 115" (approved: U2e first, items 1-8, then path L and path I).

- **Session 115 (2026-12-12): gate-runner fix and probe 101 (Track B runtime; no production code change).** (1) gates.sh runs
  seed_db + classify_relocated on the gated tree before ctest (exit 3 on failure; block and failure path tested; no full gate run).
  (2) Probe 101 on the VM (scripts `private-reference/probe101/`, log and four EditData dumps in `probe101/out/`; saves restored, MD5
  verified; task deleted). One run, Davies, three reloads: day-step answers on 31/8 PC 3 / TC counter 368,932 (Below(11) = 5, = probe
  100); the UI "renegotiate" = SubmitReOffer, answered inside the submit TC then PC (draws 26 / 67, both 3); the accept = UI
  0x140CC30D0 -> AnswerNegotiation x2 on the re-offer ids; a refusal (TC 2); "End negotiations" = CloseSlot(list 0, 0, flag 0) straight
  from the UI (ret 0x140CC3543); window-end expiry closes every slot on 1/9. No second counter was produced (two re-offers accepted at
  once). Option-presence discrepancy found (NEXT above). Test `user_answer`: probe 101 block (port chances 81 / 100 admit both yes
  answers with the game's exact two draws from the logged state); branch `s115-probe101`. User: the counter screen offers renegotiate,
  accept and end negotiations; there is no way to revise an offer before the club answers.
  **Cross-platform coverage (session 115):** runtime only (Windows authority); no static PS4 mapping (runtime question).

- **(Done in session 115) NEXT (session 115), user decision 2026-12-12: (1) gate-runner fix, (2) probe 101, then path L and path I in fresh sessions.**
  (1) `private-reference/remediation/gates.sh` reruns `seed_db` and `classify_relocated` (rebuild_names steps 1-2) before ctest, so
  `names_cover_findings` never fails on a stale db (session 114 post-merge). (2) Probe 101 on the VM (user plays the UI; reuse probe 100
  scripts and the 29/8/2022 save): offer, CPU counter, revised offer between offer and counter (change a bonus too), then accept; reload
  and repeat until a second counter appears (prev cap); a rejection/cancel of a counter if the UI offers it (arm UserClubTracker_CloseSlot
  0x140EF64A0 and UserClub_DispatchCommand 0x140EE13C0). Dump contracts (both fee fields, option payload byte +12), rounds, statuses,
  dates, RNG via write watch (probe 99c method), finance and execution. One run = outcome compatibility, not universal proof. Correct
  evidence-backed discrepancies only, no tuning. Then:
- **Path L (the user club's loans), then path I.** Start from master (U2d merged at bc66250). Criteria doc first,
  on a new branch. Baseline C27d / c27doff unchanged; T7 off; save v21 (U2c and U2d added no state). Known starting points: U1 already
  builds loan drafts (BuyOutOption holding an unregistered PlayerContract; probe 100: one id, one negotiation per loan); path E refuses
  loans ("TransferManager_ApplyLoanTerms for the user club not read") and the 0x10C0009 / ExecuteDeal_B case; the answer side
  (AnswerGuard's sub_140F2C0E0 buy-out byte, the buy-out term) is ported; probe 100's two loans ended with status 5 and new TCs 0x30 /
  0x31 (notes "Session 109": reading open). UserClub_ExerciseBuyOutOption 0x140EFDCA0 (dispatcher 0x12) is skimmed only. Map PS4 twins
  early. Optional VM probe 101 (one re-offer between an offer and its counter) can be staged if the user wants U2d runtime evidence.

- **Session 114 (2026-12-11): U2d read and implemented (Track B reads, Track C code; merged without promotion).** Branch `a7-path-u2d`
  c5dd3b0 merged into master at bc66250. Reads: the list-0 confirm UI 0x140CC30D0 is the only list-0 answer site, so accepting a
  counter = path E on the negotiation's last-round contract (UserClub_AnswerNegotiation works on Negotiation_LastRound, not on the given
  id); the re-offer chain UI 0x140CC3700 -> UserClubTracker_BuildReOfferDraft 0x140F006C0 (renamed from UserClub_OfferValueGated_A;
  copies of last-round contracts) -> UI 0x140B9E680 -> UserClubTracker_SubmitReOffer 0x140F0B960 (= PS4 0x1277620); AcceptChance: club
  chance has no prev, player chance uses prev in the option terms only; counter caps by prev (PS4 0x1219700 identical). Answer kind 2
  and k 1 unreachable from path U; four-bonus invariant holds. Port: user_commands acceptance on last-round contracts (correction),
  `run_user_reoffer` (user_offer), prev + caps (user_answer), `option_term` with prev (accept_chance). Test `user_answer` extended
  (accept counter, re-offer, capped second counter 412,933, final accept, option terms, fail-closed re-offers); Option A fixture's
  unevaluable input changed to exchange players (intended: a second round is now supported). Criteria
  `docs/a7-path-u2d-criteria-2026-12-11.md`; seeds a7s114 (+ PS4 rows, ports a7u2d); rebuild_names 1,710 cited / 0 gaps. Gates
  s114u2d / s114u2doff (c27d / c27doff): all SAME, ctest 142 / 142, 0 skipped. Public progress updated in the branch commit.
  **Cross-platform coverage (session 114):** Windows first (UI callers and tracker functions read clearly); PS4 0x1219700's prev tail
  read (identical); 0x10C0006 immediate scan: 0x1277620 = twin of 0x140F0B960 (probable by shape), 0x1272FA0 = SubmitDraft candidate
  (guess, not read). UI functions and 0x140F006C0 not mapped (Windows sufficient). No difference found.

- **(Done in session 114) NEXT (session 114): U2d, the user's reply to a CPU counter-offer, then later rounds.** Start from master (U2c merged). Criteria
  doc first, on a new branch. Baseline C27d / c27doff unchanged; T7 off; save v21 (U2c added no state).
  Brief (no completed research repeated; reads in FINDINGS "session 113" and notes "Session 113"):
  - Today a counter is posted (round {counter, kind 2, today, RoundDeadline}, counter registered with status 1, offer left at 1) and
    then nothing answers it: the tracker's ordinary expiry closes the slot after date B. Read the user's side: accepting a counter
    (UserClub_AnswerNegotiation 0x140EF4550, status 3 writer) and what the CPU agent does with a status-3 contract on a kind-2 round
    (ComAgent_OnRoundKind1 sends only kind-1 rounds; ComAgent_EvaluateNegotiation for status 3), up to path E execution.
  - A new user offer in the same negotiation (round kind 1, second round): the producer (UI path) is unread; the answer then needs the
    previous contract (read in session 113: Negotiation_RoundContractBack(neg, 4, 1)), AcceptChance with prev (accept_chance
    `option_term` and the player base assume no prev: sub_140F7E590 gives 100 for a prev with another id), and the counter's prev caps
    (read). many = rounds > 2 and the rounds-index refusal (> 3) are already ported.
  - Not covered and unreachable today: answer kind 2 (the score 0x140F7F0F0, PS4 0x12E9E10), the bonus-kind choice in the player
    counter (shortcut: U1 drafts hold all four options), exchange players.
  - Windows authority; map PS4 twins early (0x1219700 family already mapped). VM capture only if static reading cannot settle it.
  User directives of 2026-12-11 still apply: exact behaviour from the executable, reuse the negotiation architecture, T7 off,
  C27d / c27doff the regression references, `docs/public-progress.json` in the integration commit, stop only for material decisions,
  contradictory evidence, unexplained regressions or baseline promotion.

- **Session 113 (2026-12-11): U2c read and implemented (Track B reads, Track C code; merged without promotion).** Branch
  `a7-path-u2c` 3a4271f merged into master. Reads (Windows asm authoritative: Hex-Rays drops every float argument of the two drawing
  calls): ComAgent_BuildCounterOffer 0x140F289E0 (draw ranges by class / k / chance / hit / many), ComAgent_CounterDrawTeamFee
  0x140F31BD0 and ComAgent_CounterDrawPlayerWage 0x140F31280 (one draw each, single precision: (1.05, 1.15) is Below(11) + 104),
  the copy (ContractStatus_CopyFrom), the previous-contract rules (read, not run), PostNegotiationToStation(1) and the station
  registration. Port: `ml/user_answer` counter_factors / counter_scale / build_counter, `post` registers the counter with status 1 and
  appends its round; the counter is no longer a boundary; shared `ml/x86_convert.h` (cvtt) replaces three local copies. Test
  `user_answer` extended (factor tables, draw bounds, probe 100 values reachable: Davies 368,932 = draw 5 of 11, 0xB6 115,114 = cap;
  counter scenario with save / reload); the U2a counter-boundary expectations were replaced (intended). Criteria
  `docs/a7-path-u2c-criteria-2026-12-11.md`; seeds a7s113 (+ skip, ports a7u2c, 4 PS4 rows); rebuild_names 1,700 cited / 0 gaps.
  Gates s113u2c / s113u2coff (c27d / c27doff): all SAME, ctest 142 / 142, 0 skipped. Public progress updated in the merge commit.
  **Cross-platform coverage (session 113):** Windows first (asm needed at the call sites); PS4 twin 0x1219700 read (every range pair
  identical, `many` explicit as the 7th argument); 0x121C1A0 / 0x121C440 / 0x12E9E10 mapped by call position, bodies not read (the
  Windows asm of both drawing functions is short and unambiguous). No difference found.

- **Session 112 (2026-12-11): U2a merge corrections and integration (Track C; no static reading, no PS4 mapping).** Branch commit
  3f14fa3: path E integration scenario as a controlled fixture without skip (club and player p = 100, draw 99; statuses 3, appended
  rounds, path E executed on 31 August, status 4, fee / ledger / last fee, wage, roster move); Option A save / reload scenarios for a
  counter and an unevaluable negotiation (points a to e; mutation of mark_boundary fails both); probe 100 labelled outcome compatibility
  only; criteria doc sections 4 / 5 and FINDINGS "2026-12-11 session 112". Gates s112u2a / s112u2aoff vs c27d / c27doff: all SAME,
  ctest 142 / 142, 0 skipped (additions are inside the existing user_answer test). origin/master had gained 4 dashboard commits
  (CLAUDE.md "Public progress records"); merge commit 08abc37 includes the `docs/public-progress.json` update (focus: counteroffers).
  rebuild_names 1,696 cited / 0 gaps. REFERENCE_PROVENANCE note added (no new reference). Post-merge gates s112pm / s112pmoff (master 08abc37): all SAME, ctest 142 / 142, 0 skipped.
  Private backup: private-reference 915f70d pushed to gitea (exit 0).

- **(Done in session 112; superseded) NEXT (session 112), in this order.** State at the end of session 111: main tree checked out on branch `a7-path-u2a` at 885f9b7
  (pushed to origin; clean apart from untracked third-party folders); master 9bf69ac (no U2a code). `private-reference/` has uncommitted
  session-111 material (notes.md "Session 111", `t7/a7/ida/s111/`, asm listings, `remediation/` gate files): run
  `src/tools/privref_backup.sh` (or let the 03:30 job run) before or with step 4. Baseline C27d / c27doff unchanged; T7 off.
  1. **Path E integration test without the silent skip (separation approved 2026-12-11)** (`tests/game/user_answer_test.cpp`, block "5. ... 10."): today the path E part runs
     only `if (pp && *pp >= 70)`. Replace it by a controlled fixture that forces both answers to 3 (e.g. club p = 100 via the fee at the
     cap and the player through a deterministic yes, such as a forced draw against a known p >= 70, or the nibble-3 rule) and asserts the
     whole path: both statuses 3, the rounds appended, the path E command Done, status 4, the move and finance effects path E's own tests
     check. Keep the probe 100 block as outcome compatibility only (it is not an RNG or probability replay; say so in its comment).
  2. **Unsupported boundaries: user decision 2026-12-11 = Option A (approved).** No suspended flag, no tracker change for unsupported
     outcomes. Removing the entry from the agent list already prevents repeated evaluation, extra answer draws, duplicate answer
     messages and unintended execution. The existing tracker expiry continues (status 2 and manager message 118 after date B); document
     (criteria doc, FINDINGS) that these effects occur beyond the recorded equivalence boundary and are not claimed to reproduce the
     game's handling of that negotiation. Add save / reload tests, for a counter and for an unevaluable negotiation, proving:
     (a) the entry is not re-queued or evaluated again; (b) no further answer RNG draws; (c) no duplicate answer records / posted rounds
     and no deal (queued empty, no move, no status 4 / 5); (d) `first_unsupported` survives save / reload and a later unsupported event
     does not overwrite it; (e) the ordinary tracker expiry still runs (slot closed after B, message 118) with no special-case code.
  3. **Documentation (criteria doc sections 4 / 5, FINDINGS):** probe 100 = outcome compatibility only; unresolved: the daily send's
     position among run_day blocks 5..8, the league-class rank mapping (ranking entry +4 read as position + 1), the posted round date
     (`answer_round_deadline`, provisional), the sale object (`sale_object_present`, provisional), later rounds (fail closed). State the
     atomic processing boundary: a day's answers are processed in one pass, saves are between days, no mid-day save support.
  4. **Integration (no further approval needed if every gate passes; user 2026-12-11):** focused tests, then gates vs c27d and c27doff (expect all SAME as in s111u2b / s111u2boff); if identical, merge
     `origin/a7-path-u2a` into master **without promoting a baseline** (push by hand after the merge, verify `git ls-remote origin master`),
     `rebuild_names.sh`, post-merge gates, private backup. Record save v21 and the test count (ctest 142 on the branch; recount after step
     1-2 additions) in `private-reference/remediation/REFERENCE_PROVENANCE.md` (no new reference) and here.
  5. **U2c, counter-offer generation: in a fresh session after the merge (approved 2026-12-11).** Brief, so no completed research is
     repeated:
     - Entry point: `ComAgent_AnswerOffer` returns 1 when `ComAgent_AnswerStepCounterOrDecide` (0x140F27A90, read, no RNG) gives 1; the
       counter is `sub_140F289E0(agent, contract, previous, k, hit, chance, many)` (AnswerOffer call site) (672 lines, unread; PS4 candidate 0x1219700, identity guess),
       then the out record {kind (last kind == 1) + 1, today, ComAgent_RoundDeadline} and `ComAgent_PostNegotiationToStation(1)`, which
       queues the counter contract on the station queue (sub_140EEF1C0 on qword_1436FCC88) instead of writing a status (notes "Session 111").
     - RNG: the counter tree draws in `sub_140F31280` (447 lines) and `sub_140F31BD0` (both call Random_Xorshift128_Below 0x1415872F0);
       their full draw order and conditions are unread. The answer's own single Below(100) is already ported and precedes them.
     - Other unread dependencies: `sub_140EE2A00` / 0x140EE3B40 (the previous contract for AcceptChance and the option terms; rounds > 1
       fail closed today), the counter builder's other callees (list in `private-reference/t7/a7/ida/win/0x140f289e0.json` callees: the
       option builders 0x140F784B0 / 0x140F793E0 / 0x140F79A30 / 0x140F7A120, sub_140F7F0F0, sub_140F21930, sub_140F265B0, sub_140F2C340,
       sub_140F41420, sub_140F77E10, ...), and the station queue's registration of a status-1 contract (ContractStation_Step).
     - Reuse: ml/accept_chance (chance terms; `option_term` assumes no previous contract), ml/user_answer (send / post), the renewal
       option-chance code (user_renewal.cpp, after an argument check, plan R-rules), the U1 draft builder helpers (fees, wage, offer value).
     - Evidence: probe 100 counters, both TeamContracts on a kind-2 round {2, 31 Aug, 31 Aug} with status 1: Davies fee 338,470 -> 368,932,
       0xB6 103,602 -> 115,114 (= its offer-table cap); their PlayerContracts were answered 3 (Davies) and 2 (0xB6). The draws were not
       captured: the port can only show the counter terms are reachable unless a probe logs the draws.
     - Unresolved assumptions carried from U2a: the daily send's position among run_day blocks 5..8; the league-class rank (+4 = position
       + 1); the posted round date (`answer_round_deadline`); the sale object (`sale_object_present`); agent +0xAE8 = 0 at send time.
     - Acceptance before code (criteria doc for U2c): exact counter terms per branch; the full draw order of both drawing functions with
       RNG-consumption tests; previous-contract and later-round answers; counter registration, round, deadline and retained terms;
       persistence; shared use for user offers and later T7 (T7 stays off); the counter boundary is removed only when the counter is
       implemented and verified. Windows authority, PS4 twins mapped early (guide 18.13). A focused VM capture only if static reading
       cannot settle the terms, the draw order or the scheduling position.

- **Session 111 (2026-12-11): U2a reads complete + criteria (no code; baseline C27d; T7 off; master 3c45675 + criteria / handoff).**
  FINDINGS "2026-12-11 session 111"; seeds a7s111.tsv, data/a7s111.tsv, skip/a7s111.tsv, ps4/functions.tsv (+13 rows); notes
  `private-reference/t7/a7/notes.md` "Session 111"; caches `ida/s111/{win,ps4}`, asm `asm_*.txt`, tools `decp.py`, `rva.py`,
  `riprel.py`, `riprefs.py` there; rebuild_names 0 gaps. Read: player base sub_140F7E320 (= PS4 0x12EB810), plan-flag weights,
  contract-years term (asm: single precision, factor -1 / 1 / 1.5), option terms, offer-value term and body (divisors 10000 / 1400 /
  3000), trait-12 term in full on Windows (accumulates all members; 16 skipped, not an end marker), AnswerGuard PlayerContract branch,
  Offer_Check user branch, sub_140F27A90 (U2b step, no RNG: folded into U2a), AnswerOffer PS4 twin 0x1218810, SendDueNegotiations
  order (PlayerContracts before TeamContracts on a shared day), SendNegotiation / PostNegotiationToStation posting (status write, round
  {kind 2, today, RoundDeadline}), MLMode_DailyComponentsStep order, constant 160 (no writer: probable). The counter builder's tree
  draws (sub_140F31280, sub_140F31BD0): an unported counter puts the RNG out of step (reported, not hidden). The club-side float terms
  (t2, buy-out, resell) asm-checked: single precision.
  Criteria: `docs/a7-path-u2a-criteria-2026-12-11.md` (effects in order, port design, 12 acceptance criteria, open points).
  **Cross-platform coverage (session 111):** PS4 first for the base and option / value terms (0x12EB810, 0x12EBC80, 0x12EC650,
  0x12EC920, 0x12EE220), then Windows: all equivalent; AnswerOffer twin mapped (0x1218810; 0x129C7E0 is another AcceptChance caller).
  Windows only: AnswerGuard, Offer_Check, 0x140F27A90, SendDue / SendNegotiation / PostNegotiationToStation, DailyComponentsStep, asm
  float checks (already decompiled on Windows, small, or Windows-specific asm questions).
  **Later in session 111 (user: "do it in this session"): U2a implemented on branch `a7-path-u2a` (63f5ed1, 5586900 + the save-version
  pin; NOT merged, NOT promoted at that point; merged in session 112 at 08abc37).** `ml/accept_chance`, `ml/user_answer`, agent lists + `first_unsupported` (save v21), snapshot
  component `user_agent_lists` (present only once set), shared `scout::plan_flag_weight` / `player_unsignable`, port rows
  `db/seeds/ports/a7u2a.tsv`, test `user_answer` (all criteria; probe 100: Davies PC 100 / TC 65, 0xB6 PC 0 / TC 71, consistent with the
  game's 3 / counter / 2 / counter), FINDINGS "session 111 (continued)", criteria doc section 5. Gates s111u2b / s111u2boff (c27d /
  c27doff): METRICS / LOG / STATE / STEPS and IDLE all SAME; ctest 142 / 142, 0 skipped after the save-version pin in
  user_renewal_unit moved to 21 (intended bump). The first run s111u2a(off) is void (build broke on the world_state size guard).
  Review (user, relaying GPT, 2026-12-11): U2a **conditionally approved for integration**; corrections first (see NEXT below).
  **(Done in session 111; superseded) planned U2a code on branch `a7-path-u2a`** per the criteria doc section 2: agent lists in World::deals (save version
  bump), `ml/accept_chance` (club and player chances, reuse listed there; the club-side terms are in notes "Session 109" R3 and
  FINDINGS session 110), `ml/user_answer` (deliver_rounds from run_user_offer, send_due_negotiations in run_day at the stop date
  after the scouting block and before block 9, and on passed dates after user_block; answer_offer; post_answer), tests 1-12, port
  rows, then gates.sh default / off (expect idle audits SAME) and the user's review before promotion. Before coding, check which
  inputs the World holds (sale object, buyer regulation, Date_HasCalendarEvent's event, PlayerDev_PhaseCategory) and fail closed on
  the rest.

- **Session 110 (2026-12-11): docs + U2a reads (no code; baseline C27d; T7 off).** Docs e4527e3: cross-platform static research
  made mandatory (guide v5 18.13 procedure and reporting, 8.1 / table wording, handoff section 0; CLAUDE.md section added). CLAUDE.md tracked
  again from 2026-12-11 (user decision); machine-specific values moved to the ignored CLAUDE.local.md (local extras backup). User approvals (2026-12-11): session-110 findings and the expanded U2a
  scope (TeamContract and PlayerContract answers kept as separate mechanisms, never one combined chance); status return value vs
  persisted status vs lifecycle kept distinct; counter fee construction stays in U2c unless U2a needs it; eight seller-is-user
  functions deferred to path I with explicit unsupported handling; probe 100's Davies and 0xB6 player answers as regression fixtures.
  Reads done: club chance tree complete for path U; player chance top level, W (tables, option kinds via PS4), trait-12 term, contract-
  years helpers (PS4). FINDINGS "2026-12-11 session 110"; seeds a7s110.tsv, data/a7s109.tsv, ps4/functions.tsv (12 PS4 rows).
  **Cross-platform coverage (session 110):** 12 PS4 twins mapped, all succeeded (AcceptChance, both chances, fee / buy-out / resell /
  t1 terms, W, trait-12, contract-years); PS4 primary for 0x141538E10 and the contract-years helpers; settled W's dropped option-kind
  arguments; difference: shared K1 / K2-late table on PS4 (byte-identical on Windows). Not mapped: AnswerOffer (candidates 0x129C7E0 /
  0x1218810).
  **(Done in session 111.) NEXT (session 111), PS4-first where clearer:** read the base sub_140F7E320 (PS4 0x12EB810), option terms (0x12EC650 / 0x12EC920 and
  Windows twins), the contract-years float table and Windows twin of 0x12EC570; AnswerGuard's PlayerContract branch; Offer_Check's
  user-buyer branch; AnswerOffer's PS4 twin; asm checks of float order and boundaries; constant 160 (initial image, indirect writers).
  Then answer the two-negotiation questions before criteria: creation and association (U1 commit), processing order (agent lists 0 / 1,
  SendDueNegotiations order) and deadlines, separate RNG draws (one Below(100) per AnswerOffer call), coupling of eligibility /
  probability, mixed outcomes (accept + refuse, accept + counter), retention of accepted terms across rounds, and the exact path E
  conditions for execution. Then FINDINGS, seeds, U2a criteria (tests: deadline day, immediate answers, several offers, queue order,
  eligibility failures, probability boundaries, exact RNG, unsupported outcomes, independent / mixed club and player answers, no
  premature execution, save / resume around the deadline and between the two answers), then code on a branch.
  Added by the user (2026-12-11, approving e4527e3 / 56c9bb0): trait-12 term: verify accumulation over all qualifying members,
  the filter (phase 0 / 23 skip, ref compare), the registered-position compare and any limit; contract-years -100000: follow it
  through the clamp, AcceptChance, Below(100) and AnswerFromChance before calling it an unconditional refusal (a clamp to 0 still
  draws; check p == 0 boundaries); extend the dependency classification with the player-response closure (existing ports, shared
  helpers, generic utilities, new mechanisms; reuse by T7, path L, path I). No further research approval needed: proceed to criteria
  and the U2a branch.

- **Session 109 (2026-12-11): U2 plan and reads R0-R3 (no code; master df8e613 + this handoff; baseline C27d unchanged).**
  Plan `docs/a7-path-u2-plan-2026-12-11.md` (dependency classification; user-approved with clarifications: status semantics first,
  one authoritative contract / round store with agent lists referencing station ids, explicit deterministic handling of unsupported
  r == 1 / counter outcomes (take the draw, freeze the negotiation, report; no re-draw, no message), persistence with each new state
  component from U2a, renewal-code reuse only after an argument check with separate attribution and port rows, FINDINGS and seeds
  before code, probe 100 first, VM only when needed). FINDINGS "2026-12-11 session 109"; notes `private-reference/t7/a7/notes.md`
  "Session 109"; tools `classify_u2.py` (u2/classify.tsv, u2/leaves.tsv), caches `ida/s109/win`.
  Done: R0 status 3 = the CPU's positive answer (asm + probe 100; "3 = refused" and session 101's swapped r-mapping corrected;
  `ComAgent_AnswerAgreesNibble3`); R1 answers come on the round deadline B (OnRoundKind1 compares +0x10); R2 one agent component,
  stage = contract kind; R3 the club's probability for path U read in full (t1 sub_140F7EB40 and helpers, t2, buy-out term with the
  asm-recovered second argument, resell term, constants: dword_1427F8430 = {70,60,50,40,30} by `renewal_setting`, dword_1434C67D0
  = 160 read-only in practice), path I branch split off (8 functions), AnswerGuard's transfer branch (decompile).
  **Scope correction:** each user transfer offer has a second negotiation (PlayerContract) answered by the player's probability
  sub_140F7E040 (transfer variant, ~53 functions / ~2,700 lines, outside the session-107 closure); U2a covers both.
  **(Done or carried into session 111.) NEXT (session 110):** finish R3 for the player's answer (sub_140F7E320, sub_140F7C030, sub_140F7C8C0, sub_140F7BCF0,
  sub_140F7EE50 asm, sub_141538E10 ~300 lines, the .rdata tables 0x1427F88F0..0x1427F8940), AnswerGuard's PlayerContract tracker
  branch and Offer_Check's user-buyer branch; asm checks of the float terms; PS4 twins where clearer; seeds + FINDINGS; then write
  the U2a criteria (tests listed by the user: deadline-day processing, immediate answers, several offers, queue order, eligibility
  failures, probability boundaries, exact RNG consumption, unsupported outcomes, save / resume around the deadline) and code on a branch.
  Check probe 100 against the port: Davies, 0xB6, 0x1BAD, 0x1BA7 answers (record dumps in `private-reference/probe100/out`).
  **Cross-platform coverage (session 109):** Windows only: AnswerOffer, OnRoundKind1 / OnMessage_Deal / HandleMessage, the club's
  probability tree (sub_140F7E800 and helpers), AnswerGuard, the top of the player's probability. PS4 mappings attempted: none. Reason:
  none adequate; the asm settled the dropped argument and the status mapping, but the large unread player's-answer tree and the float
  terms should have been mapped to PS4 early (policy tightened 2026-12-11). Session 110 starts by mapping them.

- **C27d promoted (2026-12-11, user approval; end of session 108):** master dac86a9 (code at e7fc32a: U1, Option A, probe 100 fixes, `-ffp-contract=off`);
  references c27d / c27doff = s108c / s108coff; gates.sh default c27d; post-merge gates s108pm / s108pmoff all SAME, ctest 141 / 141,
  0 skipped. Residuals: FINDINGS "session 108 (end)". Main tree on master, clean apart from untracked third-party folders.
  **(Done in sessions 109-110; carried into session 111.) NEXT (session 109): A7 path U2** (the CPU club's answer and counter-offer; one shared module for path U and later T7; T7 stays off,
  its promotion requirements unchanged). Scope: 127 functions / ~8,500 lines (`private-reference/t7/a7/scope_s107.txt`, tools
  `closure_s107.py`, `cl2.py`). Start with a dependency classification, written to `docs/a7-path-u2-plan-<date>.md` before any code:
  1. which closure functions are already read / ported (seeds, ports, src/game); 2. generic utilities vs negotiation-specific
  mechanisms; 3. shared dependencies vs caller-specific branches (U vs T7 agents); 4. protected / relocated / ambiguous functions
  (db/relocated_ordinary.tsv, fail closed); 5. bounded stages, each independently testable; 6. the cheapest static and runtime
  verification per stage (probe 100's saved post-probe state holds answered offers of 31 August; PS4 twins where clearer, guide 18.13).
  Rules: no fitted probabilities where the algorithm is readable; keep RNG order, float precision (guide 18.14), status transitions,
  counter-offer terms, deadlines and persistence; reuse the station, tracker, finance, player state and path E execution. Continue
  through bounded stages without routine approval; stop for architecture decisions, contradictions, regressions or promotion.

- **Session 108 (2026-12-10): Option A done on branch `a7-path-u1` (ca38853 code, 8e5ce43 FINDINGS / seeds; not merged, not
  promoted; FINDINGS "session 108", notes "Session 108").** Record +0x144 bit 30 (Player::f147 bit 6) is written by every ported writer:
  the moves (`Move::offer_value`; path E from Contract::offer_value; club pass and kept regens from Finance_Player_OfferValue, the value
  ComAgent_BuildContractOffer stores) and creation (MLSetup_FlagPlayer's bit; bit 4 = PlayerRecord_Init on every record). Renewal acceptance
  leaves it (input: tracker entry contract value, not held). Bit 28 is not a move bit (correction of session 107). The three failing tests
  pass by behaviour (original_lineup exact on probe 62, clubpass_search, world_diff with bit 6 drawn). Gates s108a / s108aoff: METRICS /
  LOG / STEPS SAME, STATE only player_147; ctest 139 / 139 (off), 0 skipped; rebuild_names 0 gaps.
  **Later in session 108: probe 100 run A done (U1-6; FINDINGS "session 108 (continued)", `private-reference/probe100/`):** bit-30
  writer confirmed at run time (94 of 94 moves); the five submitted offers equal the port after two fixes (8f3153a: no FMA in
  user_offer.cpp; a loan registers its TeamContract only, BuyOut holds the PlayerContract terms, v20 layout changed in place); test
  `user_offer_p100`; loan save / resume test. Numerical policy (user-approved experiment): control s108b / s108boff and experiment
  s108fpc / s108fpcoff identical in every gate output; `-ffp-contract=off` project-wide + `fp_policy` test + guide 18.14 (2469fce);
  final gates s108c / s108coff on 2469fce: ctest 141 / 141, 0 skipped; METRICS / LOG / STEPS SAME vs c27c / c27coff; STATE = control = experiment (only player_147 vs c27c). Experiment worktree removed.
  (User review done 2026-12-11: approved and promoted as C27d, see the first bullet.)
- **Session 107 (2026-12-10): path U read (master), then U1 implemented on branch `a7-path-u1` (see NEXT below):** draft builder sub_140EFEDB0, dispatcher offer cases, UI callers,
  fee rule, club-answer probability shape and the submit list choice read (static, IDA; notes `private-reference/t7/a7/notes.md`
  "Session 107"). Scope measured: CPU answer + counter closure = 127 functions / ~8,500 lines (`scope_s107.txt`). **User decision
  (2026-12-10): path U staged and shared** — U1 (draft + submit; answer reported unsupported) now, U2 (answer / counter) ported once as a
  shared module for U and T7. U1 criteria draft: `docs/a7-path-u1-criteria-2026-12-10.md`; next = its section 4 reads, fix criteria, code.
  Section-4 reads done later in session 107 (notes "U1 reads"): list choice (corrected), five-entry table writer, fee cap
  sub_140EEBDC0, sub_1415717F0, Finance_Player_OfferValue + sub_141566D30, option payload defaults. **Still open before fixing the
  criteria:** identity of the 3 x 16 table behind sub_140EE9800 (PlayerEvent tracker sub-object; compare `ml/player_event.*`);
  sub_140F02110 window rules (EditData +0x1789480 / +0x1789474, Calendar_TransferWindowStatus); sub_14156CCD0 via thunk 0x1415764B0 ->
  0x144B1FC90 (relocated, eligible in db/relocated_ordinary.tsv); 0x140EE7870 (a2 0 / 1); the builder's NextContractWindowEnd argument
  (asm); float/double mix in OfferValue (asm); corroborate the builder, fee and list choice (Ghidra or asm); seeds for every address
  (Session 107 notes) with FINDINGS "session 107". Tools: `private-reference/t7/a7/cl2.py <dir> <addr>`, `closure_s107.py`, caches
  `ida/s107u/win`.
  **(Done in session 108; kept for its order of work.) NEXT (session 108), user decision 2026-12-10: Option A approved** for the record +0x144 bit 30 flag (Player::f147 bit 6; branch
  `a7-path-u1` at ed41e7a; FINDINGS "session 107 (continued)", notes "Gates s107u1"). Order of work:
  0. Survey every reader of +0x144 bit 30 (renewal answer, ComAgent offer / answer code, anything ported) before writing it; attribute any
     METRICS / LOG change to them.
  1. Carry the contract offer value through the shared move execution (ml::execute_moves / Move) and write bit 30 = (offer value > 0) where
     ExecuteDeal 0x140F13A40, AddToTeam 0x140F13E90, ExecuteDeal_B 0x140F14770 do; check per path (user deals, club pass, preseason
     transfer model, T7 agents wired but T7 off) that the game really goes through them. No default offer value for CPU moves.
  2. Bounded read of ComAgent_BuildContractOffer's offer value (Windows asm + PS4 twin); stop rule (user-agreed): if it needs unread inputs,
     stop and report, write nothing.
  3. Bit 4 of +0x147 (+0x144 bit 28): writer (scan byte writes at +0x147 / contract apply), meaning, readers; preserve unrelated bits.
  4. Constructor: classify only bit 6 as drawn at creation (probe 52: 3,747 / 17,289) in world_diff and original_lineup (bitwise, not the
     byte); add a constructor research item (initialisation algorithm, RNG consumption, order) to the S1b completeness list.
  5. Tests: positive / zero / negative offer values, set and clear, other bits kept, user and CPU moves, successive moves, U1 after a move,
     save / load, RNG. Fix the three failing tests by behaviour, never by exemptions.
  6. Full gates vs c27c / c27coff, explain every difference. No promotion, no merge before user review. Probe 100 when the user is at the VM
     (add the player's +0x147 byte before / after execution). Keep T7 off.
  **Session 107, U1 implemented on branch `a7-path-u1` (not merged):** guess rows resolved with PS4 twins, five-entry table read in full,
  UI pre-check classified (UI-only), `ml/user_offer` + save v20 + `player_147` / `user_offer_terms` / `user_offers` state components; probe
  98 Davies vector equal (fee 338,470, value 657,599, wage 43,817, dates); tests `user_offer`. Gates and baseline decision: see section 8
  and the report of session 107. Probe 100 (U1-6) staged: `docs/a7-u1-probe100-plan-2026-12-10.md` (needs the user at the VM).
  **Later in session 107 (continued): all open items closed** (notes "U1 open items closed"; FINDINGS "session 107"; seeds
  `db/seeds/a7s107.tsv`, `data/a7s107.tsv`, `skip/a7s107.tsv`; rebuild_names 0 gaps). The 3 x 16 table = the scout records (fee x 0.7 for a
  scouted player); loan end = Calendar_LoanEndDate(n, NextContractWindowEnd(today - 1)); round deadline rules; OfferValue / fee precision
  from asm. **U1 criteria fixed** (`docs/a7-path-u1-criteria-2026-12-10.md` section 3). Then (done, see NEXT above): code U1 on a branch (five-entry table ->
  World + save v20); guess rows (fee cap 0x140EEBDC0, wage 0x140EEDD80, buy-out 0x140EEDD30, bonus 0x141566D30) to probable first.

- **Session 106 (2026-12-10), branch `a7-finance-fields` (not merged; baseline decision pending):**
  - Gates at master 5dc59e2 vs C27b / c27boff: 138/138, 0 skipped, all SAME (s106 / s106off).
  - E6 done (VM row 24; probes 99, 99b, 99c; saves restored and verified): the UI confirm calls AnswerNegotiation x2 and PostDeal_B
    directly (not the dispatcher); order, statuses, D (= tomorrow, executed 5 July), fee, ledger, pending, commitment and the move agree
    with the port. Port fixes: pending freed by the move (c5bbb49), the join's MLUser_Player_InitTraining with the day generator, 23
    draws (720647d). Residual, not ported: last fee / wage commitment reset during the next day step (coach consumer, trigger unread).
  - Finance fields: creation clear (d67fb00), monthly zeroing (eb1dfe3), 1 July ledger clear (d0cf267), dump load (f0af6b2), 1 July
    pending clear after the settlement (9db05bc + 2ab9536; pre-existing gap). Gate s106f5 / s106f5off at 0a6c1c6: 138/138, METRICS /
    LOG / STEPS SAME; STATE: `user_ledger` (both audits) and idle `finance` (18 checkpoints), attributed in FINDINGS "session 106".
    s106f6 / s106f6off at bb56944 (with InitTraining): STATE byte-identical to s106f5. **C27c promoted (user approval 2026-12-10):**
    master fast-forwarded to b5aa30e (pushed, ls-remote verified); references c27c / c27coff = s106f6 / s106f6off; gates.sh default
    c27c; REFERENCE_PROVENANCE entry; post-merge gates s106pm / s106pmoff vs c27c / c27coff: every comparison SAME, ctest 137/138 with
    names_cover_findings failing until the db rebuild after the merge (then passing; the session-105 db-staleness pattern), 0 skipped.
    **Next: path U** (entry points in private-reference/t7/a7/notes.md "Session 106: path U entry points").
  - Recorded (user decision): settings coverage audit after paths U, L, I and before S1b closure (guide 18.12); cross-platform research
    policy, PS4 EBOOT first-class (guide 18.13, CLAUDE.md); S1e scope additions (guide 18.10).
- **Stage:** S1b (daily and seasonal simulation). Then S1c (compatibility shortcuts), S1d (news and narrative), S1e (career lifecycle),
  S2 (architecture and quality audit), UI, ME (plan section 38; `docs/ml-career-lifecycle-plan.md`). Triage `docs/s1b-triage-2026-11-29.md`.
- **Baseline: C27d** (user approval 2026-12-11, session 108; master dac86a9): C27c plus A7 path U1 (save v20), record +0x144 bit 30
  (`player_147` state component), the probe 100 corrections and `-ffp-contract=off`; references c27d / c27doff (gates.sh default,
  `REFERENCE_PROVENANCE.md`); c27c / c27coff and older historical. Earlier history:
- **Baseline: C27** (user conditional approval end of session 101, promoted session 102, master a2ddbf5): C26b plus A7 stage 2b
  (user-club renewal requests on 1 January, the answer round, automatic acceptance on 31 January / 31 August;
  `docs/a7-renewals-criteria-2026-12-08.md`, `docs/a7-renewals-baseline-proposal-2026-12-08.md`), save v17 (versions <= 16 refused),
  `MlOptions::user_renewals` on by default (off = C26b), plus the winter-leaver squad check (a3ed656, FINDINGS "session 102").
  **C27a** (user approval 2026-12-09, session 103): C27 plus the ContractStation id correction (ids from 0, free list first-out,
  save v18, v17 refused; master a095846). Identity-only.
  **C27b** (user approval 2026-12-09, session 105): C27a plus A7 path E (`ml/user_commands`, finance writers and ledger, save v19, v18
  refused) and the renewal answer's finance step; master ab14d87. **C27c** (user approval 2026-12-10, session 106): C27b plus the
  finance fields and the E6 fixes (master b5aa30e); references c27c / c27coff (gates.sh default); c27b / c27boff historical.
  Former references c27b / c27boff (gates.sh default; `REFERENCE_PROVENANCE.md`);
  c27a / c27aoff and c27 / c27off are historical. C26b / c26boff (`docs/c26b-leave-operation-2026-12-07.md`),
  C26do, C26a and C25 below are historical.
- **C25** (user decision 2026-12-06): C24 plus B10b's training kind (`ml::training_default_kind`, rule from the PS4 twins,
  4,233/4,233 Windows captured kinds; FINDINGS "session 93", `private-reference/b10b/evidence_s93.md`). The idle audit scouts with probe
  92's block as a fixture (C24 decision).
- **References:** `c27doff` = C27d code with scouting off (gates.sh sets PES_AUDIT_SCOUT=off; also for c27coff, c27boff). Older entry:
  `c27boff` = C27b code with scouting off (PES_AUDIT_SCOUT=off, set by gates.sh). Historical, kept, not gate targets
  for current code: c27a / c27aoff (idle STATE lacks user_ledger / user_deal_terms), c27 / c27off (idle STATE user_station differs by the id correction), c26b / c26boff, c26do / c26dooff, c26a / c26aoff, c25 / c25off, c24, c23, c18 and older. Their idle audits differ
  from current code by design. Renewals-off runs (PES_AUDIT_NO_RENEWALS=1) still equal c26b / c26boff except the METRICS key `run.renewals 0`.
- **Gates:** `sh private-reference/remediation/gates.sh <tag> [tree] [build-dir] [baseline]`; defaults main tree, `build-opt`
  (-O2 -g, asserts on, ccache, -ffp-contract=off), baseline c27d. Runs build, full ctest (without `audit_five_seasons`), tracked known failures apart, the
  five-season audit with step trace, the idle-user audit; compares metrics, log, state, steps.
- **Latest gates (2026-12-09 session 103, clean):** diagnostics commit c9bc5c4 (A7 item 3 funnel), s103f vs c27a and s103foff vs
  c27aoff: ctest 136/136, 0 skipped; METRICS, LOG, STATE, STEPS, IDLE METRICS, IDLE LOG, IDLE STATE all SAME (`run_s103f.log`,
  `run_s103foff.log`). Later commits (up to c2e10c2) change only diagnostic output (pool_detail, flag-gated) and docs; focused ctest 7/7.
- **Promotion gates (2026-12-09 session 103):** post-merge on master a095846, s103m vs c27 and s103moff vs c27off: ctest 136/136,
  0 skipped; METRICS, LOG, STATE, STEPS, IDLE METRICS, IDLE LOG SAME; IDLE STATE differs only in user_station (16 checkpoints each),
  byte-identical to the pre-merge s103ids / s103idsoff runs; promoted as c27a / c27aoff (`run_s103m.log`, `run_s103moff.log`).
- **Earlier gates (2026-12-08 session 102, clean):** post-merge on master b7ba652 (a2ddbf5 + FINDINGS), s102pm vs c27 and s102pmoff vs
  c27off: ctest 136/136, 0 skipped, standard and idle METRICS, LOG, STATE, STEPS all SAME (`private-reference/remediation/run_s102pm.log`).
  Before: s102r / s102roff (refs), s102n / s102noff (renewals off = C26b), reproduction s102rep / s102repoff all SAME; check_names
  1,552 cited / 0 gaps.
- **Session 102 (2026-12-08):** dup_player_12c resolved: the only add into a full squad was the agents-off fitted winter leaver model
  (`winter_retirements`), which lacked the game's squad check; it now signs through `sign_kept_regen` (draws unchanged). C27 promoted
  under the session-101 conditions. Branch `a7-stage2b-renewals-r2` merged (remote 03f19c8); worktree
  `.claude/worktrees/agent-aa9faaac2ff55b7f6` was removed after the check (no unique work); local branch deleted.
- **Session 103 (2026-12-09), user decisions:** C27a / c27aoff authoritative (C27 / c27off historical); save v18 approved. A7 item 2
  accepted (keep the native save architecture). Item 3 accepted at its evidence levels: "mechanism identified, long-term fidelity
  unverified"; no behavioural correction, no quotas, artificial exits or probability adjustments; the agents-off fitted model is not
  a fidelity target; VM row 23 (season 3+ capture) stays and runs independently of A7. Item 4: reuse tracker / station / transaction
  / persistence / finance infrastructure; each path independently attributable and testable; criteria before code; keep static,
  runtime and internal-test evidence apart. T7 disabled and unpromoted. Continue without routine approval checkpoints.
- **Session 102 later (2026-12-09), user decisions:** C27/c27off authoritative; continue the A7 roadmap in this order without routine
  approval: (1) read scopes across dispatch, (2) game contract / tracker save-load (keep the port's own save design unless evidence
  forces a behavioural change), (3) free-pool accounting (separate lifecycle gaps, transfer-model gaps and membership errors, and the
  evidence classes reconstruction / vanilla capture / FL27; no tuning), (4) remaining negotiation and deal-execution paths. Port
  transaction semantics cleanly (observable behaviour, not the copy/refcount layout). Stop for material architecture decisions,
  evidence contradictions, unexplained structural failures, baseline promotion.
  - (1) **DONE** (3fc005a, FINDINGS "session 102, later", seeds a7s102, notes "Session 102"): no observable snapshot on the ported
    paths; one authoritative state is equivalent there. Residual: 17 unported functions to check when ported
    (`private-reference/t7/a7/post_commit_reads_strict.out`), other 0x10C0012 listeners via switch ranges, threads.
  - (2) **VM row 22 done (session 103, probe 98, FINDINGS "session 103"):** pending user-club negotiations (offer and renewal)
    survive save and load with identical tracker lists, station ids, statuses and rounds; no scope open at the save write.
    Residuals (kept at their confidence): station vector after load (status 5 / 3) not captured; 8 EditData bytes unexplained;
    save-construction timing and the UI insertion route (AddNegotiation not hit) not read. The UI route is read when the
    negotiation commands are implemented.
  - (2) port side **DONE (session 103):** P98 persistence test (master 7481864): all three lists, mixed statuses, renewal terms,
    free list, id allocation and continuation after load, career and session saves; passed with no code change.
  - **Station-id correction DONE (session 103):** user approved; tests added for registry exhaustion, id 0 in a round, id 0 live
    or free across a save, empty registry across a save (70b2b26); callers checked: every sentinel test uses kNoContract, none treats
    id 0 as invalid. Merged a095846, post-merge gates clean, promoted C27a / c27aoff. Save v18 approved.
  - (3) **Free-pool accounting: mechanism identified (session 103, FINDINGS "session 103, A7 item 3"; notes
    `private-reference/t7/a7/freepool/notes.md`).** Measures reconciled; ledger, index probe and recruitment funnel built as
    diagnostics (PES_AUDIT_POOL_DETAIL=1; gates s103f / s103foff vs c27a / c27aoff all SAME, 136/136, 0 skipped). With the agents,
    club-less u18 regens are planned almost only by search processes 9 and 12; process 12 (NoYoungTalent) closes as clubs gain a
    young player rated over 0x40; port saturation tracks the game's dumps to Feb 2023 (481 vs 465 clubs); regens unsigned by 18
    stay club-less in both (correction: not by age; by rating floor 65 and position need, see FINDINGS). Mechanism identified, long-term fidelity unverified; port u21 stock at Feb 2023 about 305 vs game 238 (one run). Open, needs the
    VM: a game capture after 2023 (pool u21 stock and club saturation in season 3+) decides whether the game accumulates too.
    No correction proposed. VM queue row 23 added (`docs/vm-capture-queue.md`): season 3+ game capture of the club-less u21 stock
    and young-talent saturation. Tools: `private-reference/t7/a7/freepool/breakdown.py`; game dumps via `build-opt/transfer_metrics`
    (pool_detail rows, `game_pd2.txt`); port runs x4_ag / x5_ag (PES_AUDIT_POOL_DETAIL=1 PES_AUDIT_AGENTS=1).
  - (4) **STARTED (session 103): plan `docs/a7-item4-plan-2026-12-09.md`.** Paths E (execution of an agreed user deal), U (user ->
    CPU offers), L (loans / free agents), I (incoming bids, T7-dependent); order E, U, L, I; none runs in the gate configurations
    (scripted-command tests only). User approved the order E, U, L, I and the item-3 classification (2026-12-09, session 104 start).
  - (4) path E **reads done (session 104, static, probable; FINDINGS "session 104", notes "Session 104", seeds a7s104)**: the accept is
    the dispatcher's case 3 (AnswerNegotiation x2 + PostDeal_B list 0); money moves at the answer (UserFinance_CommitAnswer: pending
    signing, transfer budget -fee, +0x16ECBF8, +0x16ECC0C, ledger); the move is TransferManager Mode0 when the activation date is today,
    else RunDueDeals on the date; no funds / squad / eligibility check on this path; station activation writes no player field.
    Criteria fixed: `docs/a7-path-e-criteria-2026-12-09.md` (E1-E7, unsupported list). User decision (session 104): new
    `ml/user_commands` with `ml::run_user_command` mirroring the game dispatcher (criteria section 5).
    **Session 105: implemented and merged (fast-forward, master ab14d87; C27b promoted, user approval)**: 74bc50f step 2 (Mode0 moves as `ml::execute_moves`, shared with the
    club pass), 1693a61 step 3 (finance writers, ledger, save v19; TeamContract layout settled: session 104 mis-paired probe 98 lines),
    0fdeb2d step 4 (`ml/user_commands`: case 3, queue, `run_due_user_deals` in run_day), fb98d06 step 6 (renewal answer's
    CommitAnswer kind 0: `wage_commit` += old - new; separate correction). Gates: s105a (steps 2-3) SAME on C27a (ctest 137 passed, 2
    skipped in the worktree: no sqlite db there); s105b (step 4) SAME; s105c / s105coff (HEAD, step 6) differ only in IDLE STATE by the
    new user_ledger / user_deal_terms components (16 checkpoints each mode): promoted as C27b / c27boff. User decision (session 105):
    the new finance fields stay unloaded from the dump until E6 confirms them (a later, separate baseline step). Next for item 4:
    stage E6 (VM row 24, probe 99) on the VM, then path U (offer creation, sub_140EFEDB0; where any affordability / squad checks live).
    E6 = VM queue row 24 (probe 99 designed, not staged). Reading additions and corrections: FINDINGS "session 105".
    **Session 106: E6 done and C27c promoted** (FINDINGS "session 106"; master b5aa30e, handoff 8bc0d0a): probes 99 / 99b / 99c (Bernat,
    PSG, accepted 4 July 2022, executed 5 July); the UI confirm calls AnswerNegotiation x2 and PostDeal_B directly; port fixes c5bbb49
    (pending freed by the move) and 720647d (the join's InitTraining, 23 draws); finance fields loaded and cleared (creation, monthly,
    1 July). **Next for item 4: path U** (offer creation sub_140EFEDB0; UI callers 0x140C77C70 / 0x140CC45D0 call it directly; entry
    points in private-reference/t7/a7/notes.md "Session 106: path U entry points"; use the PS4 twins where clearer, guide 18.13). Then L,
    I, then the settings coverage audit (guide 18.12) before S1b closure.
    **Session 107: path U read, staged by user decision** (U1 draft + submit now, answer reported unsupported; U2 answer / counter later
    as one shared module for U and T7). U1 criteria draft: `docs/a7-path-u1-criteria-2026-12-10.md`; status and open reads in section 1
    "Session 107". U1 reads done, criteria fixed, U1 implemented, Option A and U1-6 (probe 100) done in session 108, merged and promoted
    as C27d (master dac86a9). **Next for item 4: U2** (section 1 "NEXT (session 112)": U2a corrections and merge, then U2c), then L, I.
  - Disk (session 104): Mac data volume was 8.1 GB free; 19 regenerable CMake build dirs in `.claude/worktrees/*` and
    `private-reference/wt/old` removed (their small text outputs archived in `private-reference/scratch/wt_build_outputs_2026-12-09/`):
    20 GB free. Not touched (user's other projects): ~/Library/Developer/CoreSimulator (14 GB), XcodeBuildMCP workspaces (9.5 GB),
    Homebrew cache (3.3 GB). VM C: 13.2 GB free.
  - Housekeeping done: T15 (season-switch fallback regen add) in the S1c queue (6f15dd7); private backup run by hand (544a101: c27
    refs and s102; 05a51d1 on 2026-12-09 15:18: the item-1 notes and scripts; d0ac54e, f5e313c, f0d405e, aec7735, d8ab499 and b60ec1f
    on 2026-12-09: probe 98, c27a refs, freepool ledger / funnel runs, s103f gates; latest b60ec1f). **The launchd backup job fails every night** (`logs/privref_backup.launchd.log`: "Operation not
    permitted"; macOS privacy protection on ~/Documents for /bin/sh under launchd): needs Full Disk Access for /bin/sh (or the
    job's interpreter) in System Settings, a user action. Until then run `sh src/tools/privref_backup.sh backup` by hand.
- **Session 100 decisions and constraints (user, 2026-12-08; done in session 101):** the context limit is 400k (a handoff only near it, not at
  250k). The external review of the renewal criteria was accepted with these points:
  - Keep stage 2b blocked until the lifecycle is settled. Remove the fixed outcomes (all lapse, 0 renewed). Rewrite
    sections 1.6, 2(a), 2(b), 4 and 5.
  - Settle the reads in section 3 first: the entry +8 flag reset and the tracker population.
  - Find the meaning of nibble 3. Its precedence is already read: it is tested before age.
  - Verify the hit compare `p >= Below(100)` in assembly, and keep the hit when both are 0.
  - Keep the draw order, the conditional Below(10), float truncation and MSVC sort ties. Reuse shared code.
  - Decide whether the inbox and activation are needed. Activation is needed; the inbox probably is not.
  - Check existing captures first; probes 42/43 around 31 August may show summer acceptance. Then use the VM.
  - Then implement without further planning confirmation. C26b stays authoritative and T7 stays off.
- **VM state (session 103, 2026-12-09):** probe 98 done (`private-reference/probe98`); live saves restored by restore98.ps1 to
  save-backup-pre-probe98 (ML00000000 = 29/8/2022), MD5-verified. VM C: 13.4 GB free after the session-103 cleanup (list `private-reference/probe98/cleanup/`; 15 VM files with no Mac copy and the save backups were kept). No probe staged.
- **VM state (session 101, 2026-12-08):** probe 97 done (`private-reference/probe97`: run97.log, edit97_jan30.bin, decrypted
  post-probe save `dec-post97/`; task pesprobe97). Live saves restored by restore97.ps1 to save-backup-pre-probe97 (= pre-probe95
  state; ML00000000 = 29/8/2022), MD5-verified. Lesson: the tracker-step breakpoint does not fire every calendar day (2-3 Feb were
  skipped), so date-triggered dumps must test "date >= target", not equality. No probe staged.
- **VM state (2026-12-08, session 100):** probes 95 / 96 done (`private-reference/probe95`, `probe96`; tasks pesprobe95 / pesprobe96 on the
  VM). Live saves equal `save-backup-pre-probe95` (all ML slots and SYSTEM00000000, MD5). Slot ML00000000 = 29/8/2022
  season-2 lineage (the save to use for January renewal probes; sim to late December without the debugger, or run a
  low-rate probe all the way). `save-backup-post-probe95\ML00000000` is the 4/2/2023 autosave, NOT 30 December.
  New scripts: `private-reference/t7/a7/msg101_scan.py`, `renew_cands.py`, `rng95.py`, `disasm_at.py`.
- **Tracked known failures:** none (`split_stage_e2e` passes since C16; no test carries the `known_failure` label).
- **Rules of thumb:** never build in `build-opt` while gates run there; run `src/tools/rebuild_names.sh` before gates when FINDINGS or
  seeds changed, and after a checkout or merge that touches seed files (a stale db fails `names_cover_findings`); the post-commit hook
  pushes HEAD (log `logs/autopush.log`), a merge commit does not trigger it: push master by hand after a merge and verify with
  `git ls-remote origin master`. Focused tests need absolute `PES_DATA` and `PES_PRIVATE`
  (`PES_DATA="/Users/Adam/Documents/pes2021/eFootball-PES-2021/eFootball PES 2021/Data" PES_PRIVATE=/Users/Adam/Documents/pes2021/private-reference`).
- **Decompilers:** IDA is the default reader (`src/tools/ida_query.py --platform win|ps4` on copies in `private-reference/ida-bench/db/`:
  `native.i64`, `ps4.i64`; MCP `ida-pro` through `ida_mcp_guard.py`); Ghidra for automation and second readings (CLAUDE.md "Decompilers").
  PS4 findings go to `db/seeds/ps4/functions.tsv` (three confidences); PS4-derived logic enters `src/game/` only with Windows corroboration.

## 2. Work queue (in order)

**Current order (session 129 on; updated 2026-12-15, user decision).** IA2 deadline cause -> user agent inbox (then its close) ->
user wake date on a branch (no promotion without approval) -> slot lookup consolidation and worktree cleanup -> settings coverage audit
(fresh session) -> T7 local items; I3b blocked on probe 103 V6 (section 1 "NEXT (session 129)"). Session 128 finished: PostDeal_B scope,
pre-check 2 / 0x12, run_validated_command, window field read, competing negotiations located.
Earlier: **(session 128 on).** IA2 findings -> pre-check 2 / 0x12 + run_validated_command -> window field +0x1674D94 -> settings audit.
Earlier: **(session 127 on).** UP1 -> IA2b (both done in session 127) -> settings audit -> T7 local items.
Match engine: its first step is guide 18.13 step 7 (review the enrichment findings, decide the static source and whether to reactivate
the parallel research session). Earlier: **(session 126 on; updated 2026-12-13, session 125).** Session 125: clean gate rerun SAME; I3b read, execution blocked on probe 103 V6; next I4 up to the answer, then integrated policies, settings audit, T7 (section 1 "NEXT (session 126)"). Earlier: **(session 124 on; updated 2026-12-13, session 123).** Session 123: FC1 merged, I2b merged (7c52d3d); next: the calendar correction (branch calendar-refill, promotion needs approval), FC1 rerun, I3, probe 103, I4 (section 1). Before that: I2b (generator), integrated audit steps IA2-IA5 as their prerequisites land. Path I stage I1 merged (967dd95); then I2
(generation), then I3 (CPU handling of an accepted offer, execution with the user as seller), I4 (counter-offers and later rounds).
Earlier: path L done (session 118, merged c4b2ab6); the renewal prune correction merged and promoted as C27e (4d39f1c). Earlier wording kept below. A7 user lifecycle, approved roadmap:
1. Path I (section 1 "NEXT (session 120)"): I1 done (session 119, 967dd95); I2 generation (with the eight seller-is-user
   functions), I3 completion of an accepted offer, I4 counter-offers. Path U (U1, U2a, U2c, U2d) done in sessions 107-114.
2. U2e done (session 116, merged 2120c57); path L done (session 118, merged c4b2ab6). Open: the "End negotiations" command (CloseSlot
   side effects), the UI term-edit layer (unread), path L's limits (section 3).
3. Before A7 closure: CloseSlot side effects and the "End negotiations" command (mandatory); the renewal option-vector VM capture
   (done: probe 102), the correction promoted as C27e (session 118). Also tracked: response ordering and the two fee fields.
4. Settings coverage audit (guide 18.12) after paths U, L, I and before S1b closure.
5. Then items 1-7 below (T7 stays off and unpromoted; B3, B7a, B10, S1d, B5 residuals; VM captures).
Item 0 below is history (sessions 96-108), kept for its decisions and reasoning; its "IN PROGRESS" item 4 is the A7 track now
continued by the order above.

0. **(History) Session 97 start: user decisions of 2026-12-07 (end of session 96), in this order.**
   1. **DONE (session 97).** C26b promoted: reproduction s97rep / s97repoff all SAME, merged 815ae00, post-merge s97pm / s97pmoff all
      SAME, FINDINGS "session 97", T7 assessment baseline line updated. Original instruction kept for reference:
      **C26b approved for promotion** (subject to the reproduction run). Run gates twice more: tag s97rep vs c26b candidates
      (first copy the s96c26b / s96c26boff files to c26b / c26boff refs, add `c26boff` to the scouting-off case in gates.sh) on the
      `c26b-leave` worktree build; every comparison must be SAME. Then: gates.sh default c26b; REFERENCE_PROVENANCE entry (c26do /
      c26dooff and older stay historical); merge `origin/c26b-leave` (575847b; clean against master); push by hand and verify with
      ls-remote; rebuild_names.sh; post-merge gates s97pm / s97pmoff vs c26b / c26boff (all SAME, ctest 133/133); update FINDINGS, the
      T7 assessment (baseline line) and this handoff; push. Approved: removal of the fitted Below(1000) leave draw and the two shortcut
      retire rules. Individual attribution of the ~2,800 downstream metric changes is not required.
      Wording: retirement decisions are **exact on the probe 47 switch** (815/815, end state, both modes; rule from the executable),
      supported indirectly at 2021 (20 left as free = probe 42); not "exact" in general. Youth placement and generator state remain
      unverified (rule, not RNG state).
   2. **DONE (tracked in section 3 and FINDINGS "session 97").** **Track explicitly** (residuals of C26b, in section 3): FUN_140F17080 and the state-3 overage youth departure (read as part of T7
      A1); dword +0x158 and +0x140 bits 30-31 (semantics and consumers first; do not add fields only to mirror the record layout); an
      independent check of the winter club-less release (VM queue candidate).
   3. **DONE (session 97)**: results in the T7 assessment (A3, A4, history) and FINDINGS "session 97". Open from it (no action
      without a lead): January permanent / free deals further from the game than on C25; five-season club-less under-21 growth
      (needs multi-season game evidence, VM/FL27). Original instruction: **T7 rebase on C26b:** re-run the agents-on standard and idle audits, the transfer-window metrics and the A3 multi-seed spread
      (10 seeds, five seasons; at most two heavy jobs at once, in pairs in the background). Compare with the C25-based results
      (sessions 88-94; `docs/t7-promotion-assessment-2026-12-05.md`). With agents on the departures already went through
      player_leaves before C26b, so the expected sources of difference are the YouthPath decision loops and the winter leavers.
      Attribute improvements / regressions to the corrected lifecycle. No tuning to the new distributions. Update A1-A8.
   4. **(A7 track; superseded as a status by "Current order" above.)** User decisions 2026-12-08 (session 98): investigation order approved: (1) member vtable
      operations, (2) status writers and transition table, (3) HasPlayerWithStatus and the three tracker lists, (4) persistence and
      save/load, (5) January multi-seed (newly approved, DONE) and free-pool accounting alongside, (6) A8/FL27 and remaining A1.
      Static first; targeted VM probes where static reading cannot settle behaviour (e.g. a save inside an open write scope). Port the
      transaction semantics in clean C++ (committed state, read snapshots, working copies), not the pointer/refcount layout; keep it
      reusable for the coach contracts (S1e), no coach behaviour now. Free-pool accounting must separate reconstruction-only
      measurements, vanilla PES 2021 runtime evidence and FL27 evidence (FL27 cannot establish vanilla fidelity). January shortfall is
      *suspected*, not established (one game run). No tuning.
      **Done (session 98; FINDINGS "session 98" bullets, notes `private-reference/t7/a7/notes.md` "Session 98 reads"):** (1) versioned
      members: ModeObject member list, read / write copies, commit at the close of the outermost write scope (message dispatch, daily
      component blocks), status and PlayerContract / TeamContract payloads (+0xD0/+0xD8/+0xE0) the same scheme, Ghidra-corroborated;
      misnamed "day hook" seeds renamed. (2) every status store scanned: values 2-7 constant, 1 at ContractStation registration;
      writer table per value in the notes; 1 -> {1, 2, 3} decided by ComAgent_AnswerOffer (read: 2 on Offer_Check failure or counter limit, 3 on three refusal tests, 1 after one Below(100)). (3) HasPlayerWithStatus skips 2
      itself; tracker lists = 3 x index vectors of contract handles; tracker daily step outlined; MLMode_DailyComponentsStep order with
      scopes (user tracker block first, agents third, TransferManager_RunDueDeals fifth). Corroboration: Ghidra second reading of the core
      transaction functions agrees with IDA; TeamContract payload uses the same scheme (48 bytes); status commits before payload.
      Stale snapshots: no writer stores inside its own read scope except 0x140EFC120, which reads nothing between commit and EndRead;
      read scopes held by callers across a dispatch are NOT checked (decides whether the port needs snapshot copies; 10.7 of guide v5
      requires observable semantics only). (5) January 10 seeds: free 58-68, loan 169-195, perm 192-230; game 72/205/244 above all: a suspected
      systematic shortfall, not established (one game run); leads to attribute first: the A7 user-club skip and the A1 unread paths.
      **Done (session 99; FINDINGS "session 99", notes "Session 99 reads", seeds a7s99):** (2) writer conditions for 1, 2 (tracker
      CloseSlot), 3 and 7; tracker daily-step rule (status 5 -> slot emptied; status 2 past date -> close; second date passed and no 4
      -> close + message 118); readings 1 open, 2 closed without deal, 3 refused, 4 agreed, 7 ended/superseded (names guess).
      Session 99 later: statuses 5 (in force) and 6 (withdrawn), station unregistration by id (all rounds, deferred to the message
      date), tracker boundaries, insertion (AddNegotiation), identity (first contract handle / station id; indices transient),
      DailyStepFirst (list 2 renewals, guess), the local list unused (assembly).
      Session 99 (4) persistence static part: no serializer for contracts; save blob = per-player records with contract dates;
      reload behaviour unknown -> VM queue row 22. A7 stage 1 criteria `docs/a7-stage1-tracker-2026-12-09.md` (tracker, station,
      persistence, no producers); pes-porter implementing in a worktree branch (check `git branch -r`), then gates vs c26b / c26boff
      (C3: METRICS/LOG/STEPS SAME, STATE only new hash parts) before merge.
      **Stage 1 merged** (master 0d82852, save v16; post-merge gates s99pm / s99pmoff all SAME, ctest 134/134).
      **Stage 2a merged** (master 89dd632): tracker / station once per calendar date; gates all SAME. Renewal creator
      sub_140EFFCD0 outlined (notes "Session 99 (end)"): draws Below(100) per contract option -> renewals change the baseline.
      **Session 100 (2026-12-08):** renewal creation read completely (creator, four option probabilities and values,
      term, end date, commit to list 2, DailyStepFirst score; notes "Session 100 reads"). Draft criteria
      `docs/a7-renewals-criteria-2026-12-08.md`, now **BLOCKED**: probe 51 (game) shows message 101 on 2023-01-01, counts
      (2, 3), and exactly 5 user players with contracts ending within 365 days. Two were renewed by 2023-02-01, with end
      dates matching the creator rule exactly. So requests do not just lapse. The user does not remember answering in the UI.
      Found statically: sub_140F04540 accepts list-2 renewals automatically on event-5/8 days (31 Aug / 31 Jan). It calls
      AnswerNegotiation(…, 2) and SdComponent_PostDeal_B (status 4) when EditData +0x1795DBC == 0 and byte +0x181ED29 == 0.
      Fits probe 51: accepted 31 Jan, in force on 1 Feb.
      **Probes 95 / 96 (VM, 29/8/2022 save; notes "Session 100: probes 95 and 96") resolved the contradiction.** On 1 Jan
      2023, 4 requests were made, with 5, 4, 4 and 4 draws (= 4 + hits; draw values logged as test vectors). Each request
      reaches the tracker with a second round {kind 2, A = 1 Jan, B = 31 Jan}, added by an unidentified 0x10C0006 listener
      before UserClubAgentComponent's handler (sub_140FAB010 -> AddNegotiation). So D cannot fire before 1 Feb. On 31 Jan,
      sub_140F04540 accepted all four. Gate fields were 0 / 0.
      **Session-100 next list (all DONE in session 101, kept for reference):** (1) identify the kind-2 round writer (static first; else a short probe arming sub_140F0EF50 during the
      creator hit). (2) SdComponent_PostDeal_B list-2 path, AnswerNegotiation(2), gate field meaning. (3) PlayerContract
      activation apply (new end, wage, value). (4) Check the HandleSet100 seed offset (+0x1674E90 vs decompile 0x1674D90).
      (5) Rewrite criteria sections 1.6, 2, 4 and 5 from the observed lifecycle, then implement and run gates; stop for
      baseline approval. Live VM saves are restored and verified against save-backup-pre-probe95.
      **Session 101 (2026-12-08): renewal lifecycle settled, stage 2b implemented, gates running.** Probe 97 (VM, 29/8/2022 ->
      21 Feb 2023; saves restored, MD5) plus assembly: the 31 Jan round is the player's answer inside the commit; ComAgent_AnswerGuard
      fires (entry state 1), AnswerOffer returns 3 with **no draw**; UserClubTracker_AcceptRenewals accepts status 3 on 31 Jan;
      TransferManager_ExecuteDeal writes end (watchpoint-confirmed), wage, +0x144 bit 30 the same day. Criteria rewritten
      (`docs/a7-renewals-criteria-2026-12-08.md`, approved-for-implementation by the session-101 instruction). Offset check: two hex
      slips (HandleSet100 block +0x1674D90; event-31 walk +0x1675D34), corrected. Probe 51 vs 95-97 = different lineages (criteria s3).
      pes-porter built stage 2b (`src/game/ml/user_renewal.{h,cpp}`, save v17, MlOptions::user_renewals); the p296 vector failed until
      the kind-2 option line gate was found by a pesemu run of the game's probability functions (FINDINGS). Branch
      **`a7-stage2b-renewals-r2`** (cb46413; the old `a7-stage2b-renewals` ce82f55 is a pre-rebase copy, ignore), worktree
      `.claude/worktrees/agent-aa9faaac2ff55b7f6` (build-opt, exe symlink). Audit: renewals on by default, PES_AUDIT_NO_RENEWALS=1 = C26b.
      (Superseded: the proposal `docs/a7-renewals-baseline-proposal-2026-12-08.md` was approved conditionally and C27 promoted in
      session 102; the session-101 text below is history.) Gates (`private-reference/remediation/run_s101.sh`, log run_s101.log): s101r vs c26b, s101roff vs c26boff, s101n (renewals off)
      vs c26b (must be all SAME). **Next:** read the gate results; attribute the first divergence (expected first 1 Jan with requests);
      collect requests / hits / accepted / end and wage changes / expiries avoided per season from the step trace; write the baseline
      proposal (`docs/a7-renewals-baseline-proposal-2026-12-08.md`) and **stop for approval**. Do not merge before approval. Port rows:
      branch `db/seeds/ports/a7s2b.tsv`. Residuals: criteria section 6.
      **DONE (session 102): C27 promoted** (master a2ddbf5; FINDINGS "session 102"). Next: the A7 roadmap order and status in section 1
      ("Session 102 later"); after it A8 / FL27 C1 and remaining A1. The season switch's fallback regen add without a squad check is T15
      in the S1c queue.
      **User decision (end of session 101, 2026-12-08): C27 conditionally approved.** First resolve the scouting-off idle failure
      dup_player_12c_set_without_club (p10286, age 16, CPU club 1218 at 40 / 39, from 2023-02-07): reproduce it, log the port caller (date,
      stack), read that caller and the game's full-squad handling (MLTransfer_Player_AddToTeam / Team_Squad_AddPlayer 40 cap, write
      order of roster and +0x12C). If the game rejects, redirects or postpones the add: fix it in its own commit (prefer the caller's guard
      over changing shared roster_add, unless the game's AddToTeam skips the slot write on refusal). No cap increase, no suppression,
      no speculative fallback. Tests: squads of 39 / 40, rejected and successful adds, membership vs roster consistency, caller side
      effects. Verify no RNG change and no unrelated behaviour change. Then the full gates: standard and idle, scouting on and off, plus
      renewals-off runs. Attribute every difference (roster fix vs renewals vs metric keys). If clean: promote C27 (reproduction run,
      c27 / c27off references, MlOptions::user_renewals default on, save v17 confirmed, merge a7-stage2b-renewals-r2, push and verify),
      update FINDINGS and the handoff, keep C26b references, keep renewal residuals at their confidence. **No further approval needed under
      those conditions.** If the game behaviour stays ambiguous (e.g. the game itself leaves +0x12C set) or another structural failure
      appears: stop and report. T7 stays off. After promotion: continue the A7 roadmap.
      Earlier plan kept for reference: finish the renewal reads (sub_140EFFCD0 lines 346-464, 0x140F0B060, 0x140EEDD80,
      0x140EE7740, option classes, AddNegotiation list-2 branch), write renewal criteria (eligibility, term, wage, options, statuses, activation, expiry,
      persistence, idle/scripted user rule), implement, gates, stop for baseline approval;
      **Renewal instructions (user, end of session 99; agreed with these caveats):** establish eligibility, initiation, terms,
      option generation, RNG ranges and consumption order (unconditional vs conditional draws), transitions, activation dates,
      financial effects, persistence. Tests: automatic and user-initiated paths separately (UI caller sub_140CC4450, a3 = 0, no
      draws, options copied: scripted user command only), boundary dates, rejected / expired renewals, repeated rounds,
      save/resume. Keep renewals attributable apart from later A7 work. Caveats to settle first: (a) the automatic path looks like
      player-initiated requests the user must answer: read what a lapsed request leads to and how the port ends user-club
      contracts today, before classifying any idle-audit roster change (11/18 invariant) as regression or game behaviour;
      (b) read the activation apply functions (0x140F56C20 / 0x140F56F30 / 0x140F56460 / 0x140F565A0) for wages and the new
      contract end, sharing code with S1e / T7 where it overlaps; (c) calendar event 6's date, the team-condition-fails branch
      (set only, counted in message 101), message 101 / 118 / 109 contents stay tracked unless read; (d) look for existing captures
      with the draw count on the event-6 day, else queue a VM row; label the rule static plus internal tests otherwise. Baseline
      proposal: first behavioural and RNG divergence from C26b attributed to renewals; standard and idle five-season audits,
      scouting on and off; renewal counts, durations, wage changes, expired contracts, squad retention; new invariant failures;
      game evidence vs internal tests separated; historical references kept. No suppression of game draws, no fitting. Stop for
      approval before promoting; C26b authoritative until then. read the
      list-2 branch of AddNegotiation and DailyStepFirst's helpers (0x140EFFCD0, 0x140F0B060); then producers one at a time with
      criteria (renewals first); (2b) caller-held read scopes across a dispatch (stale-snapshot question); (4) contract and tracker
      save/load (does a save run inside an open scope? static first, VM watchpoint on the +0xB0 pointer at save time if unresolved); free-pool accounting (three evidence classes); then A8 / FL27 static audit C1
      and five-season runs, remaining A1 (YouthPath refused offer, PostPlayerLeaves countdown, FUN_140F17080: also January leads), VM
      queue preparation. No T7 promotion or host-default change without approval. No further planning confirmation needed.

   **Session 96 state.** C26b implemented: branch `c26b-leave` 575847b, report
   `docs/c26b-leave-operation-2026-12-07.md` (probe 47 per record: 815/815 regen status, 23/23 unreplaced fields, 24/24 other resets,
   agents off and on; gates vs c26do / c26dooff: ctest 133/133, first divergence STEP 50 = 2021-07-01 switch, 2021 left-as-free 20 =
   the game's probe 42 count, standard audit loses club_roster_below_18). On approval: proposed refs c26b / c26boff = s96c26b /
   s96c26boff files (approved, see item 0.1 above).
   Session 96 done: C26a promoted; days-out (C26do) approved, tests extended, reproduced, merged 4020d7b; f149 single store merged
   04af897 (no behaviour change). Older decision list follows.

   **User decisions of 2026-12-07 (end of session 95), in this order.** Session 96: item 1 DONE; item 2 DONE (C26do); item 3 (C26b)
   implemented, awaiting approval. Earlier note: item 2 implemented, **awaiting
   approval** (branch `c26-daysout` 8372c9d, report `docs/c26-days-out-2026-12-07.md`: gates vs c26a / c26aoff SAME except the
   scouting-on idle state, attributed to three injured user players skipping training on 12 days; proposed refs c26do / c26dooff =
   the s96do / s96dooff files, reproduce once before promotion). Next without approval: item 4 (A7 bounded reads: started session 96, tracker entries are PlayerContract /
   TeamContract negotiations, status rule of HasPlayerWithStatus read; open: status writers and meanings, the three lists, save path;
   `private-reference/t7/a7/notes.md` "Session 96 reads"), item 5 (FL27 C1).
   C26b waits for the days-out decision.
   1. **C26a approved for promotion.** Remove the untracked exe symlink in `.claude/worktrees/c26a`; merge `origin/c26a-loan-bit`
      (e8ed8f4); push master by hand and verify with ls-remote; `rebuild_names.sh`; run the post-merge standard and idle gates; create
      c26a / c26aoff references and check they reproduce exactly (run the gates twice). Keep C25 / c25off as historical references.
      Record reference provenance (`REFERENCE_PROVENANCE.md`), save version 13, and that versions <= 12 stay unsupported. Make c26a
      the gates.sh default baseline (it takes the baseline as an argument; update the default and docs). Update FINDINGS, the T7
      assessment, this handoff; commit and push. Add to the VM queue: post-match draw count and morale after loan returns (does not
      block). Individual attribution of the ~2,700 downstream metric changes is not required; keep confirmed first divergence
      separate from observed downstream differences.
   2. **Days-out single store, before C26b** (agreed order): the game has one byte (+0x148 byte 0); hold it once, same argument as
      C26a. Audit injury updates, recovery, user training, user growth, loader, save/load. Targeted injured-player tests (loaded
      injured; injured later). Own gates vs c26a / c26aoff and its own baseline proposal: **stop for approval**. Runtime check of
      injury / recovery semantics goes to the VM queue and does not block the single-store change.
   3. **C26b** on the approved baseline after days-out: the full leave operation (bits 29-30 countdown, f149 / wage fields, days-out
      byte, dword +0x158, the development-phase byte at +0x150) for every relevant departure, agents on and off; regen selection by the
      YouthPath count from the switch report (no fitting to probe 47). Separate in the report: fields the leave operation clears
      (executable), fields the youth step changes afterwards (countdown), fields seen only in the dump. Probe 47 is a post-switch
      snapshot: per-record tests check the end state of all 815 (792 regens, 23 unreplaced), not intermediate effects. Gates vs
      c26a / c26aoff, attribute material differences: **stop for approval**.
   4. **A7 architecture approved** (UserClubTracker + narrow command interface; no further general scope approval). Do the remaining
      bounded reads (scope doc section 4) before fixing the data layout. Requirements: list meanings, capacities, status values and
      lifecycle from executable evidence (no invented enums or negotiation rules); one authoritative store per field; tracker and
      pending negotiations in save/load, state hash and continuation tests; command validation, ordering, invalid-command behaviour;
      completed deals never partially update finances, contracts, squad or tracker, unless the executable shows the game does (then
      keep the game's behaviour and record the exception); scripted user decisions for headless runs; simulation independent of UI;
      scouting / player-event / retirement / training consumers move to the tracker as semantics are established; messaging and news
      to S1d, club-change lifecycle to S1e. Stages: tracker + persistence first, then offer / negotiation paths, each with written
      criteria. Do not enable unsupported user-facing behaviour. Event-8 rule stays probable (one existing draw, no extra user draw).
      A stage whose standard, idle and step outputs equal the baseline apart from the state hash and save version counts as no
      behavioural change (no baseline approval); otherwise stop. Stop also for material departures from the approved architecture.
   5. **FL27 / T7:** continue the static audit C1, criteria and five-season runs; keep the CPK precedence qualification open. Continue
      A1 and consolidate the VM queue. Re-establish T7 results on the corrected baseline after C26b (C25 results are not current). No
      T7 promotion or host default change without approval.

   **Session 95 (2026-12-07) state.** Approved: C26a and C26b as separate corrections (not tied to T7).
   - **C26a** (loan bit held once in f14a; save v13): branch `c26a-loan-bit` (e8ed8f4, worktree `.claude/worktrees/c26a` with an
     untracked symlink to the game install for `pesemu_relocated`), gates c26a / c26aoff clean (131/131, audits exit 0, first
     divergence STEP 53). Report `docs/c26a-loan-bit-2026-12-07.md`. Approved at end of session 95 (see above).
   - **C26b** (full leave operation in both modes, regens by YouthPath count): static read done (`private-reference/c26b/notes.md`,
     FINDINGS session 95 later). Implement only after C26a approval, on the C26a baseline; per-record probe 47 tests (815 / 792 / 23).
   - **Days-out defect:** recorded (FINDINGS); propose separately.
   - **A7 scope** `docs/t7-a7-scope-2026-12-07.md`: approved (item 0.4). Event-8 rule assembly-corroborated (probable).
   - **FL27:** acceptance criteria `docs/fl27-acceptance-criteria-2026-12-07.md`; precedence recorded in `private-reference/fl27/README.md`.
     Next: static audit C1, then the offline season-switch start and the five-season runs (agents on / off).
   - Tools: `PES_AUDIT_STEPSTATE` / extended `PES_AUDIT_PLAYERS` dumps (audit_core.cpp); `private-reference/t7/release_attr/` scripts.

1. **T7 (CPU agents, `MlOptions::agent_transfers`, default off, not promoted).** Criteria A1-A8 approved with amendments 2026-12-07;
   status table: `docs/t7-promotion-assessment-2026-12-05.md` section 2. Session 94: residuals re-established on C25 (agents-on runs
   byte-identical to sessions 88-89); late July fixed (flagged club-less records freed at the switch, agents on only; 18-26 July free
   127 vs the game's 113, was 63); A3 10-seed spread 90-115 (game inside; provisional, our variability only); A4 agents-on idle audit
   passing (no new invariant category).
   - **Next: A7** static read of the user-club tracker component and the offer lifecycle (incoming bids, user offers, renewals, expiry,
     execution), notes `private-reference/t7/a7/notes.md` (12 decompiles done: ContractLength user rule read; Offer_Check's ML user
     branch needs tracker state not in the World). A7 scope document approved (item 0.4).
   - **A8 FL27 fixture:** `private-reference/fl27/README.md` (database copied and hashed, all tables parse, fits v1.01.00 capacities,
     construct valid without first-season fixtures). Next: vanilla-assumption audit (start from `docs/ml-constructor-plan-2026-11-20.md`
     section 12), then the start state. **Stop for review** before substantial loader changes.
   - **Decisions pending (asked 2026-12-07):** (a) unconditional club-less release (branch `s94-release-uncond`): NOT neutral with
     agents off (C25/c25off diverge from the 2021 build: player hash, wages; draws equal to STEP 716) - attribute and propose as a
     baseline correction, or keep agents-on only until promotion; (b) FL27 start state: start at a season switch (offline, preferred
     after the audit) or one EditData dump of a fresh FL27 career on the VM (FL_2027.exe is not the pinned exe).
   - Other open: A1 unread paths (YouthPath refused-offer, PostPlayerLeaves countdown, FUN_140F5D270 default, the age-20 youth-list
     records' pre-build release); A2 probe 73 behavioural only (generator state not captured); A6 club lists after a load (shortcut);
     January permanent deals 219 vs 244 (bounded, only with a concrete lead); consolidate the T7 VM captures (independent game runs for
     A3, club lists, January passes) before asking for VM time; final agents-on gate comparison and promotion recommendation.
2. **B3 residuals (scouting wired behind `MlOptions::scout_day`, host default off):** the season start writer at a switch, the gate date
   branch, +0x17B5788 high bits, career-load scout initialisation, user-club negotiations/offers (A7). Uncaptured Step cases: grades 7/8,
   a preference rejection, a kept tier-1 player, the R shuffle with n > 1. Notes `private-reference/b3/notes.md`.
3. **B7a residuals:** about 95 objective classes static-only (no capture activity); pending rename check of
   `OwnerObjective_NextMatch_GetRegulationKind` 0x140ED6CE0 (returns a regulation id, not a kind; behaviour already correct).
4. **B10 residuals:** D2b gates 1, 2, 18-21 unsupported (tracked, `private-reference/b10/notes.md`; assess before playable ML); OPEN-1
   tie order deferred (user accepted); mid-season joiners; the match term (needs ME's result record). U9 (DailyPointsRoll, merged
   2026-12-07) residuals, see section 3.
5. **S1d:** the event-0x19 keep purge (needs ML_DayDriver's r13d and cStack_7c7) and message 0x1B's own free are outstanding; do not
   infer them (`private-reference/s1d/notes.md`).
6. **B5:** reg 131 refill (L); C2 (European play-off held clubs) deferred to VM queue row 15.
7. **VM captures:** rows not staged in `docs/vm-capture-queue.md` (3, 5, 7, 8, 10, 11, 14-18). The user is at the VM when needed;
   probes via `src/tools/vm.sh` (Unraid VM), restore saves after each probe.

## 3. Outstanding limitations of recent work (keep explicit)

- **Session 128 later limits.** UP2: static, probable (Windows decompile + asm; no capture, no PS4 pair). Exchange players fail closed
  in commands 2 / 3 (the port has no producer); command 2 needs known tracker entries for the fee cap (dump-loaded Worlds: Unsupported);
  the three older `slot_team_contract` copies (identity round, user_answer.cpp / player_event_pick.cpp) are not replaced by
  `slot_round_contract` yet (their call offsets unread). +0x1674D94: writers located by displacement / immediate scans (helpers receiving
  the block pointer not followed); 0x140FA80B0's caller and payload unread; not ported (2026-12-15: approved to implement on a branch once all writers are established; promotion needs approval). The port's
  window-status issue "event 9 ... needs +0x1674D94" is over-cautious for dates other than today (x336 re-offer Unsupported in IA2 mixed);
  correcting it changes the idle LOG. Competing negotiations: the user agent's inbox semantics unread, no port. The +0x1674D94 /
  deadline cause of the IA2 "no status-2 day within 366 days" failures is open (likely no next-season user fixture with the August-start
  flag; unconfirmed).
- **Session 128 limits.** PostDeal_B scope: static, probable (no capture); where the game closes competing negotiations for a player who
  joined the user club (other slots, CPU agent lists) is unread, the port leaves them to expiry; command 3 with a slot contract not at
  3 / 4 after the answers is Unsupported (the game's partial outcome, answers committed and PostDeal_B skipped, is not ported).
  Pre-check 2 / 0x12: reads started only (notes "Session 128 reads").
- **Session 127 limits.** UP1: static, probable, no capture; covers new offers and command 3 only (2, 0x12 and the rest Unsupported); the
  UI's contract argument for command 3 is a guess (the slot's contracts); a loan offer for a player without a contract fails closed;
  codes 19 / 21 need EditData +0x1795DBC (meaning unread); the Become a Legend term of the squad count is omitted. IA2b: almost all
  `mixed` counts are post-boundary (accept offer reaches I3b on 2020-07-30); failed actions are not retried (PES_IA2_RETRY=1 restores it);
  the exercise refusal "another TeamContract negotiation with the same seller" and the loan re-offer with an enabled buy-out stay
  Unsupported; one 5 -> 2 renewal close under daily retries is unexplained (section 1 item 3b).
- **Session 126 limits.** I4 / I4b: an agreement on an incoming offer stops at the I3b boundary (no execution); RunDealStep's status 2
  (OnCounterOffer) / 3-4 (ProcessDeal) branches for kind-2 rounds and the list-4 upsert of later rounds are not ported; the counter's
  fee cap needs tracker entries (dump-loaded Worlds fail closed). IA2a: the UI pre-check is not ported (a purchase can execute into a
  full squad; the script avoids it); the `purchases` scenario gives the constructed career an empty scout block (audit fixture);
  `incoming_counter` reaches the I3b boundary on 2020-07-17, so most of its counts are post-boundary (internal stability only); 42
  post-boundary list-1 re-offers fail on "round deadline not computable" (cause not logged); executions are counted from 0x10C0015
  messages (preseason window-day moves not seen); `ScriptState::last_offer_week` is not carried across a process restart. PS4
  reference: no from-scratch rebuild procedure (section 1 item 4); the refresh in `rebuild_names.sh` needs the enrich venv and
  `private-reference/enrichment/ps4_work.sqlite` (skipped with a message otherwise).
- **Session 125 limits.** I3b: no code; the accepted incoming offer still stops at `first_unsupported` after the user's answer. The
  static chain (FINDINGS "session 125") and probe 101 disagree on whether the CPU answers its own kind-1 rounds; the incoming PC was never
  captured. H1 (agent lists 0..3 not saved) unverified. I4 draft builder for list-1 slots unread.
- **Session 124 limits.** Calendar: the nine even-year 0x15 / 0x16 stops are probable (no runtime capture; VM evidence plan: a stop on
  25 May 2022 from a save dated before it, probe 103 cannot reach it from the 29/8/2022 save); the manager-changed-club refill
  (ML_DayStep_Outer, EditData +0x1795D24) is an S1e requirement. I3: list 4 keeps the posted copy (RunDealStep's upsert unported, I3b),
  the user club is recorded at posting (S1e manager moves), synchronous 0x10C0014 dispatch is probable (probe 103 V5), the sale-object
  test is taken as live; an accepted incoming offer stays registered (owned by list 4) until I3b executes it.
- **Session 123 limits.** I2b: (1) the generator runs only with `MlOptions::player_event_offers` (off by default; audits
  `PES_AUDIT_OFFERS=1`) and only on Worlds whose entries are known; (2) the independent scheduler's place (after the player-event block,
  before the station blocks) and T7's later flush on window days are provisional (criteria 8.1 item 5); a queued entry waits for the
  next flush on a T7 window day T7 does not run (January days other than the switch); (3) the PlayerSearch sale object is taken as
  alive; contract groups (qword_1436FCC88) not modelled beyond one PassDeal; manager message 63 not posted; the generator's second
  hold test not ported (unreachable); OnMatured's `today - 1` on the no-leap table is a guess; (4) T7's flush reports no DealsReport
  (its message-46 posts are not in the day report: audits count them through `offers_posted`); (5) the incoming transfers'
  PlayerContracts stay registered (I1 deviation): station `unreferenced` grows about one per transfer offer (I3). FC1: the idle policy
  issues no user transfers / loans / buy-outs (IA2 needed); FC1's references `fc1` predate the calendar correction (no renewals). Calendar:
  not promoted (branch only); the manager-moved refill site cannot fire; DayDriver's PS4 twin unconfirmed; the yesterday test
  (FUN_140F2D6F0) ported as the dated previous day, unread. Worktree gate runs must set `PESRECOMP_PY` (else `pesemu_relocated` skips).

- **I2a-0 (session 122) limits:** (1) the gates and both audits start from dumps (entries unknown), so the new paths (setup entries,
  handlers, apply step, renewal walk over entries, entry fee cap) run only in `user_entries_test` and constructed careers; an
  integrated-audit step on a constructed career is proposed (user decision). (2) Not modelled: the session-start top-up
  (0x140F087B0), AddSlot's 40-slot table, the job change's second setup call, ContractOption_LoadFromSave, contract kinds 2 / 3.
  (3) Dump-loaded Worlds: the apply step is skipped (the pre-122 shortcut) and the fee cap of a squad player stays unsupported. (4) The
  apply step is a Windows-only reading (no PS4 twin located); probe 98 is one snapshot, no capture of the handlers or the apply step.
  (5) The renewal acceptance's "has a tracker entry" test uses the live entry when known (the 40-slot table stands for it otherwise).

- Session 121: the user squad's tracker-entry contracts (their offer value = UserOffer_FeeCap of a squad player not on loan) are not held; offer_fee_cap returns nullopt there. Blocks an exact record value +0x24, the valuation and the club pick's fee filter (I2a-0). Probe 46 holds no RNG state: the pick's draws cannot be replayed from it (candidate-set checks only).
- Integrated audit IA1 (session 120; `docs/integrated-audit-criteria-2026-12-12.md`): the club pick (PickClubs) is not ported, so every
  roll hit is kept and none of its draws is taken (the stream leaves the game's after the first hit); manager lists of types 1, 2, 4,
  5, 6, 10, 11, 12, 14, 17, 20, the matured-record map, the lineup cancel and the tracker gate keep their defaults (reported per step);
  manager lists 8 / 9 / 13 read only the dump's recorded user matches (the model's matches have no ratings); the pending list starts
  empty (assumption: the probe 38 dump does not carry it); player events run once per stop (per-date shortcut); `matured` is set on the
  hit, not on offer registration (I2b). The `ia1` references are a regression record, not original-game evidence.

- Path I stage I1 (session 119; criteria section 5): no generator yet (I2; the caller supplies the offer terms); an accepted incoming
  offer posts the reply round and marks `first_unsupported` instead of executing (I3); the PlayerContract of an incoming transfer stays
  registered (the game's release from the CPU agent's store is unread); messages 82 / 83 and the follow-up sub_140F06470 after a list-1
  insertion are not reported; command 2 searches list 1 only (`shortcut:`); the tracker step's handle-set removal stays
  PlayerContract-only (TeamContract handle unread); AddNegotiation's list-0 "buyer is the user club -> nothing" branch not added.

- C26b (promoted 2026-12-07, session 97; residuals, each tracked): the state-3 overage youth leave (FUN_140F17080) is not ported (those
  records retire by the age rule; session 99: it also posts the user-move message 0x10C0015 -> status 7, examine with A1 for youth
  departures and free-pool counts); dword +0x158 and +0x140 bits 30-31 are not modelled; the winter club-less release gate (user club
  IccEligible == 0) is the summer reading applied to argument 0, without a winter per-record game check. Decisions exact on the probe
  47 switch only; placement draws are the game's rule, not verified generator state.
- Outstanding investigations (user decision 2026-12-12, not completed in session 116): (a) response ordering: probe 101 observed day-step
  answers player before club and submit-time answers club before player; the port reproduces both orders, but why the day step orders
  them that way (agent list order) was not read statically; (b) TeamContract payload +0xC / +0x10: equal in every probe 101 contract,
  the "first fee" reading of +0xC is still a guess; needs a case where they differ (static writer read or a capture). (c) Renewal option
  prune: VM capture scheduled (section 2). (d) CloseSlot side effects ("End negotiations"): mandatory before A7 closure.
- U2e (merged 2026-12-12, session 116; behavioural, static, probable; probe 101 agrees for one run): the option prune ported for user
  drafts only (bonus value 0, default ResellOption); the BuyOutOption prune added in path L (session 118); renewal contracts hold no
  option since C27e (session 118, probe 102); formerly renewal options not pruned
  (probe 102 confirmed the game prunes them all: correction and promotion proposal pending approval; shortcut comment in user_renewal.cpp); the UI flag (status byte +2) is implied by a user-given value;
  the counter's bonus add is static (no capture of a player counter with the add branch); payload copy of options taken as full.
- Path L (merged 2026-12-12, session 118; behavioural, static, probable; probe 102 = outcome check of one run): the game re-registers an
  activated loan contract as a squad entry (new id) and empties its slot; the port keeps the activated contract (apply step not
  ported), so the exercise fails closed until the loan contract is in force and its slot cleared, and contract ids differ from the
  game's. The +24 anchor reaches only the exercise's synchronous answer (not stored in Negotiation). Refused exercises, the queued
  (mode-1) exercise and expiry are static only. Re-offer of a loan with an enabled buy-out refused; an unenabled one re-offered without
  the option (guess). Not ported, reported: 0x10C0017 listeners, the loan TeamContract's end, ContractStation_PostDeal_C/_A's
  unregistration of non-status-4 ids (pre-existing).
- U2d (merged 2026-12-11, session 114; behavioural, static, probable; no capture of a reply or second round): the user's term edits are
  command input (UI edit layer unread; a fee edit writes fee_first and fee: guess); Contract_OptionIsFixed's byte held since U2e; a re-offer while a round waits for the CPU, exchange players and a loan without a BuyOutOption in its
  rounds fail closed. Probe 101 (session 115): re-offer and accept paths observed (outcome compatible, re-offer draws exact on the
  port's world); "End negotiations" = UserClubTracker_CloseSlot from the UI (not ported as a command); options: see U2e (the port's
  drafts hold value-0 options the game drops). No second counter captured.
- U2c (merged 2026-12-11, session 113; behavioural, static, probable; draws not captured, probe 100 outcome compatibility only):
  answered by the user since U2d. The player counter's bonus-kind choice ported in U2e. Not ported: answer kind 2 (unread score; unreachable from path U). ContractStation_Step's kind-2-round side effects are unread;
  the payload copy is taken as full (probable).
- U2a (merged 2026-12-11, session 112; behavioural, static, probable; no runtime replay of the draws): counter-offers are generated
  since U2c (session 113), later rounds answered since U2d (session 114);
  negotiations the port cannot evaluate (exchange players, a previous contract no longer registered) fail closed and set `first_unsupported` (RNG and negotiation state not the game's from there);
  under Option A the tracker's ordinary expiry still closes such slots after date B, beyond the equivalence boundary. Provisional:
  the daily send's position among run_day blocks 5..8, the league-class rank (+4 = position + 1), the posted round date, the sale
  object. Probe 100 is outcome compatibility only. No mid-day save support (a day's answers are one pass).
- U9 (merged 2026-12-07, implemented with residuals; not exact, not runtime-verified as a whole): progress accumulation below 40
  (draws taken, progress unchanged); its inputs, entry bytes +8..+0x15 and match minutes; the Notify history append; no runtime check
  of the eligible-player list, the Below(n) selection draw and the style change; 8 of probe 81 leg B's 30 DailyStep spans (weekly
  young-roll days) not attributed draw by draw; the august_start scheduling shortcut (`ml_day.cpp` step 3, `shortcut:` comment).
- B10b kind (C25): DefaultKind's 30 (record missing) not modelled (unreachable behind KindGate);
  user-selected kinds >= 0x16 have no capture coverage (the game resets the kind wherever InitTraining runs; the port does the same,
  only there); PS4 eboot patch identity unresolved (game-version string 1.00.00; user: v1.08 or v1.03); no Windows static reading of
  DefaultKind / DefaultKindHelper (relocated bodies, not allowlisted).
- A7 stage 2b renewals (session 101, merged as C27 in session 102, master a2ddbf5): game-exact for the creator draws (8 vectors), selection, end dates,
  answer and 31 Jan acceptance; wage write and +0x144 bit 30 static (bit 30 not held); offer value not computed; option consumers,
  gate-field meanings, entry-state-3 writer, handle-set readers unread; acceptance-probability model read in outline, not ported (not
  on the automatic path); UI path unsupported; tracker step runs every calendar date in the port while the game skipped some (probes
  96 / 97; harmless for 1 Jan / 31 Jan, both observed). Criteria section 6.
- A7 (sessions 98-99): every reading is static (IDA decompile, assembly scans, Ghidra second reading on the core functions); no runtime
  capture; probable at most; status names provisional; caller-held read scopes checked statically in session 102 (no observable snapshot on
  ported paths; 17 unported functions to check when ported); game save/load of negotiations unknown
  (VM row 22). Stage 1 / 2a port (master 89dd632, user_tracker.{h,cpp}): no producers; shortcuts marked in code: scouting, agents and
  deal execution still once per stop (tracker / station per date), free-list order guessed, apply-on-activation and messages
  118 / 109 / 0x10C00xx reported only, 100-entry set removal reported only, list-0 subject table and list 2 not ported.
- T7 January (session 98): our 10-seed spread (free 58-68, loan 169-195, perm 192-230) lies below the game's single run (72 / 205 /
  244) on all three: suspected systematic, not established; no tuning; independent game January captures needed.
- T7 late-July fix: agents on only; with agents off the same release changes C25 (see queue item 1 decision (a)). A3 acceptance is
  provisional: one game run against our seed spread.
- B3: probe 92's scout block is an audit fixture for the probe38/edit38_1 start, not evidence of a career load's scout state. The +0xE8
  ratings are saved in session snapshots only.
- Pinned exe is 1.01.00; the 1.07.02 update exe and the PS4 eboot are other versions: no assumed equivalence.

## 4. Obligations before playable Master League acceptance

- **S1b closure (user decision 2026-12-12, session 119):** comprehensive integrated simulation verification: a five-season audit
  configuration exercising every implemented simulation system (player events, incoming / outgoing negotiations and whatever the
  verification coverage matrix finds excluded), complementing the regression gates. Mandatory, not an A7 residual. Session 120: the
  matrix is written (`docs/verification-coverage-matrix-2026-12-12.md`); IA1 (player events on persistent state, `integrated` policy)
  merged; open: IA2 scripted user policy, IA3 path I generator / completion, IA4 agents on, IA5 save / resume leg. Session 123: FC1
  (fresh career, constructed World) and its save / resume leg merged; I2b's generator available as `PES_AUDIT_OFFERS=1`. Sessions 126-127:
  IA2 done (IA2a + IA2b, all eight scenarios; accept-offer paths stop at the I3b boundary, so IA2 closes for them only with I3b).
- **Calendar correction: DONE (promoted as C27f in session 124).** Original text: (session 123, branch `calendar-refill`): the dated day table and its refill must be promoted (after
  attribution and the user's approval) before any multi-season result counts: without it a constructed career loses every January-June
  event after its first year and dump careers reuse the dump year's rows.
- Gate E management lifecycle (club change, national job, dual jobs, resignation) end to end against captures; S1d N0-N5 and S1e L0-L5
  (`docs/ml-career-lifecycle-plan.md`, VM queue rows 16-18).
- Physical save-file integration (file I/O, host commands), restart semantics (agents' layers on a game load, host boot seeding of both
  generators), save-format migration (older versions are refused today).
- In-process career load vs load after restart: only the restart case is modelled; both need verification.
- Idle-user audit invariants (roster below 11/18, owner field) must be resolved; unsupported D2b gates assessed.
- A7 full user lifecycle (T7 criterion A7): offers for the user's players (path I: stage I1 receiving / lapse /
  refusal / acceptance up to the reply ported in session 119; I2 generation ported in sessions 121-123 (I2b opt-in); I3 completion and
  the incoming contracts' release, I4 counters open); purchases with counters
  and later rounds (U2a-U2e) and loans with the buy-out (path L, session 118) are ported (static, probe 101 / 102 outcome agreement).
  Until I3 / I4, an accepted incoming offer and the seller-is-user answers fail closed. Sessions 127-128: the UI pre-check is ported for new offers and commands 2, 3 and 0x12, and run_validated_command gates every user command. Open before A7 closure: the user agent's close of other-buyer negotiations when a deal executes or a player moves (0x140F3F6E0 / 0x140F3FBB0, unread inbox; nothing ported) and the user wake date EditData +0x1674D94 (writers / reader read, not ported). Before A7 closure also CloseSlot / "End negotiations" and the renewal prune correction.
- Results resting on `spec_transfersteps` stay unconfirmed until it runs again (it spins at 0x1414BB790).
- Constructor research item (session 108, S1b completeness): the record's creation-time initialisation as a whole (PlayerRecord_Init /
  Unpack / Copy bits, their order and any draws) beyond the fields held today; f147 is equal on probe 62, other packed bits are unaudited.

## 5. Persistent state and save/load

- Session 128: EditData +0x1674D94 (user wake date) is held only through its scout writer as `World::scout_list_date` (save v11); its
  other writers are not ported (section 3), so the saved value is incomplete for the window-status reader (not used by the port).

- Save v29 on master (session 124, c6feb9e): v28 = `World::calendar` (365 x 18 dated slots, replaces events / event_first; calendar
  correction), v29 = `UserDeals::agent_posted` (the CPU agent's list 4: negotiation, group ContractRef, user club); state component
  `agent_posted` only when non-empty (empty in every default run). v28 and older refused.
- Save v27 on master (session 123, I2b, 7c52d3d): `World::agents.deal_queue` (PassDeal: player, buyer, seller, loan, loan_end,
  contract_end, wage, offer_value, fee, plan_kind, transfer); state component `agent_queue` only when non-empty (empty between days in
  every port run). v26 refused. Branch `calendar-refill` also uses v27 for `World::calendar` (dated slots) + `own_fake_slots` and removes
  `events` / `event_first`: becomes v28 when rebased onto master.

- Save v25 (session 122, I2a-0, master 8ad73dc): Contract::serial, ContractStation::next_serial (port identity of a registration: the
  game's weak handles), UserDeals::entries / loaned_in / loaned_out (references {station id, serial}) and entries_known. State component
  `user_entries` only once the entries are known (a constructed career); dump-loaded Worlds keep their component lists. v24 refused.
- Save v26 (session 122, I2a, master 62276eb): PendingEvent::clubs (five team handles) and value; component `player_events` hashes them
  (integrated audit state differs from ia1 there only).
- Host save format `src/game/ml/world_save.{h,cpp}`: `save_career` (persistent state, fresh-process values for generators, latch,
  renewal table, agents' layers) and `save_session` (everything). Every new World field: `world_state.h` (hash, size guards), the
  loader, `world_save.cpp` (field saved, `kWorldSaveVersion` raised).
- Save v24 (session 120, IA1): `World::player_events` (the pending-event vector; loaded empty from a dump; state component
  `player_events` only when non-empty). v23 refused.
- Session 119 (path I1) added no World state: incoming offers live in the station and tracker list 1 (save v23 unchanged).
- Save v23 (path L, master c4b2ab6, session 118): Contract::BuyOut::held, UserDeals::queued_b (state component `user_deal_terms`
  gains the queue only once used; `user_offer_terms` writes `held`). v22 refused.
- Save v22 (U2e, master 2120c57, session 116): Contract::option_fixed; state component `user_option_fixed` only once set. v21 refused.
- Save v21 (U2a, on master since 08abc37, session 112; no baseline promotion; U2c in session 113 and U2d in session 114 added no state): UserDeals::agent_lists and first_unsupported; state component
  `user_agent_lists` (hashed only once set). v20 (U1, C27d): offer table and contract terms. Older versions are refused (strict check).
- Save v17 (C27, on master since a2ddbf5, confirmed at promotion): renewal state (tracker entry states, contract end / wage /
  options, setting byte +0x1789486, gate fields); v16 and older refused.
- Save v16 (2026-12-09, A7 stage 1: World::deals, hashed only when non-empty). Save v15 (C26b): v13 (C26a) Player::post_draw removed, f148 without byte 2; v14 (C26do) f148 without byte 0 (days out
  in Player::days_out only); v15 (f149) f148 keeps only byte 3. Versions <= 14 refused.
- Save v12 (2026-12-07, U9): `TrainingEntry::style` (+0x158), `style_progress` (+0x15C), `style_progress0` (+0x160), int32. Initialised
  0 on clear/creation; `training_init` sets style = StyleKey, style_progress = 0x28 when StyleKey != 0; the loader reads existing
  entries; both save kinds carry them; hashed in `training`. Versions <= 11 are refused (no migration). FINDINGS "session 94".
- Not in the World yet: the Agent club plans, the national-team job (+0x1798AB4), user training entry bytes +8..+0x15, the record word at +0x1676324 + 0x186A4 and the second table at +0x72B24.

## 6. User decisions in force (details in CLAUDE.md, FINDINGS and memory)

- Session 128 end (2026-12-15, user; memory `decisions-2026-12-15-s128.md`): session 128 results accepted. (1) Wake date: implement on a
  separate branch when initialisation, writers, reader, persistence and effects are established; implementation is not promotion;
  preserve c27f / c27foff, run standard and idle audits, explain every difference, ask before promoting; runtime-dependent unknowns
  deferred, never guessed (agreed caveat: no reader with an incomplete writer set). (2) Inbox: investigate fully before the cleanup;
  implement once established; no broad same-player close. (3) Deadline failures: deterministic reproduction and trace; no fallback
  deadline. (4) Consolidate the slot lookups only where equivalent (agreed: offsets read first; a difference is a gated fix); remove
  merged worktrees after checking for unique work. (5) Bounded items must not postpone the settings audit (agreed: one session each,
  remainders as obligations). No approval needed for supported implementation and investigation; ask before promoting a baseline or a
  material architectural decision.
- Session 128 (2026-12-14, user prompt): order pre-check 2 (UI list and TrackerHoldsPlayer first; no exception to make acceptance work)
  -> 0x12 -> run_validated_command -> competing negotiations (record the obligation if evidence is short) -> +0x1674D94 (defer with
  capture requirements, never a guessed date) -> IA2 reruns (default and retry apart); then the settings audit in a fresh session.
- Session 127 (2026-12-14, user, end of session; memory `decisions-2026-12-14-s127.md`): order (1) PostDeal_B close scope (the 5 -> 2
  renewal close), (2) pre-checks for commands 2 / 0x12, (3) window field +0x1674D94 (static limit -> defer with exact capture
  requirements, never a guessed deadline); then the settings audit in a fresh session; then T7 local items. `run_validated_command`
  approved: raw dispatcher unchanged; the shared offer_precheck only; result validated / rejected / unsupported; unsupported -> not
  executed; rejected -> no state change, no draw; UI and IA2 script use it. 5 -> 2: original-game evidence decides port vs audit rule.
  Daily-retry mode diagnostic, reported apart from default mode. IA2 scenarios stay as permanent verification; a focused regression
  test for every confirmed defect. No further approval needed.
- Session 126 (2026-12-14, user; memory `decisions-2026-12-14-s126.md`, `ps4-dashboard-publish-approved.md`,
  `ps4-reference-integration-decision.md`, `gate-record-procedure.md`): order post-merge gates -> I4b -> IA2 as separate scenarios
  (script sees a const World, never the generator; counts before / after the first boundary; references tag ia2, no promotion) ->
  settings audit -> T7. Public dashboard widened to `docs/ps4-eboot.json` (approved); dashboard overhaul merged (approved): every gate is
  recorded with `gate_record.py` in the integration commit, significant merges update `docs/public-progress.json` (CLAUDE.md "Public
  progress records"). PS4 reference: folded into the cross-platform policy; `db/seeds` / `db/seeds/ps4` canonical, the reference
  consumes them (rebuild_names step 6); Master League keeps the Windows corroboration rule, revisited explicitly at the match engine;
  benefits recorded in coverage notes. Do not route tasks to the enrichment session without the user's direct request.
- Session 125 (2026-12-13, user prompt): keep I3 and C27f; every gate on an unchanged tree, development only in separate worktrees;
  I3b / I4 reuse the existing execution, finance, registration and contract infrastructure (no parallel CPU transfer system); integrated
  audits need positive coverage counts per path; generator and T7 stay off by default; VM assumed unavailable (keep a runtime register,
  no repeated connection attempts); approval only for material architecture or promotions.
- Session 124 (2026-12-13, user; memory `decisions-2026-12-13-c27f.md`): C27f promoted, fc1b re-recorded, the isolation run suffices
  (no row-by-row attribution); the nine stops classified probable; I3 lifecycle requirements (owner guard, tests, audits, default path
  unchanged); approval needed only for later promotions or material architecture; the VM / Unraid may be down for days (do not wait).
  Earlier the same day: every worktree gate runs pesemu_relocated, T7 and the offer generator off by default, enrichment worktree untouched.
- Session 123 (2026-12-13, user, two messages; memory `decisions-2026-12-13-i2b.md`): I2a-0 and I2a accepted. Fresh-career integrated
  audit FC approved (independent regression config, not fidelity evidence; C27e / c27eoff / IA1 unchanged). I2b: one shared deal queue
  and FlushDeals, opt-in without T7, no second delivery implementation, no double flush, T7 off and unpromoted; architecture accepted,
  merge after pre / post gates and the verification list (done). Calendar refill: implementation approved on a separate branch,
  promotion NOT approved; requirements: resolve Calendar_DayHasEvent's comparison first (done: dated), PS4 equivalents, the setup-flag
  writer, one authoritative dated calendar (projection derived or none), save / resume around both triggers, consumer inventory,
  attribute every difference, then a promotion proposal; C27e / c27eoff, IA1 and the original FC1 references stay unchanged. FC1 rerun
  after the calendar correction must show positive execution counts. I3: the original ownership / release lifecycle, no arbitrary
  cleanup. Probe 103: automate (scripted input), consolidate I2b / I3 / I4 runtime needs, do not block static work. Infra: safe
  regenerable cleanup only; no further indiscriminate package cleanup. Never modify inputs during active gates.

- Session 122 (2026-12-12, user, overnight): continue autonomously as long as possible; the context-limit stop rule is relaxed (update
  the handoff before compaction); use both binaries proactively; document and defer VM probes and approval decisions while independent
  work continues; keep merging independently verified changes; run expensive tests sequentially; on return, a consolidated summary.
- Session 121: no new user decisions. I2a-0 (entry contracts) is placed before I2a under the approved roadmap (A7 ownership lifecycle item).
- 2026-12-12 (end of session 120, user): **Session 120 matrix and IA1 accepted; IA1 is an experimental regression configuration,
  not an original-game fidelity reference.** Proceed with I2a then I2b under the handoff: PS4 twins of the three club-pick functions and
  the valuation mapped and examined before implementation; PickClubs reconstructed in full (eligibility, filtering, ordering,
  selection, weighting, RNG consumption); valuation helpers corroborated against PS4 and assembly where ambiguous; every default-answer
  event condition identified with its effect on eligibility, frequency and RNG; no tuning of event frequencies to aggregate statistics.
  Integrated verification: C27e / c27eoff and the `ia1` references stay unchanged; first RNG divergence and unsupported behaviour
  tracked explicitly; five-season completion and aggregate counts are not fidelity evidence; IA2-IA5 continue (S1b closure). Gates:
  rerun the scouting-off gate on master with the corrected names db; no seed edits or names-db rebuilds during a gate run (enforced
  since session 120: `gates.sh` holds `private-reference/remediation/.gate_lock`, `rebuild_names.sh` refuses while it exists, and the
  seeds / FINDINGS / probes fingerprint must be unchanged at the end, else "GATE FAIL"); clean full pre-merge **and** post-merge gates
  with no failure or skip (no "docs-only, no rerun" exception). PickClubs' draw sequence can only be static at first (no capture logs
  its Below(n) sites): checked indirectly by probe 46 / 47 club0 and chained draw counts; "exact" needs a probe logging those sites,
  requested only after static and capture evidence is exhausted. T7 off; no promotion without approval.
- Session 120 (2026-12-12): no other user decision. Applied: the integrated audit stays a separate configuration with its own references
  (`ia1`), never promoted; the gates' C27e / c27eoff unchanged; T7 off.
- 2026-12-12 (end of session 119, user): **I1 accepted and closed.** Coverage investigation and matrix before substantial I2; integrated
  verification a mandatory S1b closure requirement; an additional integrated audit configuration (complementary; C27e / c27eoff unchanged;
  T7 off; no promotion without approval); I2-I4 autonomously; A7 closure list (section 1 NEXT item 4); probes consolidated, last resort.
- 2026-12-12 (session 119 directive, user): path I scope = generation of CPU offers for user players, the eight seller-is-user
  functions, incoming registration / notification / deadlines / tracker lifecycle, the user's acceptance / refusal / counters, the
  CPU's later responses, execution and finance, exact RNG and save / resume; both binaries proactively; shared architecture; criteria
  first; existing captures before probes; C27e / c27eoff references, T7 off; keep CloseSlot, path L limits, response ordering and the two
  fee fields tracked; full pre- and post-merge gates; FINDINGS, seeds, provenance, handoff, registry; no routine approvals (stop for
  material architecture, contradictory evidence, unexplained regressions, baseline promotion).

- 2026-12-12 (session 118, user): **C27e promotion approved**; merge the renewal correction, C27e / c27eoff the new references, C27d /
  c27doff immutable history; provenance with evidence, first divergences and hashes; post-merge gates on both; FINDINGS, handoff,
  baseline docs, registry; verify GitHub and Gitea backups; then path I directly (shared negotiation architecture, both binaries,
  T7 off); keep outstanding A7 corrections tracked. No further routine approval; stop for material architecture, contradictory
  evidence, unexplained regressions or another promotion.
- 2026-12-12 (session 118, earlier): no new user decision. Path L implemented and merged without promotion under the end-of-session-117
  directives (all gates SAME); the renewal prune correction done on its branch with a C27e proposal (pending approval); path I next.
- 2026-12-12 (end of session 117, user relaying GPT, with my caveats; path L to start in a fresh session): **session 117 accepted;
  implement path L from the criteria.** Loans with and without an enabled buy-out; keep the active and the held PlayerContract apart;
  finish the static reads (registration, selling-club acceptance, execution, expiry); successful and refused exercises incl. flag,
  contract lifecycle, finance and RNG use (caveat: probe 102 saw only an acceptance, so the refusal path is static / probable unless a
  further probe is staged; stage one only if the static read is ambiguous); reuse negotiation / station / finance / execution code; save /
  resume over the whole lifecycle; both binaries, mapped-but-unread functions are not corroboration. **Renewal prune correction
  authorised on a separate branch** (after path L, one gate set at a time): full audits, explain every difference (options feed the
  renewal chances, so outcomes and RNG may shift: earliest divergence for each), prepare a promotion proposal; no merge or promotion
  without approval. Keep "End negotiations" (CloseSlot), response ordering and the fee fields as A7 completion items. T7 off; full
  pre- and post-merge gates vs C27d / c27doff for path L; then path I in a fresh session. FINDINGS, seeds, provenance, handoff and
  `docs/public-progress.json` at integration (keep the subsystem classification explanations). Stop only for material architecture,
  contradictory evidence, unexplained regressions or promotion.
- 2026-12-12 (session 117): no new user decision before the end-of-session directives above. Path L reads and probe 102 under the end-of-session-116 directives; the user played
  the probe to 3 January 2023, so the renewal option capture (item 1 below) is done: mismatch confirmed, correction and promotion
  proposal still need approval.
- 2026-12-12 (end of session 116, user): **U2e accepted and closed; path L in a fresh session, then path I** under the established
  workflow. (1) Renewals: keep the temporary shortcut; schedule a targeted VM capture of a renewal contract's option vector; if the
  mismatch is confirmed, prepare the correction and a proposed baseline promotion separately (existing baselines must not block
  evidence-backed corrections). (2) Loans: path L resolves buy-out construction, UI enablement, submit cleanup, registration,
  execution, expiry and exercise. (3) Explicit rejection ("End negotiations"): a mandatory A7 completion criterion; read and port
  CloseSlot's complete side effects before A7 closes. (4) The response-ordering and two-fee-field investigations are recorded as
  outstanding (section 3). Reuse the shared machinery; Windows and PS4 both, especially where Windows data is protected or the
  decompile is ambiguous; T7 off; C27d / c27doff references; no promotion without approval; FINDINGS, seeds, provenance, handoff and
  `docs/public-progress.json` at integration (keep the subsystem classification explanations; implementation coverage apart from
  runtime verification). Stop only for material architecture decisions, contradictory evidence, unexplained regressions or baseline
  promotion.
- 2026-12-12 (session 116): no new user decision. U2e done under the end-of-session-115 directives (merged without promotion, all
  gates SAME); path L next under the same directives.
- 2026-12-12 (end of session 115, user relaying GPT, approved with my caveats): **U2e before path L.** Do not assume the four-bonus
  invariant; reassess branches deferred on it. (1) Find where value-0 options are removed (draft editor vs submit vs registration; if
  the static read stalls, a short probe with a write watch on the option vector end while the user adds / removes a bonus). (2) Option
  presence for first offers and re-offers. (3) The counter's bonus-selection branch (eligibility, values, selection, RNG use): static /
  probable unless a probe captures a player counter with the add branch. (4) Windows and PS4 both. (5) Response order: no conflict, the
  port has both (day step player before club by agent list; inside the submit club before player by draft order; probe 101 saw both):
  document only. (6) "End negotiations" = a port UserCommand over CloseSlot with provenance (UI direct call, no dispatcher case id),
  after reading its side effects (status 2, message 0x10C000E, list-0 clear). (7) Fee fields +0xC / +0x10 not resolved by probe 101
  (equal in every contract): keep the guess explicit. (8) Tests for states the game can produce (absent, retained, removed, added,
  later rounds, rejection, save / resume; a present value-0 option only if reachable). Full gates incl. both five-season audits vs
  C27d / c27doff before merging `s115-probe101` and the fixes; T7 off; no promotion. Then path L and path I without routine approval.
  Update FINDINGS, seeds, provenance, handoff and `docs/public-progress.json`; keep static / runtime / outcome-compatible / exact apart.
  User information: no way to revise an offer before the club answers; the counter screen offers renegotiate, accept and end
  negotiations.
- 2026-12-12 (after session 114, user relaying GPT, approved): probe 101 for the U2d runtime uncertainties before path L (scope in
  section 1 NEXT); gate runner refreshes the names db; then L and I in fresh sessions, both binaries, shared architecture, T7 off,
  C27d / c27doff references, no promotion without approval, FINDINGS / handoff / provenance / dashboard registry (keep the subsystem
  explanations) at integration.
- 2026-12-11 (session 114): no new user decision. U2d done under the end-of-session-113 directives below (merged without promotion,
  all gates SAME; C27d / c27doff the references; T7 off). Those directives (exact behaviour, shared architecture, both platforms, no
  promotion without approval, dashboard registry at integration) carry on to path L.

- 2026-12-11 (end of session 113, user relaying GPT): session 113 accepted and closed. U2d in a fresh session, priorities: acceptance,
  rejection and revised offers in reply to posted counters; previous-contract selection, retained terms, round order, status
  transitions, deadlines, registration; exact probabilities and RNG consumption for later rounds; path E integration without duplicate
  execution or accounting; check whether later rounds break the four-bonus invariant or make answer kind 2 reachable; Windows and PS4
  both (incl. the mapped, unread counter callees); authoritative state and deterministic save / resume. Existing captures first, then
  targeted probes; outcome compatibility kept apart from exact replay. T7 off; C27d / c27doff references; no promotion without
  approval; dashboard registry (incl. the subsystem "why" explanations) updated at integration. Proceed without routine approval;
  stop for material architecture, contradictory evidence, unexplained regressions or baseline promotion.
- 2026-12-11 (session 113): U2c done under the session-112 directives (exact counter generation, previous-contract dependencies,
  later rounds and RNG consumption as priorities; proceed without routine approval; merge without promotion when all gates are SAME).
- 2026-12-11: session 112 accepted and closed; U2c directives (now section 1 "NEXT (session 114)" carries them on). U2a merged without promotion; C27d /
  c27doff stay the references; T7 off. Option A for unsupported answer boundaries (no suspended flag, ordinary tracker expiry kept,
  effects beyond the equivalence boundary documented). Path E integration test without a silent skip. CLAUDE.md "Public progress
  records": update `docs/public-progress.json` in each integration commit (plain approved wording; generated output never edited).
  Cross-platform static research mandatory (CLAUDE.md, guide 18.13); CLAUDE.md tracked again, machine values in CLAUDE.local.md.
  U2a scope (session 110): TeamContract and PlayerContract answers separate mechanisms; counter fee construction in U2c; probe 100's
  answers as outcome-compatibility fixtures.
- 2026-12-11 (session 108): C27d promoted; numerical policy (guide 18.14, `-ffp-contract=off`); +0x144 bit 30 held (Option A of U1).

- 2026-12-10: C27b / c27boff authoritative (C27a / c27aoff historical). Path E = implementation merged, runtime verified by E6. Repeated
  acceptance stays unverified; command eligibility and upstream restrictions are path U's. Settings coverage audit (guide 18.12) after
  paths U, L, I, before S1b closure; simulation settings implemented and verified before closure. PS4 EBOOT first-class research source
  (guide 18.13), Windows exe the behavioural authority. S1e scope additions (guide 18.10); criteria when S1e begins. No configuration
  refactor during A7. VM row 23 open, T7 disabled.
- 2026-12-08: guide v5 authoritative (v4 history; `docs/guide-v5-change-summary.md`). Public dashboard kept and documented exactly
  (v5 section 4; the workflow unchanged; widening needs approval; `docs/build_data.py`'s stale docstring not fixed without approval).
  Fidelity terms exact / behavioural / approximate / free; unimplemented is a status; status, fidelity and confidence separate;
  port-table schema change planned for S2, no reclassification without evidence. Patched exes: execution and binary hooks unsupported
  by design; their data, assets and equivalent functionality through portable interfaces may be supported. PS4 update version
  unresolved (hash is the identity). Milestone 9b partially implemented, paused until the UI stage. A7: investigation order (1)-(6)
  approved; transaction semantics ported as observable behaviour (snapshots only if A7 shows they matter), reusable for coach
  contracts in S1e; January ten-seed experiment approved (done); free-pool accounting separates reconstruction-only, vanilla runtime
  and FL27 evidence; FL27 never establishes vanilla fidelity; VM probes where static reading cannot settle behaviour.

- 2026-12-07 (later): T7 A1-A8 criteria approved with amendments (A2 exact vs behavioural; A3 seeds, no tuning, independent game runs
  approved in principle; A4 idle audit; A7 full user lifecycle required for playable ML, skip-and-report temporary; A8 FL27 fixture
  under v1.01.00 rules, secondary). vm.sh read-only access to the FL27 install authorised (copies into private-reference/fl27/, no
  changes to the install or saves). Stop for review: material departures from the approved A7 architecture, substantial FL27 loader changes, T7 promotion. The 1.07.02 exe is a
  parked secondary reference (no version comparison now). No further tooling investigations.
- 2026-12-07: U9 approved and merged; C25 / c25off state references refreshed (schema revision, no C26); U9 tracked as implemented
  with residuals; T7 residuals to be re-established on C25 before further T7 changes; no T7 promotion or host default change.
- 2026-12-06: C25 accepted; C24 / C23 historical; host `scout_day` default stays off; T7 not promoted; no new tooling investigation.
- 2026-12-06: IDA default reader, Ghidra for automation; PS4 namespace rules (CLAUDE.md "Decompilers").
- 2026-12-04 review: shared match-result record (Match::result); T7 no fitting (keep process 12's 65 floor); S1d engine vs UI split.
- 2026-12-01: fidelity policy (guide 18.5); raw addresses only as provenance; AS3 scoping before S2, bounded.

## 7. VM, repo, worktrees

- Session 128 later: master 28f8330 (merge of `precheck-212`: 8ba4c53, 0f72aed, 8682c44; made in `.claude/worktrees/ia2`, merged and
  pushed by hand, verified with ls-remote) plus the FINDINGS / seeds / registry / handoff commit. Worktree `ia2` on `precheck-212`
  (merged; removable). gate125 used for the post-merge gate. IDA scratch: `private-reference/t7/up1/scripts/{disp,val}_scan.py`
  (read-only idalib scans), outputs under `private-reference/t7/{up1,window,join}/`; the temporary `ida-bench/db/scan.i64` copy was deleted.
  VM not contacted.
- Session 128 (continuing session 127): master cdfeb81 (merge of `postdeal-scope` 7c79b65, made in `.claude/worktrees/ia2`, merged; removable) plus the
  log / handoff commit. gate125 detached at cdfeb81.
- Session 127: master 6283076 (merge of `up1`: 5f924e0 UP1, 789bfe8 IA2b; pushed by hand, verified with ls-remote) plus the
  verification-log / registry / handoff commit. Branch `up1` was made in the old `ia2` worktree (`.claude/worktrees/ia2`, now on `up1`,
  merged; removable). `gate125` detached at 6283076 (post-merge gate). rebuild_names ran on the main checkout (the Ghidra step needs
  `private-reference/`, absent in worktrees: run it on main after a merge). IA2b run outputs and `run.sh` in `private-reference/ia2b/`.
  VM 100.88.38.86 unreachable (ssh timeout).
- Session 126: master 0657d70 (+ verification-log and handoff commits). Merged: a7-i4 (6778b00), enrich-ps4ref-v5 (9c29238),
  enrich-dashboard-v1 (0fafd5b), enrichment tools (dae4bdc, pushed by the enrichment session), a7-i4b (bab3f22), a82e121 (PS4 reference
  policy), dashboard-auto-r2 (8bcf8cf), ia2 (0657d70). Worktrees `.claude/worktrees/i4`, `i4b`, `ia2` merged (removable after checking for
  unique commits); `gate125` (detached, build-opt, PESRECOMP_PY set) is the clean post-merge gate worktree: check out the merge commit
  detached and run gates.sh with it as tree. A merge commit does not trigger the post-commit autopush: push by hand and verify with
  ls-remote. `gate_record.py` in a worktree needs `--out` / `--ctest` with absolute `private-reference/remediation/` paths. VM not
  contacted.
- Session 125: master 95fda66 + session 125 commits (docs, seeds, FINDINGS; no code). Worktree `.claude/worktrees/gate125` (detached at
  95fda66, build-opt, install symlink) used only for the clean gate; removable. VM not contacted (assumed down).
- Session 124: master c6feb9e (+ handoff). Merged: calendar-refill-r2 (b08a34f), ps4ref-query (5f6b24c), a7-i3 (c6feb9e). Worktrees
  `.claude/worktrees/cal` and `.claude/worktrees/i3` (merged; removable), each with a build-opt (PESRECOMP_PY set) and an
  `eFootball-PES-2021` symlink (excluded in info/exclude). VM 100.88.38.86 and the Hindsight server unreachable.
- Session 123: master 7c52d3d (pushed by hand, verified with ls-remote), plus the handoff commit. `fc1` and `a7-i2b` (worktree
  `.claude/worktrees/i2b`) are in master.
- PS4 lookups without IDA (from the EBOOT enrichment session, 2026-12-13): `python3 .claude/worktrees/eboot-enrichment/src/tools/enrich/ref.py
  [--json] fn|search|str|const|disp|graph|win|related|known|stats` on `private-reference/enrichment/ps4_ref.sqlite` (read-only; all
  169,609 functions with pseudocode, call graph, refs; `win <va>` gives Windows->PS4 match candidates: leads only, not evidence).
- Session 123, open branch: `calendar-refill` (worktree `.claude/worktrees/cal`, build dir `build-opt` there, ed9eb63 + 0a5a5ee), awaiting
  attribution and approval. Main tree on master, clean apart from untracked third-party folders. IDA: batch caches
  `private-reference/t7/a7/ida/s123{,c}/{win,txt}`; MCP sessions closed (worker limit 1: one database at a time). VM offline at session
  end (ssh timeout): probe 103 not staged. New runner `private-reference/remediation/fresh.sh`. Disk 19 GB free after cleanup.

- Session 122: branch `a7-i2a0` (2f61503 code, 8ad73dc FINDINGS / seeds; pushed, kept on the remote) fast-forwarded into master
  (8ad73dc, pushed by hand, verified with ls-remote), then handoff commits on master (hook). Main tree on master, clean apart from
  untracked third-party folders. A pes-porter worktree (Claude worktree, branch from master 9856dc2) builds I2a's pure functions
  (brief `private-reference/t7/a7/s122_porter_brief.md`), awaiting review. IDA: MCP session on `ida-bench/db/native.i64` (closed), batch
  caches `private-reference/t7/a7/ida/s122/{win,ps4,txt}`. Disk: data volume nearly full at start; keep it above ~5 GB (IDA unpacks
  2.3 GB). No VM work.
- Session 121: commits on master only (18e9a5a reads / criteria / seeds; handoff commit after it), pushed by the hook. Main tree on
  master, clean apart from untracked third-party folders. No VM work, no probe, no gate run (no code change; last clean gates: end of session 120, section 8). IDA reads on the scratch
  copies (caches `t7/a7/ida/s121/{win,ps4,txt}`, logs q1-q7, p1-p3). private-reference changes go with the nightly backup.

- Session 120: matrix commit 1e6c745 on master; branch `s1b-integrated-audit` (IA1 d6d8bfc plus FINDINGS / seed / handoff commits,
  pushed by the hook) fast-forwarded into master (tree = the gated tree plus docs, seeds and FINDINGS). Main tree on master, clean apart
  from untracked third-party folders. No VM work, no probe. IDA reads on the scratch copy (`t7/a7/ida/s120/{win,txt}`, log q1.log).
  New runner `private-reference/remediation/integrated.sh`; integrated references `audit5g_ia1.*`, `state5g_ia1.tsv`, `steps5g_ia1.txt`,
  `unsupported5g_ia1.txt`. private-reference changes go with the nightly backup.

- Session 119: branch `a7-path-i` (d4708ad, pushed by the hook, kept on the remote) merged into master at 967dd95 (origin/master was
  edcfcfc, an ancestor; merge tree identical to d4708ad); pushed by hand, verified with ls-remote. Main tree on master, clean apart from
  untracked third-party folders. No VM work, no probe. IDA reads on the scratch copies (caches `t7/a7/ida/s119/{win,ps4}`, compact text
  `ida/s119/txt`, helper `t7/a7/s119_dump.py`). private-reference changes (notes, caches, gate outputs) go with the nightly backup.

- Session 118: main tree on master; branch `a7-renewal-prune` (243c13f) merged at 4d39f1c (pushed by hand, verified). C27e / c27eoff
  reference files in `private-reference/remediation/` (read-only, `c27e_refs.sha256`); gates.sh default c27e.
  Backups verified: GitHub master 7decb8a (C27e docs; ls-remote), Gitea private-reference c3b1c98 and local extras ac6d179 (remote main
  equal, `logs/privref_backup_s118.log`).
- Session 118: branch `a7-path-l` (64800c4, pushed by the hook) merged into master at c4b2ab6 (origin/master was 226b88d, an
  ancestor); the merge commit did not trigger the hook: pushed by hand, verified with ls-remote. Main tree on master, clean apart from
  untracked third-party folders. No VM work. IDA reads on the scratch copy (cache `t7/a7/ida/s118`). private-reference changes (notes,
  caches, gate outputs) go with the nightly backup.

- Session 117: branch `a7-path-l` (docs, seeds, FINDINGS; no code) pushed by the post-commit hook; master unchanged (226b88d). VM:
  probe 102 done, live saves restored to save-backup-pre-probe102 (MD5), probe saves in save-backup-post-probe102, task pesprobe102a
  deleted. Two windowless PES2021 processes remain (PID 7580 from probe 102, 12048 older): a `taskkill` was refused by this session's
  permission classifier; they write no saves and go at a VM reboot (kill them by hand if wanted). private-reference changes
  (probe102/ incl. three EditData dumps, notes, scans, IDA caches ida/s117) backed up manually to Gitea at the end of session 117
  (private-reference 99804df = remote main, extras ea1766c; LFS on server 993 / 993 objects; `logs/privref_backup_s117.log`).

- Session 116: branch `a7-path-u2e` (d926660, pushed, kept on the remote; contains the merged `s115-probe101` test) merged into master
  at 2120c57 (origin/master unchanged since e99d02a; merge tree identical to the gated branch tree), pushed by hand and verified with
  ls-remote (the hook push did not land). Main tree on master, clean apart from untracked third-party folders. No VM work. IDA reads on
  the scratch copies (caches `t7/a7/ida/s116`); helper `private-reference/t7/a7/vt_read.py` (file vtables are encrypted: useless for
  .rdata). Private backup pushed to Gitea (8012c67, includes session 115 and 116 material).

- Session 115: branch `s115-probe101` (043d182, pushed) holds only the probe 101 test block (clean apart from
  untracked third-party folders); main tree back on master (handoff commits on master). VM: probe 101 done, live saves restored to save-backup-pre-probe101 (MD5),
  probe-state saves in save-backup-post-probe101; task pesprobe101a deleted; a windowless PES2021 process may remain. private-reference
  changes (gates.sh, probe101/, notes) not yet committed: nightly backup at 03:30 or `src/tools/privref_backup.sh`.

- Session 114: branch `a7-path-u2d` (c5dd3b0, pushed, kept on the remote) merged into master at bc66250 (origin/master unchanged
  since 874e598; merge tree identical to the branch), pushed by hand and verified with ls-remote. Main tree on master, clean apart from
  untracked third-party folders. No VM work; no probe staged. Private backup pushed to Gitea (c713530). IDA reads used the scratch copies `private-reference/ida-bench/db/
  {native,ps4}.i64` (caches `t7/a7/ida/s114`).

- Session 113: branch `a7-path-u2c` (3a4271f, pushed, kept on the remote) merged into master at a9171ae (origin/master had gained the
  dashboard PR merge dd79637 first; its restructured `docs/public-progress.json` got the U2c wording in the merge commit). Main tree on
  master, clean apart from untracked third-party folders. No VM work; no probe staged. Private backup pushed to Gitea (101a0db).
  Note: the post-commit hook pushes before a manual push, which then reports a false "cannot lock ref"; verify with ls-remote.

- Session 112: `a7-path-u2a` (3f14fa3) merged into master at 08abc37 (branch kept on the remote); master 42eb77d after the handoff
  commits, pushed and verified with ls-remote. Main tree on master, clean apart from untracked third-party folders. No VM work; no
  probe staged; VM state as after session 108. Private backup pushed to Gitea (915f70d).

- Session 108: `a7-path-u1` fast-forwarded into master (e7fc32a; branch kept on the remote); master dac86a9 after the promotion docs.
  Main tree on master, clean apart from untracked third-party folders. Experiment worktree `private-reference/wt/fpc` removed. Private
  backup pushed to Gitea (29c4ad7); a 2.2 GB IDA scratch copy was kept out (unpushed local commit reset with user approval; `t7/a7/s108/
  *.i64` ignored). VM: probe 100 done, live saves restored to save-backup-pre-probe100 (MD5), probe-state saves in
  save-backup-post-probe100 (31 Aug 2022 with answered offers); tasks pesprobe100a / b deleted; no probe staged; the stale cdb of probe
  99c was killed. Probe 100 scripts in `private-reference/probe100/` (lesson: no `;` inside `$$` comment lines, `ba` needs an address
  register, not `poi(@rsp)`).

- Session 102: `a7-stage2b-renewals-r2` merged (master a2ddbf5; kept on the remote); its worktree
  `.claude/worktrees/agent-aa9faaac2ff55b7f6` and local branch were removed. The remote `a7-stage2b-renewals` (ce82f55) is a stale
  pre-rebase copy: ignore, do not merge. Main tree on master, clean apart from untracked third-party folders. Gate scripts
  `private-reference/remediation/run_s102.sh` (session 102) and `private-reference/remediation/run_s101.sh`. Oracle scripts `private-reference/t7/a7/oracle/`
  (rating95.py, optprob95.py: pesemu calls of game functions on a dump, with replace_allocator).

- Probe VM = the Unraid Windows VM (`src/tools/vm.sh`), never Parallels. No probe is staged. Zombie PES2021 processes may remain after
  probes; kill them before a restore.
- Untracked third-party mod folders in the main tree are never committed. Agent worktrees under `.claude/worktrees/` are older and
  clean; `rebuild_names.sh` step 4 (Ghidra) fails in a worktree (run steps 1-3 plus `check_names.py` there, the full script after merging).
- Session 99: branches `worktree-agent-a6fb435df1abcdb49` (A7 stage 1, worktree `.claude/worktrees/agent-a6fb435df1abcdb49` with
  its own build-opt and build-a7 and an untracked copy of db/functions.sqlite) and `a7-s2a-daily` merged (kept on the remote); build
  dir `build-a7s2` in the main tree is scratch. Porter logs in `private-reference/tmp-pes-porter/`.
- Branches `s93-b10b-kind`, `u9-stage1`, `s94-t7-clubless` merged (kept on the remote); `s94-release-uncond` unmerged (decision
  pending). FL27 on the VM: `G:\SP Football Life 2027` is the SMB share `\\192.168.1.19\games` mapped only in the desktop session;
  over ssh use the UNC path, PowerShell scripts piped through `vm.sh 'powershell -NoProfile -Command -'` were unreliable on UNC, `cmd
  dir`/`robocopy` work; stage copies in `C:\pes\fl27`, then scp. The two copied Data CPKs and the download CPKs in
  `private-reference/fl27/` are not committed yet (binary: LFS through the nightly backup). `private-reference/` is its own repo, backed up nightly to Gitea.

## 8. Last clean verification (sessions 127-128, master 28f8330, C27f)

- Session 128 later: gates s128up2b / s128up2boff on `precheck-212` 8682c44 (worktree `ia2`, unchanged during the runs) vs c27f / c27foff:
  METRICS, LOG, STATE, STEPS, IDLE METRICS, IDLE LOG, IDLE STATE all SAME; ctest 150 / 150, 0 skipped; INPUTS UNCHANGED (b1c268e8f9b310d0).
  Merge 28f8330 has the gated tree (tree-identical, checked). Post-merge s128pm2 / s128pm2off on master a49b39b (detached gate125)
  vs c27f / c27foff: all SAME, 150 / 150, 0 skipped, INPUTS UNCHANGED (bc01f512b2dfa57f). check_names 1,795 cited, 0 gaps. A first run s128up2 was stopped and discarded (worktree edited during it). Focused: user_precheck,
  26 user_* / squad / agent_queue / player_event tests pass. IA2 reruns: FINDINGS "session 128 (continued)".

- Session 128 (continuing session 127): gates s128pd / s128pdoff on `postdeal-scope` 7c79b65 and post-merge s128pm / s128pmoff on master cdfeb81 (detached
  gate125) vs c27f / c27foff: every comparison SAME; ctest 150 / 150, 0 skipped; INPUTS UNCHANGED (b1c268e8f9b310d0). check_names 1,787
  cited, 0 gaps (rebuild_names not rerun: no seed change). IA2 loans default / retry: 0 violations.
- Session 127: gates s127up1 / s127up1off on `up1` 789bfe8 (unchanged worktree) and post-merge s127pm / s127pmoff on master 6283076
  (detached gate125, unchanged during the run) vs c27f / c27foff: METRICS, LOG, STATE, STEPS, IDLE METRICS, IDLE LOG, IDLE STATE all
  SAME; ctest 150 / 150, 0 skipped; INPUTS UNCHANGED (9cfb4698468ae41b). Rows in `docs/verification-log.tsv`. rebuild_names: 1,787
  cited, 0 gaps; step 6 refresh ran. Focused: user_precheck and the user_* / squad tests pass. IA2b scenario runs: FINDINGS "IA2b"
  (not regression references).
- Session 126: post-merge s126pm3 / s126pm3off vs c27f / c27foff on master 0657d70 (detached gate125 worktree, unchanged during the
  run): METRICS, LOG, STATE, STEPS, IDLE METRICS, IDLE LOG, IDLE STATE all SAME; ctest 149 / 149 (150 registered minus audit_five_seasons), 0 skipped; INPUTS UNCHANGED
  (daa5413f5901db60). Earlier the same session, all SAME, 149 / 149, 0 skipped: gates s126i4 (9e518a5), s126i4b (e6afa62), s126ia2a
  (abb3521); post-merge s126pm (9c29238), s126pm2 (8bcf8cf); each with its scouting-off run. Every row is in `docs/verification-log.tsv`.
  rebuild_names: 1,783 cited, 0 gaps; step 6 refresh ran. IA2a scripted runs: see FINDINGS "IA2a" (not regression references).
- Session 125: clean-checkout rerun s125clean / s125cleanoff vs c27f / c27foff (worktree gate125, unchanged during the run): METRICS,
  LOG, STATE, STEPS, IDLE METRICS, IDLE LOG, IDLE STATE all SAME; ctest 148 / 148, 0 skipped (pesemu_relocated ran); INPUTS UNCHANGED
  (594b3be6161ebf62).
- Session 124: post-merge s124i3pm / s124i3pmoff vs c27f / c27foff on master c6feb9e: every comparison SAME, ctest 148/148, nothing
  skipped (pesemu_relocated ran); fresh s124i3fc vs fc1b SAME (resume SAME). Earlier: s124pm / s124pmoff (master 5f6b24c) SAME.
- Session 123 (I2b): pre-merge gates s123i2b / s123i2boff on a7-i2b 7c52d3d's tree vs c27e / c27eoff: every comparison SAME, ctest
  146 passed + `pesemu_relocated` skipped (worktree build without PESRECOMP_PY); integrated s123i2bia vs s122i2aia SAME; fresh
  s123i2bfc vs fc1 SAME (resume SAME). Post-merge on master 7c52d3d: s123i2bpm / s123i2bpmoff every comparison SAME, ctest 147/147,
  0 skipped, INPUTS UNCHANGED (510de01aa14d60c7); integrated s123i2bpmia SAME; fresh s123i2bpmfc SAME. rebuild_names: 1,768 cited, 0 gaps. FC1 merge (65a9d26): pre
  s123fc1 / off and post s123pm / off all SAME (146/146, 0 skipped), integrated SAME; FC references fc1 recorded. Focused: agent_queue,
  player_event_pick (generator cases), user_tracker_unit, user_renewal_unit, user_* ok; with offers: queued = posted, resume SAME.
  Calendar branch (not merged): s123cal vs c27e DIFFERS (first step 233, 2022-05-26), ctest 147 (pesemu_relocated skipped), attribution
  pending.

- Session 122 later (I2a): pre-merge gates s122i2a / s122i2aoff on branch a7-i2a 4b0fc4b (worktree build-i2a, flags -O2 -g as
  build-opt) vs c27e / c27eoff: every comparison SAME, ctest 146/146, 0 skipped, INPUTS UNCHANGED. Integrated audit s122i2aia vs ia1:
  METRICS and STEPS SAME; LOG differs by the new unsupported texts (2 new classes); STATE differs only in `player_events` (and `all`) at 19
  checkpoints (the component now hashes clubs and value; no pick ran: every hit was a user-squad player with an undecidable cap). New
  integrated references s122i2aia (not promoted). Post-merge gates s122i2apm / s122i2apmoff on master 8eac4fe: every comparison
  SAME, ctest 146/146, 0 skipped, INPUTS UNCHANGED (bf38e88d61865483). rebuild_names 1,763 cited, 0 gaps.

- Session 122 (I2a-0): pre-merge gates s122a / s122aoff on 2f61503 vs c27e / c27eoff and post-merge gates s122pm / s122pmoff on master
  8ad73dc (`private-reference/remediation/gates_s122*.out`): METRICS, LOG, STATE, STEPS, IDLE METRICS, IDLE LOG, IDLE STATE all SAME;
  ctest 145/145, 0 skipped, no known-failure lines; INPUTS UNCHANGED in all four. Integrated audit s122ia vs ia1: METRICS, LOG, STATE,
  STEPS SAME (5 unsupported classes, none new). rebuild_names: 1,763 cited, 0 gaps. Focused (PES_DATA / PES_PRIVATE set):
  `user_entries` (new; part B: probe 64 / 98 clubs, 40 / 40 offer values, probe 98 7 / 7), user_* ok. No baseline change (the gate and
  audit careers are dump-loaded: entries unknown).


- Session 121: docs, seeds and FINDINGS only (18e9a5a); no gate run needed (code unchanged since the clean run: ctest 144/144, 0 skipped, all SAME); rebuild_names 1,750 cited, 0 gaps. The session 120 results below stand.

- 2026-12-12 end of session 120 (user-required clean rerun): gates s121m (vs c27e) and s121moff (vs c27eoff) on master a3dedf5
  (`private-reference/remediation/gates_s121m*.out`): METRICS, LOG, STATE, STEPS, IDLE METRICS, IDLE LOG, IDLE STATE all SAME; ctest
  144/144, 0 skipped, no known-failure lines; "INPUTS UNCHANGED (9d16b29779ac1c71)" in both (first runs with the gate lock and
  fingerprint). Master later gained only ca59872 (CLAUDE.md / handoff text). Supersedes the s120ia1off result below.

- 2026-12-12 session 120: gates s120ia1 (vs c27e) and s120ia1off (vs c27eoff) on d6d8bfc (`private-reference/remediation/gates_s120ia1*.out`):
  METRICS, LOG, STATE, STEPS, IDLE METRICS, IDLE LOG, IDLE STATE all SAME in both. ctest s120ia1 144/144, 0 skipped; s120ia1off 143/144,
  the failure `names_cover_findings` on a stale db (I edited `db/seeds/competition1.tsv` during the run: "db older than
  db/seeds/competition1.tsv"), passing after `rebuild_names.sh` (1,735 cited / 0 gaps; single rerun 1/1). Master after the fast-forward
  adds only docs, seeds and FINDINGS to the gated tree (no post-merge rerun). Focused (PES_DATA / PES_PRIVATE set): `player_event`
  (IA1-3: 12 / 12), `world_save_unit`, `user_renewal_unit` ok. Integrated audit `ia1` (IA1-4): exit 0, five seasons, first references.

- 2026-12-12 session 119: pre-merge gates s119i / s119ioff on branch a7-path-i d4708ad and post-merge gates s119ipm / s119ipmoff on
  master 967dd95, all vs c27e / c27eoff (`private-reference/remediation/gates_s119i*.out`): METRICS, LOG, STATE, STEPS, IDLE METRICS,
  IDLE LOG, IDLE STATE all SAME; ctest 144/144, 0 skipped, no known-failure lines, in each run. rebuild_names.sh: check_names 1,734
  cited / 0 gaps. Focused (PES_DATA / PES_PRIVATE set): `user_incoming`, `user_tracker_unit`, `user_offer`, `user_offer_p100`,
  `user_answer`, `user_loan_unit`, `user_commands_unit`, `user_finance_unit`, `user_renewal`, `user_renewal_unit` ok.

- 2026-12-12 session 118: post-merge gates s119pm / s119pmoff on master 4d39f1c vs c27e / c27eoff: METRICS, LOG, STATE, STEPS, IDLE
  METRICS, IDLE LOG, IDLE STATE all SAME; ctest 143/143, 0 skipped in each.

- 2026-12-12 session 118, branch a7-renewal-prune 686a66f (pre-merge): gates s119rp / s119rpoff vs c27d / c27doff: ctest 143/143, 0
  skipped; every comparison SAME except IDLE STATE (`user_station` + `all` only; explained in the proposal).

- 2026-12-12 session 118: pre-merge gates s118l / s118loff on branch a7-path-l 64800c4's tree and post-merge gates s118pm / s118pmoff on
  master c4b2ab6, all vs c27d / c27doff (`private-reference/remediation/gates_s118*.out`): METRICS, LOG, STATE, STEPS, IDLE METRICS,
  IDLE LOG, IDLE STATE all SAME; ctest 143/143, 0 skipped in each run. rebuild_names.sh: check_names 1,728 cited / 0 gaps. Focused
  (PES_DATA / PES_PRIVATE set): `user_offer`, `user_loan_unit`, `user_answer` and 15 more user / save / tracker tests ok.

- 2026-12-12 session 117 (no code change, so no gates run): the last clean result stays session 116's ctest 142/142, 0 skipped, all
  gate comparisons SAME (next bullet). On branch a7-path-l rebuild_names.sh: check_names 1,726 cited / 0 gaps
  (`logs/rebuild_names_s117.log`).

- 2026-12-12 session 116: pre-merge gates s116u2e / s116u2eoff on branch a7-path-u2e d926660 vs c27d / c27doff
  (`private-reference/remediation/gates_s116u2e{,off}.out`): METRICS, LOG, STATE, STEPS, IDLE METRICS, IDLE LOG, IDLE STATE all SAME;
  ctest 142/142, 0 skipped. Master 2120c57's tree is identical to d926660 (no post-merge rerun). check_names 1,720 cited / 0 gaps.
  Focused: `user_answer` ok (0 failures) with PES_DATA / PES_PRIVATE set.

- 2026-12-12 session 115 (no audit / gate comparison run; no production code change): full ctest on branch s115-probe101 043d182
  (build-opt, `logs/ctest_s115.txt`): ctest 142/142, 0 skipped; focused `user_answer` ok (0 failures) with PES_DATA / PES_PRIVATE set; check_names 1,710 cited / 0 gaps on master (gates.sh pre-ctest block run alone).

- 2026-12-11 session 114: pre-merge gates s114u2d / s114u2doff on branch a7-path-u2d c5dd3b0 (`logs/gates_s114u2d*.log`): METRICS,
  LOG, STATE, STEPS, IDLE METRICS, IDLE LOG, IDLE STATE all SAME; ctest 142/142, 0 skipped. Post-merge gates s114pm / s114pmoff on master
  bc66250 (tree identical to c5dd3b0): every comparison SAME; ctest 141/142 in each, the failure `names_cover_findings` on a stale db
  (seed files newer after the checkout; message "db older than db/seeds/a7s114.tsv ..."), passing after `rebuild_names.sh` on master
  (1,710 cited / 0 gaps; the single test rerun 1/1). Focused: `user_answer` ok (0 failures) with PES_DATA / PES_PRIVATE set.

- 2026-12-11 session 113: pre-merge gates s113u2c / s113u2coff on branch a7-path-u2c 3a4271f and post-merge gates s113pm / s113pmoff
  on master a9171ae, all vs c27d / c27doff (`logs/gates_s113*.log`): METRICS, LOG, STATE, STEPS, IDLE METRICS, IDLE LOG, IDLE STATE
  all SAME; ctest 142/142, 0 skipped in each run. check_names 1,700 cited / 0 gaps after rebuild_names.sh (rerun after the merge).
  Focused: `user_answer` ok (0 failures) with PES_DATA / PES_PRIVATE set.

- 2026-12-11 session 112: pre-merge gates s112u2a / s112u2aoff on branch a7-path-u2a 3f14fa3 and post-merge gates s112pm /
  s112pmoff on master 08abc37, all vs c27d / c27doff (`logs/gates_s112*.log`): METRICS, LOG, STATE, STEPS, IDLE METRICS, IDLE LOG,
  IDLE STATE all SAME; ctest 142/142, 0 skipped in each run. check_names 1,696 cited / 0 gaps after rebuild_names.sh.

- 2026-12-11 session 111, branch a7-path-u2a at 5586900 (code; 885f9b7 adds only the save-version pin in user_renewal_unit and docs):
  gates s111u2b / s111u2boff vs c27d / c27doff (`logs/gates_s111u2b{,off}.log`): METRICS, LOG, STATE, STEPS, IDLE METRICS, IDLE LOG,
  IDLE STATE all SAME; ctest in those runs 141/142 (user_renewal_unit's version pin `== 20`), then after the pin at 885f9b7 a full
  ctest 142/142, 0 skipped (gates not rerun on 885f9b7: test-only change). check_names 1,696 cited / 0 gaps. The earlier runs
  s111u2a / s111u2aoff are void (the build failed on world_state.h's size guard; stale test binaries).

- 2026-12-11 session 108: C27d post-merge gates s108pm / s108pmoff vs c27d / c27doff on master e7fc32a (code): ctest 141/141, 0
  skipped; METRICS, LOG, STATE, STEPS, IDLE METRICS, IDLE LOG, IDLE STATE all SAME. check_names 1,648 cited / 0 gaps. Before:
  s108c / s108coff (the reference runs), control s108b / s108boff and experiment s108fpc / s108fpcoff (identical state files).

- 2026-12-10 session 107, branch a7-path-u1 at 016ab17 (NOT clean): gates s107u1 / s107u1off vs c27c / c27coff: build ok; ctest
  136/139, 0 skipped, failing world_diff, clubpass_search, original_lineup (all on Player::f147, the +0x144 bit 30 evidence in
  FINDINGS "session 107 (continued)"); METRICS, LOG, STEPS SAME (both audits); STATE differs only by the added player_147 component
  (20 checkpoints per run) and "all" (`private-reference/remediation/run_s107u1{,off}.log`). check_names 1,636 cited / 0 gaps.
  Master c89a257 (docs and seeds only since b5aa30e): no gates run.

- 2026-12-10 session 106: C27c post-merge gates s106pm / s106pmoff vs c27c / c27coff on master b5aa30e: every comparison SAME, 0
  skipped; ctest 137/138 with names_cover_findings failing on a stale db after the merge, passing after the db rebuild. Pre-merge
  s106f6 / s106f6off on bb56944: ctest 138/138, 0 skipped (the reference runs). Master-start gates s106 / s106off vs C27b: all SAME.

- 2026-12-09 session 102 later: A7 item 1 changed no code (FINDINGS, seeds a7s102, notes): no gates run; check_names 1,560 cited /
  0 gaps after rebuild_names.sh.

- 2026-12-08 session 102: C27 post-merge gates s102pm / s102pmoff vs c27 / c27off on master b7ba652: ctest 136/136, 0 skipped, all
  SAME. Reproduction s102rep / s102repoff on 03f19c8 all SAME. check_names 1,552 cited / 0 gaps.

- 2026-12-09 session 99: A7 stage 1 branch gates s99a7 / s99a7off (worktree, 134 run, pesemu_relocated skipped) and post-merge
  s99pm / s99pmoff on master 0d82852 (ctest 134/134, 0 skipped); stage 2a gates s99s2a / s99s2aoff (134/134): all SAME vs c26b /
  c26boff (`logs/gates_s99*.out`). check_names 1,544 cited / 0 gaps.

- Session 98 changed no code or baseline (A7 reads, seeds, FINDINGS, docs, guide v5): no gates run; check_names 1,528 cited / 0 gaps.
  Master at the end of session 98: see `git log` (guide v5 commits 12ccf86, 52f3c80).

- 2026-12-07 session 97: C26b reproduction on branch 575847b, s97rep / s97repoff vs c26b / c26boff: ctest 133/133 (pesemu_relocated
  skipped, worktree), all SAME. Post-merge on master 815ae00, s97pm / s97pmoff: ctest 133/133, 0 skipped, all SAME
  (`private-reference/remediation/s97*.out`).

- 2026-12-07 session 96 (later): master 4020d7b post-merge gates s96pm / s96pmoff vs c26do / c26dooff: ctest 132/132 each, all SAME.
  f149 (merged 04af897): gates s96f149{,off}: only the players state component differs (refs refreshed). Master after 04af897 changes
  docs only. Branch c26b-leave: s96c26b{,off} differ by design (report).

- 2026-12-07 session 96: post-merge C26a gates on master 317037b, s96m1 / s96m2 (vs c26a) and s96m1off / s96m2off (vs c26aoff): build
  ok; ctest 131/131 passed, 0 failed, 0 skipped each; all comparisons SAME (`logs/gates_s96m*.out`). Branch c26-daysout: s96do /
  s96dooff, ctest 132/132; idle state differs with scouting on (report).

- 2026-12-07: gates s94fix (vs c25) and s94fixoff (vs c25off) on the late-July fix (master 6aa2261): build ok; ctest 131/131 passed,
  0 failed, 0 skipped each; standard and idle audits METRICS, LOG, STATE, STEPS SAME (`private-reference/remediation/gates_s94fix{,off}.out`).
  Earlier the same day: u9merge / u9mergeoff on baaccba, the same result. Branch s94-release-uncond: gates s94unc / s94uncoff differ
  (decision pending).

Follow the efficiency rules in `CLAUDE.md`: one primary session, no forks, local scripts for bulk data, summaries only.
