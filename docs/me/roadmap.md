# Match engine: feasibility and proposed roadmap

Approved by the user on 2026-12-22 as the plan of the preliminary workstream (terms: `docs/me/README.md`, points 15 to 24). Evidence:
`docs/me/findings.md`. The formal ME milestone has not started. The career mode stays the primary project.

## Verdict

**Rebuilding the match engine from the Windows executable is feasible: probable.** Reasons:

- The code can be read: 39 of 15,303 match functions are blocked (0.25 %), and no major subsystem is blocked as a whole.
- One piece is done end to end. Ball flight, bounce and roll are ported and equal the original in the oracle, bit for bit on 72,000 states.
- The engine is built for two machines to compute the same online match from seeds and commands. An offline match continues from a memory image
  exactly as it did in the game (2026-12-23, `findings.md`, "a whole frame offline").
- The original functions can be run and compared offline, so most checks need neither the VM nor a person.

What could still change the verdict:

| Risk | Why it matters | What settles it |
|---|---|---|
| **Movement comes from animation data** | player positions are the root motion of animations. The formats are read and root motion is checked on all clips (`docs/me/animation.md`); **open is part of the code that selects clips** | A1, then M3 |
| Size | the player update alone reaches 1,960 functions and 167,690 instructions; the ported ball code is under 1 % of that | the pace of M1 and M2 |
| Oracle on live objects | 1,102 calls through pointers in the player update | **closed on 2026-12-23**: whole frames run from the match image |
| Last-bit mathematics | small differences grow over a match | **closed by F1** for the library version on the VM |
| Hidden clock or thread effects | a match might not repeat even with equal seeds | **mostly closed**: the frames replayed so far repeat exactly. Set pieces repeat too (corner, goal kick, throw-in, free kick shot). In the running game the waits around scenes (loading, screen effects) differ from start to start; they are held at fixed lengths in the lab copy (`findings.md`, "Why equal matches part"). Open: controller input |
| Blocked functions | up to 39 need PS4 pairing or stay unsupported | each when reached |

No calendar estimate is given: one finished subsystem is too little to calculate from.

## Which subsystems can be read

| Readable on Windows, nothing blocked | Readable, with single blocked functions |
|---|---|
| ball, match control, main, referee per frame, AI classes, goalkeeper animation | player (1), animation (1), team AI (3), ball-player AI (2), controller input (1), referee classes (4), replay (4), camera (5), match framework (20) |

PS4 evidence is needed for those single functions only, never for a whole subsystem. None is paired yet. PS4-only logic stays out of
`src/game/` until a Windows reading or a capture supports it.

## Foundation milestones

These come first. Their purpose is that every later subsystem is tested by machines, not by the user.

### F1 Exact mathematics

Own versions of the Windows library functions in use and of the game's own sine table and arctangent. Criteria and results:
`docs/me/f1-math-criteria.md`.
**Done when:** F1-1 to F1-10 there pass. Functions of one number are compared on **every** possible input; functions of two numbers are sampled
and reported as sampled.
**State:** done (F1-5 closed by VM session 1).
**Needs the user:** no.

### F2 Snapshot into the oracle

Load a memory image of a running match and run single update functions from it.
**Done when:** for ball, one player and one referee, one computed frame equals the next recorded frame, or every difference is explained;
and anything missing from the image stops the run with a clear message.
**State:** done on 2026-12-23, for the whole match and not only three objects: `match_frames.py`, ctest `match_frames`.
**Needs the user:** no more.

### F3 Recording and differential testing

The recorder and its decoder work (VM session 1). The real game, the original offline and the port write runs in one format, and `match_report.py` names the first frame,
object and field that differ between any two of them. It also computes the recorded part of the checksum that the game's own online check uses.
**Done when:** the report finds each of ten deliberate faults at the right frame and object, and two equal recordings give no difference.
**State:** done on 2026-12-23 (ctest `match_frames`; `findings.md`, "one report for the port, the original offline and the real game"). The port has only the ball so far.
**Needs the user:** no more.

### F4 Replay from seeds and commands

Rules for the port: all match state in plain values, all random numbers from named generators, no clock, saving and restoring is a copy.
For the original: write recorded seeds at match start in an isolated test session, and check that the match repeats.
**Done when:** the port gives the same checksum for every frame after a restore at any frame; and for the original, two runs with equal
seeds and no input stay equal for a full half, or the first difference is explained.
**State:** the half about the original is done on 2026-12-23: two starts of the game played the same first half, 19,857 frames, bit for bit (`findings.md`, "two starts of the game, one match"). On 2026-12-24 a whole match repeated, 43,671 recorded frames with a goal scene and half time, once the waits around the scenes are held at fixed lengths in the lab copy. The half about the
port needs a port with match state, so it stays open until M1.
**Needs the user:** no.

### F5 Automated experiments

An experiment is a small text file: situation, change, seeds, number of runs, what to measure. It runs in one of two places:

- **In the oracle** (from F2): thousands of runs of one function with one input changed. Example: shot error against shooting ability. Whole frames work too, with
  buttons pressed by a script (2026-12-23): about 30 seconds for one kick, 3 seconds when only the contact frame is repeated. The example is answered:
  how an ability becomes the size of a kick's error is read and checked (`findings.md`, 2026-12-23). **This half is done.**
- **In the game on the VM:** the input replayer drives the menus, the computer plays both teams, the recorder records, and a script restores the
  VM and fetches the files. Fixed scenarios use edited position files and the forced kick, only in a separate copy of the game.

**Done when:** ten matches run overnight without a person, every run is complete or marked failed, and the VM is restored after each.
**State:** met on 2026-12-24: eight complete, two marked failed because the game started too slowly (`findings.md`, "ten matches in one night").
**Needs the user:** no. The separate game copy was approved on 2026-12-22 and exists since 2026-12-23. In Coach Mode the computer plays both teams, so the keys of a match
are only the menus; the input replayer sends them.

### A1 Animation selection (early, next to the foundation)

Moved forward from M3 because it is the largest risk. The formats are done, and so is the chain from the player's decision to the clip
for one kind of movement (`docs/me/animation.md`). How running clips are blended and become positions, and how fast and how sharply a player runs, is known since 2026-12-23. What costs and refills energy is known too. The conditions of the other movement
states and how contact points correct the root belong to M3: one large function per state. All of it can be tried on offline frames, without more play.
**Done when:** for one kind of movement (running without the ball) the chain from request to clip number to root position is read, and the
original functions run in the oracle on a match image give the recorded positions (they do, 2026-12-23); or the reason why not is written down. **Met on 2026-12-23** for running without the ball.
**Stop rule:** reading only until the image exists. No port before M3.
**Needs the user:** no, apart from VM session 1.

Order: F1, F2 and F3 are done, and A1 for running without the ball. F5's oracle half is done too. F4's game half and F5's VM half run in the separate game copy
(`vm-lab.md`).

## Subsystem milestones after the foundation

Each one follows the same path: criteria, reading, oracle cases, port, deliberate faults, comparison with a recording.

| | Subsystem | Size (functions / instructions) | Depends on |
|---|---|---|---|
| M1 | Ball complete: contact with players, posts, net; path observers | 90 / 4,723 | F1, F3 |
| M2 | Kick: solver, parameters by action, error from ability | 57 / 8,395 and more | M1 |
| M3 | Player movement: selection, blending, root motion | 476 / 57,279 and more | F2, A1 |
| M4 | Commands: controller to player action | 97 / 3,519 | M3 |
| M5 | Player decisions | 1,064 / 55,451 | M2, M3 |
| M6 | Goalkeepers | 1,006 functions (animation part) | M3, M5 |
| M7 | Team AI and tactics | 1,359 / 176,564 | M5 |
| M8 | Referee: fouls, cards, offside, advantage | 1,191 / 75,249 | M3; severity rules can go earlier |
| M9 | Match flow: set pieces, halves, substitutions, injuries, result back to Master League | not measured | M4 to M8 |
| M10 | **Physics of the bodies** (ragdoll) and the last millimetres of the overlap: ME-C4, ME-C14. Mandatory (user, 2027-01-01) | about 27,000 instructions run in one duel | M3; after the first match to watch, **before slice D is accepted** |

Fidelity follows guide 18.5: on-pitch play is exact where the executable gives the rule. A subsystem may use a behavioural standard only
with a written acceptance test. Rendering, commentary and camera are separate work.

## Plan for M1 to M9 (approved 2026-12-24; slice A accepted 2026-12-25, slice B finished 2026-12-27, waiting for the user)

Written on the user's request of 2026-12-24 and approved the same day. The table below shows the state before slice A.

### What exists, kept apart

| | The original game, run and measured | The portable engine |
|---|---|---|
| Mathematics | reference for every function in use | **ported and equal**, not used by the host |
| Ball between two touches | runs offline, equal to real matches | **ported and equal**, not used by the host |
| Kicks, headers, volleys, set pieces | rules read; error, mishit, spin and launch checked in the oracle; four set pieces equal to real matches | nothing |
| Running without the ball | read, steps recomputed from the clip files | nothing |
| Turns, slips, falls | read only | nothing |
| Decisions, goalkeeper, team play, referee per frame, match flow | runs offline as a whole; hardly read | nothing (foul severity exists for the career mode) |

Everything in the middle column proves things about the original. It is test equipment, not progress of the engine.

### What the foundation still needs

| Item | State | Needed for |
|---|---|---|
| A whole match repeats for more numbers, other teams and rain | one number shown | trust in every later comparison |
| Exact input by script: a controller message at a chosen frame. Offline this works already; in the lab copy the debugger writes the same message, without a driver and without keyboard timing | written (`lab_run.ps1 -Kicks`), not yet run in the game | M4, practice scenes, everything the user would otherwise play |
| Images of a penalty, a goalkeeper's save, a tackle and a throw-in catch | shoot-outs after a draw running (`-Options pk`) | M2, M6, M8 |
| State of the port in one plain structure: copy, restore, checksum per frame | done in slice A (`MatchState`) | M1 on |
| Swap test: a ported function takes the place of the original inside an offline frame, and the frame must stay equal | done in slice A for ball and kicks, seven kinds of kick | the acceptance of M1 to M8 |
| Two relocated functions that the oracle refuses: 0x144046290 calls `atan2f`, 0x143F56560 holds an indirect jump (it ends the offline free kick after 165 frames) | stay out until a run needs them, then the user decides | longer offline runs after a shot |

### The same gate for every milestone

1. Criteria are written first: which functions, which inputs, what counts as equal.
2. Every rule is read, and corroborated by a second reading or a run.
3. The port equals the original function on made-up and recorded inputs (class V1; V2 only with a stated reason).
4. The swap test passes on every image that reaches the code.
5. Deliberate faults are found by the tests.
6. The port continues recorded matches it was not developed on.
7. The full gates pass. The public entry says what the engine can do, not what the original was seen to do.

### Order, by what can be seen in the host

| Slice | Content | Milestones | Visible result |
|---|---|---|---|
| A | state structure, ball with posts, net and ground, kick from numbers | F4 port half, M1, M2 | a shot or free kick with the original's flight, error and bounce, on an empty pitch |
| B | one player: run, turn, dribble, kick by controller | M3 (part), M4 | the first thing a person can play |
| C | a goalkeeper and one opponent | M3 (contacts), M6, M8 (fouls) | one against one; penalties |
| D | decisions of 22 players and the teams | M5, M7 | a match without rules between two computer teams |
| E | rules, set pieces, halves, substitutions, result to the career mode | M8, M9 | a complete match |

### What the user can try, slice by slice (user, 2026-12-26)

The user asked for interaction and visible play step by step instead of a manual test at the end (guide 18.15, `docs/user-decisions.md`). Slice B goes on as approved; its plan does not change. What follows comes after it or belongs to the plan of the later slices.

**Two kinds of playing, kept apart.** Playing *the original* to collect evidence stays the last resort (`README.md`, rules 24, 28 and 42). Playing *our engine* becomes part of the acceptance of every slice.

| After | The user can | Still from outside (placeholder or recording) |
|---|---|---|
| Slice B, as a small step of its own (V1) | steer one player with keyboard or controller in the test view: run, turn, dribble, pass, shoot | opponents, goalkeeper, rules |
| MD1, right after S2 (with the Master League session) | reach a match day in a career, see both teams handed over, watch what the engine can do by then, and find the result in table, news, fitness and finances | the course of the match: the simulation of results |
| Slice C | play one against one and penalties against a goalkeeper | the other 20 players, rules |
| Slice D | watch two computer teams play, take over one player at any time | rules, set pieces |
| Slice E | play a complete match inside a career | nothing |

- **Test view (V1):** plain shapes from above, drawn from `MatchState` through a read-only view, one for all slices, no rules inside. It does not decide the renderer (guide 10.2 rule 7). The present picture code of the host is enough for it.
- **Each test** has a task list of 15 to 30 minutes and an entry in `docs/playtests.md`, with four separate verdicts: automated correctness, fidelity, integration, play. An impression starts a comparison with the original, never tuning.
- **Repeating a problem:** the start state, the seeds and the controller message of every frame are written to a file that the engine without a window can play again. Snapshot, restore and replay of slice A are the base. A confirmed fault becomes a test from that file where practical.
- **Placeholders** stand in `docs/s1b-obligations.md`, section 10. Every slice removes the ones it replaces before it closes.

### Slices C to E in steps, with hours (2026-12-27)

Hours are my own working time, without waiting for usage limits. Basis: the count of slice B followed 259,210 instructions and took about 35 hours with tests and documents, so about 7,400 instructions an hour. The counts below were made the same way (each function
once, in the first part that needs it). They miss calls through tables of methods, so the upper end of each range is the more likely one.

| Step | Content | Instructions | Hours | What the user can do after it |
|---|---|---|---|---|
| **V1** | test view with one player, recording and repeating of what was pressed | | done | steer one player: run, turn, dribble, take a ball, pass, shoot, skill moves |
| **MD1** (match engine's share, after S2) | read the hand-over of both teams, take the players' abilities from it, give a result back in the agreed form | | 3 to 5 | reach a match day of a career, walk one of the career's own players in the test view, find the result in the career |
| **C1** | two bodies meet: jostling, shoulder to shoulder, stagger, fall, dodge | about 25,000 | 4 to 6 | one player against a second one steered by a friend or standing in the way |
| **C2** | defending: buttons without the ball, tackle, slide, block, dive for the ball, who wins it | about 27,000 | 4 to 6 | attack and defend, one against one |
| **C3** | goalkeeper's movements: set, step, dive, catch, parry, throw and kick out | 61,400 (counted anew 29 December) | 19 to 25 | shots at a goalkeeper who is told where to go |
| **C4** | what the goalkeeper and a defender are asked (their share of the decisions) | 50,400 without what D and E need (29 December) | 14 to 20 | **one against one and penalties against a goalkeeper of his own mind** |
| | **Slice C** | **164,000 or so** | **about 30 worked, 37 to 46 to go** (29 December) | |
| **D1** | one typical decision as a sample, then a recommendation: exact, mixed or behavioural (user, rule 39) | about 10,000 | 3 to 4 | nothing yet; a report |
| **D2** | the player with the ball decides: pass, dribble, shoot, cross; receivers for the user's passes; change of the steered player | 67,907 | 8 to 12 | passes that find a team mate; two against two |
| **D3** | players without the ball: positions, runs, support, marking, pressing | 258,331 with D4 | 18 to 28 | **watch two computer teams play and take over a player at any time** |
| **D4** | team play: formation, tactics, advanced instructions | | 9 to 14 | the career's tactics show on the pitch |
| | **Slice D** | **326,000** | **40 to 60** if exact; the sample may change this | |
| **E1** | referee: fouls, cards, advantage, offside; records of events | 33,868 | 4 to 6 | a match with fouls and offside |
| **E2** | restarts: kick-off, throw-in, corner, free kick with wall, goal kick, penalty | 19,890 | 3 to 5 | play on after every whistle |
| **E3** | halves, added time, substitutions, injuries, result into the career | not counted | 5 to 9 | **play a complete match inside a career** |
| | **Slice E** | **54,000 and more** | **14 to 22** with tests, gates and report | |

What the plan rests on, and what could move it:

- **C1 to C4 all use the action request of slice B** (rule 46). A goalkeeper or a defender is one more writer of the same request, not a second player engine.
- **C3, answered on 29 December:** the goalkeeper's kinds of saves share one body of code of their own, not the search of the kick and the trap. The pace measured in slice C is about 2,500 instructions an hour, not 7,400; hours of C3 and C4 above are corrected with it, those of slices D and E are not and will be too low by the same measure until D1 gives its own. Breakdown: `slice-c.md`, "What is left of slice C".
- **The opponent in C1 and C2 has no mind yet.** He is steered by a second pad or stands. This is a placeholder until D3 and gets its row in the register.
- **D3 is where an exact port may be out of proportion.** D1 answers that with one decision before the rest is begun; the user decides then.
- Every step closes with its own checks and, where the last column says so, a test of 15 to 30 minutes in `docs/playtests.md`.
- MD1 belongs to both sessions. Its hours cover the match engine's part only.

M5 and M7 are about 60 percent of the instructions counted below. They come late on purpose: by then every part below them can be swapped in and checked frame by frame. Until then the original's decisions can be taken from recordings and fed to the port.

### First tasks of the first milestones

- **M1:** list the ball's touch records and what writes them; posts, crossbar and net; port, then swap test on the images with a shot and a corner. Material: ball port, the recorded matches.
- **M2:** port what is already read and checked (ability, error, mishit, spin, launch rules of kinds 1 to 53 where read), then the four launch functions not read yet (kinds 25 and 56 to 61) and the solver for the aim. Swap test on every kick of
  the recordings.
- **M3:** states in the order in which matches use them: running, sharp turns and side steps, dribbling, trapping, tackles. One state at a time, each with its own criteria.
- **M4:** controller message to action; the scripted input of the foundation gives its test cases.

### Risks of the plan

- Size: the ported part is under 1 % of the player update. The pace of M1 and M2 decides whether M5 and M7 are realistic as exact ports. If not, the user decides about a behavioural standard with a written acceptance test (guide 18.5).
- Exactness holds for the library version and the floating-point settings of F1. Other processors must pass the same tests.
- Mods that patch the executable cannot carry over; mods of data files and Lua scripts can (guide, three tiers).
- Slice A is done. What it covered, what it taught about size and pace, and a new estimate for slices B to E: `slice-a-report.md`. For slice B the count of 2026-12-25 replaces it: `slice-b.md`.

## Second VM: closed

Not pursued (user, 2026-12-22) unless resource contention really appears. A second VM would need its own graphics device, storage and activation of the game. The state of the host was not
checked, because that would have used S1b's machine. The gain is small: the oracle needs no VM, and VM session 1 is short. Review it at
F5, when unattended matches and S1b probes would compete for the machine.

## Decisions that will need the user

The order of the foundation was approved on 2026-12-22 and the merge of this branch on 2026-12-24. Still open:

1. ~~When M1 starts.~~ Decided: slice A ran beside S1d, slice B runs beside S1e (2026-12-24 and 2026-12-25).
2. **PS4 code as a source.** Today PS4-only logic may not enter `src/game/` without a Windows reading or a capture. The project rules leave the choice for the match engine to the start of the milestone. Proposal: keep the rule; it has not blocked
   anything so far, and only up to 39 functions need PS4 evidence.
3. Moving the name proposals (`naming-proposals.tsv`) into `db/seeds` and the findings into `FINDINGS.md`: a separate step after the merge.

## The separate game copy (for F4 and F5)

Created and checked on 2026-12-23: `docs/me/vm-lab.md` (what exists, isolation, clean state, removal). The changes to the virtual machine itself: `docs/me/vm-config.md`.
