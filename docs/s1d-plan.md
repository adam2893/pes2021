# S1d plan: news, messages and story events

Status: **closed on 2026-12-25** (`docs/s1d-closure-report.md`). The plan was approved by the user on 2026-12-24 (order of work and the rules in section 6). Package A is done; this is the one update of the plan that was agreed for after it.
**Packages B and C are written** (2026-12-24, FINDINGS "S1d packages B and C"). Two departures from this plan: messages 0x1D and 0x52 are read and unit-tested but not run in the emulator, because no capture holds the tracker's runtime objects; 0x4F moved to package D. **Package D is written** (2026-12-24, FINDINGS "S1d package D"; the rules no capture shows agree with the original code in the emulator, 8,672 cases), without the emergency signing (S1D-6), message 0x3A (S1D-7) and, at first, the players of the year (S1c-D2; written 2026-12-25, FINDINGS "S1d package D, the players of the year"). **Packages E and F are written** (2026-12-24, FINDINGS "S1d packages E and F"): 104 of the 122 scenes of today's career state, among them every scene that changes the career. **Package G is written** (2026-12-25, FINDINGS "S1d package G"). The checklist for the closure is section 9. New for integration 2: obligations S1D-3 and S1D-4. S1D-5, the first July of a career that starts in August, is done after B and C as its own commit; it changes the fresh-career references.
The acceptance criteria are those of milestones N0 to N5 in `docs/ml-career-lifecycle-plan.md`, made concrete in section 4. Catalogue: `docs/s1d-inventory.md`, `docs/s1d-messages.tsv`, `docs/s1d-scenes.tsv`.

Gameplay goal: the manager gets the original's messages on the right day, with the right content and the right lifetime, and the meetings and story events of a career happen for the original's reasons and with the original's effects. The messages and scenes are data; the original screens show them later (UI stage).

## 1. What package A changed in the plan

- **Every message has a poster** (88 ids). 41 need only their storing, 5 come from a user action, 13 need a missing rule, 2 belong to the scenes. 27 are outside S1d: 16 never occur in a Master League career, 9 belong to S1e, 2 to the match engine.
- **The scenes are fewer than they look:** of 205 classes 67 can never be shown, 122 work with today's career state, 16 belong to other stages. The 122 share one frame and about 40 conditions.
- **Scenes change the career**, which the first plan did not know: followers (income), a match point factor, a player's morale, the season's objective. 52 of the 122 do (35 numbers, 17 objectives), and the player valuation reads scene 71. One more leads to a dismissal (S1e). So package F is gameplay, not only presentation.
- **The effect comes when the manager closes the scene.** A career without a person needs a rule for that (section 5).
- Coaches change clubs at the start of each window; the port does not do this. Handed to S1e (obligation S1D-1), because it shares the component of the job offers.

## 2. Work packages and workload

| Package | Content now known | Size | Changes references? |
|---|---|---|---|
| **A. Catalogue** | done 2026-12-24 | | no |
| **B. Messages from existing rules** | 41 ids: moves 6, negotiations and contracts 12, competitions and rankings 8, objectives 3, scouting 3, injuries 3, youth and retirement 2, growth and team training 2, bonus and monthly report 2 | one shared posting helper; each rule stores its record at its own place | yes: the store is in the state hash; no effect on play |
| **C. Lifetime and user actions** | purge at event 0x19, the two removals by player, the 5 user-action messages as inputs, release of 0x1B | 3 rules, 1 input type | with B |
| **D. Missing rules behind messages** | awards of a match day (0x0F raises the player's rating, 0x11, 0x13), condition check (0x29 to 0x2C), position training (0x34, 0x35), emergency signing (0x1E), role change (0x39), monthly best eleven (0x63), 0x3A; bonus clauses and resale shares (S1b-D1), events after a player joins, the year's award player (S1c-D2) | 7 message rules and 3 inherited obligations | yes |
| **E. Owner meetings and objectives** | the 27 SeasonObjective scenes with `OwnerObjective_AssignSeason`, which the port has; result of the objectives | done together with F | yes |
| **F. Story scenes** | scene records in the career state and the save (new version), scheduler, series rule, effects, about 40 shared conditions, 122 tests | F1 frame, first conference, objectives, pre-season, deadline day (44 scenes); F2 league start, turnover, robbery, purchase, renewal, release (25); F3 derbies, league end, locker room, others (53) | yes |
| **G. Text** | from message id, scene id and payload to the text of the installed game; nothing embedded | formats of the text files | no |

Dependencies: C needs B's helper. F needs the messages 0x6E to 0x70 (C) for the renewal and release scenes, and 0x73 / 0x74 are posted by F. E is part of F1. D is independent of F. G needs the tables of A only.

## 3. Combined integrations

1. **Integration 1: B and C.** One reference change. Expected difference: only the message store. Any other difference is an error.
2. **Integration 2: D, E and F.** One reference change and one save version. First difference per commit with a proved cause.
3. **G** joins whichever integration is open when it is ready; it changes no reference.

Each integration is one full chain (about 20 minutes) before and one after the merge. The merge order is agreed with the match-engine session; references and merges wait for the user's approval.

## 4. Acceptance criteria

| Package | Accepted when |
|---|---|
| B, C | on consecutive capture days every post and removal of these ids agrees in id, payload and order, or the difference is explained by a user action; ids no capture shows agree with the original function in the emulator on at least one day that posts and one that does not |
| D | each rule equals the original function in the emulator on captured states with a positive count; capture days where they exist |
| F, E | the start states equal the two captures; each ported test equals the original test in the emulator on captured states, with at least one state where it holds and one where it does not; the factor's steps in the captures (30, 35, 40 ... 100) come out of the port where the capture gives the scenes |
| F, bounded | **required:** the frame, every scene that changes the career (52, and scene 71) and the scenes these depend on through their series. **Wanted:** the other scenes. A test that cannot be checked on a captured or prepared state stays closed, is listed with its reason and does not hold the milestone |
| G | every message and scene of B to F finds its text in the installed game; a missing text is reported |
| all | full test suite, no weakened test, save and reload equal, two runs equal, old references kept |

Evidence is written per row of the two tables: runtime-confirmed, emulator-confirmed, static or provisional.

## 5. Closing a scene without a person

The original stops at a scene until the manager closes it, so a day cannot pass with an open scene. The port keeps that rule for a career a person plays: the run stops at the scene, the answer is an input, and its effect comes at the close (`ml/scenes.h`).

For a career that runs by itself the user approved on 2026-12-25 "always the first answer", with these conditions, all met:

| Condition | How it is met |
|---|---|
| An automation policy, not original behaviour | the rules have no default answer; the policies are a file of their own (`ml/scene_automation.h`) which says so, and the caller must choose one |
| The original's pause and answers stay for played careers | without a policy `run_until` returns at the scene, `run_day` and the save refuse to go on; a wrong or missing answer changes nothing |
| Scripted tests can answer differently and check the consequences | `scripted_answers`; tests `scenes` (all answers of all ported asking scenes) and `scene_career`; the audits take `PES_AUDIT_SCENES` |
| The differences are documented | FINDINGS "S1d closing work": three five-season careers with the first, second and third answer |

## 6. Rules (user, 2026-12-24, and S1c)

- Reuse captures, original-code emulation and external references; related work and verification runs together; test machine only when nothing else can answer.
- Gameplay logic apart from presentation. Evidence types kept apart.
- Bounded scope: rare scenes do not delay the milestone.
- Offline work goes on without questions; reference promotions and merges are asked.
- One reference change per combined run, search on only; first difference per commit with a proved cause.

## 7. Estimated completion time

This is the working time of this session, without waiting for approvals or for the shared computer. Basis: the five packages of S1c took 17 hours from the approved plan to the green chain (23 December 18:47 to 24 December 11:45).

| Step | Hours |
|---|---|
| B and C with integration 1 | 4 to 5 |
| D | 4 to 5 |
| E and F with integration 2 | 6 to 8 |
| G | 1 to 2 |
| **Together** | **15 to 20** |

The least certain part is F: how many of the 122 tests hold on a state we have.

## 8. Not part of S1d

Job offers, club and national-team changes, dismissal and the coach market (S1e); the message and scene screens (UI); six scenes that need a player's match statistics, injuries in a played match and the locker room of a played match (match engine).

## 9. Closure checklist (2026-12-25, after packages E, F and G)

| Criterion (section 4) | State | Evidence and limits |
|---|---|---|
| A. Catalogue | done | 88 message ids, 205 scenes |
| B, C. Messages and their lifetime | done, on master | 44 of 47 planned messages with integration 1; 0x4F and the messages of new rules came with D and F. Outside: 0x1E (S1D-6), 0x3A (S1D-7) |
| D. Missing rules | done | awards, match statistics, skill training, better terms, bonus clauses, play-off ties, players of the year; each rule equal to the original code in the emulator, captures where they exist. The star players' wage of S1b is complete and equals all 17,719 renewed wages of four captures. The coach of the year needs coach records (S1D-9) |
| E, F. Required scenes | done | the frame, all scenes that change the career, scene 71 and the owner meetings; each test held and did not hold on a prepared or captured state |
| F. Wanted scenes | 104 of 122 | 18 stay closed with a reason, none changes the career: 16 need negotiation objects that no capture holds, 1 reads a setting of unknown meaning, 1 only chooses a camera. They are a presentation backlog of the UI milestone (S1D-11, user 2026-12-25). Accounting of all 205: `docs/s1d-inventory.md` |
| G. Texts | done | every message with a mail and every ported scene finds its text in four languages; 55 captured mails equal |
| Inherited: S1D-3, S1D-4, S1D-5 | done | S1D-5 on master, the other two with integration 2 |
| All: full chain on the branch | done | chain s147r on 09bfa94: 184 of 184 tests, resume equal, no missing competition, first difference per commit with its proved cause (FINDINGS "S1d packages D to G") |
| Approval of integration 2 | given 2026-12-25 | references ag5, fd6, ia2ag5; the merge; the automation policy of section 5; save version 36 |
| Before the closing (user, 2026-12-25) | done | star wages confirmed on four captures; all 205 scenes accounted for; answers of automatic careers apart from the rules |
| Merge, chain on master, progress records, PS4 export | done 2026-12-25 | merge 2e3f97a, chain s147s |
| Closing of S1d | **done 2026-12-25** | approved by the user on the condition of a green chain; report: `docs/s1d-closure-report.md` |
