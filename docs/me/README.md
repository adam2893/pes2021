# Match engine (ME) preliminary investigation

Started 2026-12-22 on branch `worktree-match-engine` (from master 994da36). Brief: `PES 2021 — Match Engine and AI
Reconstruction.md` (repo root of this branch). This is feasibility research, not the start of the ME milestone; S1b stays the
primary project. Nothing here is merged until the user approves integration.

| File | Holds |
|---|---|
| `docs/me/README.md` | scope, decisions, acceptance criteria, order of work |
| `docs/me/findings.md` | evidence and results (this branch's stand-in for FINDINGS.md) |
| `docs/me/handoff.md` | current state and next action |
| `docs/me/roadmap.md` | feasibility assessment, coverage by subsystem, proposed ME milestones |
| `docs/me/vm-session-1.md` | the one planned read-only capture session, with the user's steps |
| `docs/me/poc-ball-criteria.md` | ball proof of concept: criteria and what its result means |
| `docs/me/f1-math-criteria.md` | exact Windows mathematics: criteria, results, rules for later ports |
| `docs/me/animation.md` | animation files, root motion, how a clip is chosen, what is open |
| `docs/me/slice-a.md`, `slice-a-report.md` | ball contacts and kicks: criteria, results, report |
| `docs/me/slice-b.md`, `slice-b-report.md`, `slice-b-functions.tsv` | one player: packages, criteria, results, report, list of functions |
| `docs/me/vm-lab.md` | the lab copy of the game: unattended matches, scripted player |
| `docs/me/naming-proposals.tsv` | proposed function names, in seed format; moved to `db/seeds` only at integration |
| `private-reference/me/` | everything derived from Konami binaries: outputs, decompiles, notes |

## Decisions (user, 2026-12-22)

The user approved a revised plan with these terms:

1. This parallel session is an exception to the one-session rule and to the roadmap order. S1b keeps priority.
2. S1b has VM priority. This work uses reserved windows only. The feasibility of a second VM gets a short check.
3. Controlled RNG writes and experimental hooks are allowed in isolated test sessions. Unmodified reference captures are kept,
   every intervention is recorded, restoration steps are written first, and instrumented results are labelled as such. The primary
   executable is never modified, so a Sider-based hook needs a separate copy of the game. Debugger RNG writes are tried first.
   The Denuvo and startup-protector rules are unchanged.
4. The VM input replayer is off hold for this work.
5. PS4-derived logic is accepted as evidence where no Windows reading is available. Findings are labelled Windows-confirmed,
   PS4-derived, cross-platform corroborated or behaviourally validated. PS4-only logic stays out of `src/game/` until a Windows
   reading or a capture supports it.
6. Shared FINDINGS.md, `rebuild_names.sh`, `docs/session-handoff.md`, `docs/user-decisions.md` and master stay untouched until
   integration is approved. Naming proposals go to `docs/me/`, not to `db/seeds`.
7. The limits of two heavy jobs and one Ghidra run count this session and the S1b session together. This session uses its own IDA
   copies.
8. Baseline is a build plus ctest. The full `gates.sh` waits for integration.

### Second message (user, 2026-12-22, after the ball proof of concept)

9. The read-only captures are approved once S1b releases the VM. They are consolidated into one session with exact steps.
10. Before any further manual play is requested, the captures must be checked for their use as a base for automated experiments.
11. Research priorities: player update chain and kick launch; every source of randomness, clock use and thread order; whether the
    state blocks suffice for restoration; set-piece practice data as repeatable scenarios; how far the oracle can reach (movement,
    kicks, AI); protected-code coverage by subsystem.
12. The roadmap makes automated experimentation, differential testing and snapshot / replay its foundation milestones.
13. The ball proof of concept and its evidence stay as they are. No expansion into full engine work.
14. Everything stays off master until the user has reviewed it.

### Third message (user, 2026-12-22, roadmap approved)

15. The roadmap and its foundation-first order are approved. F1 starts now. This is still a preliminary parallel workstream, not the formal
    ME milestone.
16. Animation formats and root motion are investigated now, beside the foundation work, because they are the largest technical risk.
    Existing community research and tools are checked before any format is reconstructed again.
17. F1 criteria must cover the Windows library variant, the floating-point environment, SIMD behaviour, special values and compiler
    differences. **Exhaustive proof and sampled comparison are always reported as different things.** A million equal results are strong
    evidence, not proof.
18. The six unread clock functions and other possible sources of non-repeatable results are investigated. That online play is
    synchronised does not establish that offline play repeats; only an experiment does.
19. VM session 1 is approved as documented and coordinated with S1b. The input replayer's last game test joins the same session where that does
    not compromise the reference captures.
20. Captured match memory must be reusable for emulation, differential testing and controlled experiments.
21. A separate game copy for seed writes and edited practice data is approved in principle, isolated from the original installation and S1b.
22. No further work on a second VM unless real contention justifies it.
23. The complete verification suite runs on the final unchanged branch before integration approval is requested.
24. Overarching: the reconstruction needs as little manual play from the user as technically possible.

### Fourth message (user, 2026-12-24, integration)

25. The branch may be merged into master after the full gates on the latest master, with a short public progress entry; coordinated with S1c. The gates run once more on master.
26. `sqrtf` may join `CRT_PURE` if it does no more than return a number. It does more for a negative number: the library also sets its error number and the floating-point control word. The user then
    approved it (2026-12-24) with a guard: the oracle stops at a negative argument, whatever answers the import.
27. The repeat of a whole match is shown for more numbers, and for one match with other teams and rain. Real differences and recorder artefacts are told apart.
28. Images of penalties and other set pieces go on without a person. Scripted input and practice scenes are tried before the user is asked to play. A virtual controller would need a driver on the VM: ask first.
29. Memory images are compressed before the backup; free space is checked. The history on Gitea is not rewritten.
30. Checks of the original engine and functions of the portable engine are always reported apart.

### Fifth message (user, 2026-12-24, start of slice A)

31. The plan by slices is approved. Slice A (M1 and M2) starts at once in this worktree, in parallel with S1d; real portable C++ first. Criteria: `slice-a.md`.
32. Both kinds of proof stay: function against function, and the port inside an offline frame.
33. The shared match state grows step by step and must have room for players, animation, goalkeepers, team play and referee. No shortcut that later slices would have to rewrite.
34. The open foundation experiments go on beside it, but slice A does not wait for rare events.
35. Progress is reported in five steps: identified, understood, verified, ported, integrated.
36. At the end of slice A: one report with coverage, results, limits, architecture decisions and a new estimate of feasibility and work for slices B to E. Merging into master needs approval.

### Sixth message (user, 2026-12-25, slice A accepted, slice B starts)

37. Slice A is accepted within its scope and limits and merged into master. Small discrepancies that are described well enough do not hold up a closure.
38. **Fidelity:** the aim is a faithful, working, playable and extendable PES 2021. Exact reconstruction is preferred where it is practical and in proportion; it is not required everywhere. Behavioural or mixed parts are allowed where an exact one would cost far too much, when their play is checked
    against the original well enough. Fidelity counts most in ball physics, movement, dribbling, shooting, passing, play driven by animation, and tactical decisions. Known differences are written down. How faithful a part is and how well that is checked stay two statements. No programme to remove
    every approximation, and no closed milestone is reopened for fidelity alone.
39. Slice D: one typical decision of the computer is ported as a sample; then a recommendation (exact, mixed, behavioural).
40. Slice B, player movement and ball control: first a full inventory of functions, a map of what depends on what, and a new estimate; then a report of eleven points before the port. No goalkeeper, opponent, referee or team play.
41. `MatchState` is extended, not doubled. Snapshot, restore and replay stay. The rules of play stay apart from picture, controller hardware and test policies. Animation and movement data are read from the user's installed game if possible; changed files must work without a new build.
42. Automation first: scripted input and repeatable scenes in the lab copy (movement, dribbling, trapping, shots, skill moves). Manual play is the last resort, in as few sessions as possible.
43. Result of slice B: a demonstration without a window in which one player moves, controls the ball, dribbles and kicks with portable code only, together with slice A.
44. Related work in groups, focused tests while developing, few full chains. The test machine, the emulator and long runs are agreed with the S1e session.

### Seventh message (user, 2026-12-25, plan of slice B approved)

45. Slice B is approved as planned in `slice-b.md`: nine packages, criteria, estimate, behavioural mixing of clips, automation first. Work goes on through all packages without further approval; the user is asked only for a significant architectural decision, a technical blocker or a change of scope.
46. The action request is the shared boundary between players steered by a person and the later computer decisions. It must stay one interface.
47. Early, before the movement architecture is final: what 0x1406F19F0 does to play. Early enough for B8: why a scripted skill command is refused.
48. A function is left out only after the switch-off test has been repeated in movement, dribbling, trapping and skill scenes.
49. Besides the five-second test, longer stretches are followed to see how position drifts and whether the mixing of clips changes play.
50. Timing of clips, contact of the feet, choice of clips and transitions are kept as far as play depends on them. Cosmetic differences are acceptable.
51. The "super cancel" is rebuilt from its visible effect if that is practical, otherwise documented as unsupported.
52. Data are loaded at run time and later mod archives win. `MatchState`, snapshot, restore and replay are extended.
53. Exact, behavioural, unsupported and unverified are kept apart. No effort on small numerical differences out of proportion to their effect on play.
54. One unattended lab session is approved, at a time agreed with the S1e session. A person with a controller only if the automatic ways fail.
55. Demonstrations in between, after B1 to B4 and after B1 to B6. Focused checks while developing, the full chain before and after the merge. Merging into master still needs approval.

### Eighth message (user, 2026-12-26, playable steps for the whole project)

The full text is in `docs/user-decisions.md` and in the guide, 18.15.

56. Each large step ends, where practical, with something the user can play, watch or operate, joined to the parts that exist. This is planned for slices C to E; slice B keeps its plan and gets the test view as a small step after it.
57. Four verdicts, each on its own: automated correctness, fidelity, integration, play. An impression from play starts a comparison with the original, never tuning.
58. Tests by a person have a written task list of 15 to 30 minutes and an entry in `docs/playtests.md`. What went wrong can be played again from a file; a confirmed fault becomes a test where practical.
59. Placeholders are named as such in program and documents, stand in `docs/s1b-obligations.md`, section 10, and go before the slice that replaces them closes.

### Ninth message (user, 2026-12-26, night of 26 to 27 December)

60. Work goes on without the user: rest of slice B, open differences, the approved checks. If slice B passes: its verified commit is kept, documents and the text of the public progress page are brought up to date, slices C to E are planned again with playable steps and hours, and the test view is
    built, with instructions, a short task list and a program that stays runnable.
61. The user's own test does not hold up independent work. Slice C may begin on a branch of its own; slice B's verified state stays as it is.
62. No weaker standards, no arbitrary approximations to pass a test, no quiet change of a reference. A blocker that needs the user is written down, and other work goes on.

### Tenth message (user, 2026-12-28, slice B merged)

63. Slice B is merged into master, pushed and shown on the public page. This approves the integration and further work, **not** every fidelity criterion.
64. Open and named as such: planted faults that go unnoticed (ME-B16, sorted by program first), the five-second target (ME-B10, measured again after slices C and D), the right stick in the running game (ME-B5), the user's own test (ME-B17). No test and no criterion is weakened.
65. The foot meeting the ball as in the original is a requirement of slice C (ME-B6). The effect is required, not a copy of the two functions.
66. The five functions without effect are a finding for four scenes, not a proof.
67. Slice C goes on without a break. Duels need longer recordings of the original and a comparison of whole joined frames, not only of single functions.
68. The public page keeps built, integrated, verified and remaining fidelity work apart.
69. (2027-01-01) The 99 % of the overlap (C-1) is not waived, and nobody may assume that the physics behind it is unnecessary. Planted faults that nobody notices are sorted into equivalent, unreachable, not compiling, not covered by a test, and real differences.
70. After the merge of slice C, slice D is estimated anew from the pace measured in slice C and the functions that already exist. The aim is the shortest path, supported by evidence, to a match of eleven against eleven that can be watched, without lower fidelity and without invented play.
71. The ragdoll and the 49 other misses are mandatory work with a milestone and measurable criteria (M10, ME-C4, ME-C14). Slice C may be merged with its fidelity criterion expressly open once it is shown that slice D does not rest on them; until they are closed it is not called fully verified.
72. (2027-01-01) Slice C is merged into master. The approval covers integration, not full fidelity. Open by name: the 99 % of the overlap, ME-C4, ME-C14, the ball's speed after a parry (ME-C16), the user's tests V1 to V3.
73. (2027-01-01) Slice D starts with the formation layer. Order: first a match of eleven against eleven that can be watched and runs by itself, as early as possible; then the rest of the team's thinking and its verification. The estimate of 100,700 instructions rests on one scene of 300 frames and is provisional; it is refined as more of the original's own frames are measured, without holding up the work.

## Validation classes

Every result names the class it has reached. A higher class is never implied by a lower one.

| Class | Meaning | Reached so far |
|---|---|---|
| V1 bit-exact | the port equals the original function in the oracle, bit for bit, on the tested inputs | the Windows library's and the game's own mathematics (functions of one number: every input); ball constants and the whole ball state, rotation included, in flight, bounce and roll |
| V2 tolerance | the port equals the original within a stated tolerance | nothing at present (ball rotation was here until F1) |
| V3 emulator-observed | the original function ran in the oracle and did what the reading says; nothing is ported | kick launch and the forced-kick constants; kicks from a controller message in whole frames |
| V4 live-game | compared with a recording of the unmodified running game | the ported ball between two contacts, as computed and as the match sees it (position, velocity, rotation). For the original's own code in the oracle: 507 frames of a match with the ball at rest, all recorded values |

Static readings without a run belong to none of these classes. They carry `confirmed | probable | guess` only.

## Step 1: per-frame match update and protected-code coverage

Question: can the code that runs every match frame be read in the pinned Windows executable?

Static sources: PS4 for the scheduler chain (already read, `private-reference/enrichment/me/sched/notes.md`), Windows for the
result (RTTI, virtual tables, call graph, relocation classifier).

Acceptance criteria, stated before the work:

- S1-1 The Windows functions that the match setup registers per frame are listed: for each target (player, referee, ball, main, sub,
  control) the class, its virtual table and the two execution slots, each with its evidence. A target that cannot be identified is
  listed as open, not dropped.
- S1-2 Protected-code counts are reported per subsystem and per call depth, for all reached functions, split into ordinary code,
  relocated bodies the classifier lists as eligible, and everything else (out of bounds). Direct calls and virtual calls resolved
  through known tables are counted separately. Unresolved indirect calls are counted and reported as a limit.
- S1-3 The method is checked against a control: the same counts for a region already known to be readable (the referee functions).
- S1-4 No out-of-bounds body is read or executed.

Go / no-go, reported to the user when step 1 ends:

- **Go:** the execution slots of ball and player, and the bulk of what they reach, are ordinary or eligible.
- **Go with PS4:** the entry slots or a named subsystem are out of bounds, but their PS4 twins are identified.
- **No-go for a subsystem:** out of bounds on Windows and no PS4 twin.

## Step 2: ball, player and match-state maps

- S2-1 Each structure field listed has an offset, width, reader or writer address and a confidence. Community offsets (Handball mod)
  are checked against our own reading before they rise above `guess`.
- S2-2 The writer of ball position and velocity is identified, or listed as open with the candidates.

## Step 3: ball free flight and bounce (criteria are written before any code, after step 2)

Limit: if the ball update cannot be isolated with identified inputs, outputs and constants after two distinct approaches, the work
moves to the fallback, foul severity against recorded cases.
