# S1d plan: news, messages and story events (proposal, 2026-12-24)

Status: **proposal, waiting for the user's approval.** Offline research may start before that; no gameplay change of S1d is merged without approval (user, 2026-12-23).
The acceptance criteria are those of milestones N0 to N5 in `docs/ml-career-lifecycle-plan.md`; this file orders the work and names the evidence. Inventory: `docs/s1d-inventory.md`.

Gameplay goal: the manager gets the original's messages on the right day, with the right content and the right lifetime, and the meetings and story events of a career happen for the original's reasons. The messages are data; the original screens show them later (UI stage).

## 1. What exists

- The message store (200 records, free-slot rule, caps, clearing) is part of the career state and of the save; the purge at a stop is ported and equals 70 one-day capture pairs (N1, first part of N3).
- Both posting functions are scanned: 114 call sites, 111 with a known message id. Three ids seen in captures have no poster yet (0x13, 0x1A, 0x2A).
- Captures: every full state dump holds the store. Consecutive days of probes 38, 40, 42, 43, 44 and 45 show about 200 posts, so most groups can be checked without the test machine.
- Known gaps: what frees message 0x1B after 70 to 85 days; which removals come from the manager reading a message.

## 2. Work packages

| Package | Content | Evidence | Changes references? |
|---|---|---|---|
| **A. Catalogue** (no game code) | One row per message id: poster, trigger, payload, lifetime, and whether the career already holds the state it needs. The unresolved sites are read. **Story scenes:** the shared parts of the 205 judge classes (`mode::offline::ScenarioJudge`, 17 groups): when they are asked, what they test, how a scene is chosen, and whether a scene changes the career | IDA on both platforms; captures by day pairs | no |
| **B. Messages from rules the port already has** | Transfers and contracts (0x1C, 0x1F, 0x23, 0x2E, 0x3F, 0x40 to 0x42, 0x52, 0x53), scouting (0xB, 0x2F), youth and retirement (0x16, 1), injuries (4, 8, 9), objectives (0x54, 0x56, 0x57), competitions (0x1B, 0x5C), training (0x32, 0x33) | day pairs of the captures: same ids, payloads and order | yes, once: the store is part of the state hash; no effect on play is expected |
| **C. Lifetime** | The event-0x19 purge, removal by reading or answering, answers and their time limits, the release of 0x1B | static; emulation of the purges on captured stores | with B |
| **D. Rules behind messages that change play** | Payments of players' bonus clauses and resale shares (S1b-D1, 0x140F7A710 and 0x140F7ADA0), the events after a player joins, the year's award player (S1c-D2) with the wages that read it (D2) | static, emulation, probe 114 for the payments | yes |
| **E. Owner meetings and season objectives** (N5) | Assignment of objectives after the first season, the meeting's trigger and outcome, job security. Dismissal itself is S1e | static, emulation; captures at two season starts | yes |
| **F. Story scenes** | The judges, group by group, for the groups whose career state exists (season objectives, league start and end, derbies, deadline day, renewals, injuries). A scene is an event with its parameters; the picture and dialogue belong to the UI stage. The groups that need match results (locker room, late league results) follow the match engine; dismissal goes with S1e | static with emulation of the original judges on captured states, as for the 88 owner objectives in S1c | only if a scene changes the career |
| **G. Text** (N4) | From message id and payload to the text of the installed game; nothing embedded | the user's own game files | no |

Order: A first, because its table decides the content of B to F. Then B with C, then D, E and F. G does not depend on the others. After A the size of F is known; the plan is then corrected once.

## 3. Rules taken over from S1c

One reference change per combined run, search on only; a rule no capture shows closes by emulator agreement on meaningful inputs; confidence and evidence type are stated together; first difference per commit with a proved cause.

## 4. Test machine

Not needed for A to D. Rows 17 and 18 of `docs/vm-capture-queue.md` (owner meeting at a season boundary, dismissal) belong to E and S1e and are staged only after their static reading.

## 5. Not part of S1d

Job offers, club and national-team changes, dismissal (S1e); the message screens (UI); rules that need match results (ME).
