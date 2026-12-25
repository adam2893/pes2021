# Slice A: report

Ball contacts (M1) and kicks (M2). 2026-12-24 14:51 to 2026-12-25. Criteria, tables and limits in full: `slice-a.md`. Evidence about the original: `findings.md`. Track C.

## In plain words

The engine can now kick a ball. A shot, pass, cross, chip, free kick, corner, penalty, goal kick or throw-in is computed by new portable code from the player's abilities, foot, body position and the wish behind the kick. The ball then flies, spins, bounces, rolls,
hits posts, net, boards and bodies as in the original. `pes_host --data <the game's Data folder> --kick <text file>` plays one kick without the original program.

Nothing is playable yet. Who kicks, when, and how players run still comes from outside: from a text file, a recording or the original running in the emulator. Slices B to E replace that step by step.

## Coverage

| | Functions | Machine instructions |
|---|---|---|
| identified | 189 | 53,276 (19 small functions without a size) |
| understood | 172 | |
| ported and equal to the original | 149 | 47,286 |
| integrated into the portable frame | all ported ones that a kick or the ball needs (`match_frame`, `kick_choice`) | |

Not ported: the goalkeeper's kicks and catches (7 functions, slice C), the slide tackle (slice C), dribbling touches (slice B), drawing and sound, and the creation of the original's objects. The kick by kick list is the table "Which kick an action leads to" in `slice-a.md`.
A kind that is not ported stops with an error; it never falls back to another one.

## Verification

Checks of the original game and checks of the new code are kept apart. All lines below are about the new code.

| Check | Result |
|---|---|
| Each function against the original in the emulator, on made-up values on top of a running match | 0 differences; the calls are kept in 66 files and replayed by the test `match_port` |
| The port in place of the original inside running matches: throw-in, volley, goal kick, corner and shot, free kick, header | 514 frames without a difference in 285 areas of memory, against the original's own run and the recording; a port with one wrong digit is noticed |
| Whole frame of the ball, strict: the next frame must start with equal bytes | 208 frames of seven images, 0 different; 92 of them with the match put into a restart, a stop or a new ball |
| The ball of 38 recorded matches, carried by the port from the kick records alone | 1,232,990 frames equal in every byte, 0 different without a known reason; 3,034 contacts with bodies and 319 with obstacles are counted apart |
| Deliberate faults | 368 planted one at a time, 367 noticed by one of the checks. Not noticed: another height of the receiver in the choice of a pass |
| Two runs from one copied state | equal in 240 frames, also side by side with another match |
| One kick from a text file in the host | shot, passes, high ball, free kick, penalty, throw-in |
| Full gates on the merged branch | tag me3 on afd50708: 190 of 190 tests, 0 skipped; both five-season careers and a new career with defaults (also after saving and loading) equal to the references ag5 and fd6. The scripted managers (ia2ag5) were not repeated: no code of the career mode changes |

The first strict runs found two errors in the port that function tests had not shown (rounding of the rotation, rest flag of the ball); the recorded matches found two more (the wait during restarts, the cleared holder). All four are corrected.
Not covered: a goalkeeper touching the ball, a tackle, a real penalty, and a shot of a match by a player whom a user steers.

## Limits

- **The search for obstacles is behavioural.** The original uses the physics engine of its publisher. 272 of 300 test movements agree within 0.1 mm, 297 meet the same faces in the same order. In recorded matches 1,739 of 2,058 frames with such a contact are equal in every byte, 255 more within 1 mm.
- Contacts of the ball with bodies and corner flags are answered by the port but not found by it: finding them needs the players' bodies (slices B and C).
- Which goals, boards and stands belong to a stadium is not studied. The host uses the goals only.
- How the computer chooses target, power, curl and lift belongs to the decisions (slice D).
- Meanings not established: the level of a team in the error of set pieces, the flag that decides which team's touch counts first, aim kinds 27, 28, 49 and 97 to 99.
- "Equal" covers the inputs that were tried, listed in `slice-a.md`, on one processor family (Apple silicon) with the exact mathematics of milestone F1.

## Decisions about the structure

1. **One state.** `MatchState` holds everything that changes: plain values, no pointers, no padding. A copy is a snapshot and one number per frame tells two runs apart. Players, animation, goalkeepers, team play and referee add their parts beside the ball.
2. **Written copy and published copy.** As in the original, a module writes its own copy and all others read what was published at the end of the last frame (`Shared<T>`). The order of players does not matter then, and later modules can be added without changing the ball.
3. **What the ball needs from others is one structure** (`AroundBall`): positions, limbs, contacts, the step of the match. The tests fill it from recordings today; slices B to E fill it from their own code. The ball does not change when they arrive.
4. **Constant things are passed in** (tuning values, pitch, net, shapes), read from the user's game files at run time. Edited files of a mod therefore work without a new build.
5. **Each player has a generator of random numbers**, and the number of draws is the original's.
6. **The emulator is test equipment only.** No production code depends on it, on recordings or on addresses.

One shortcut is in the code: after a contact the physics engine lets its own ball bounce for a frame; the port starts the next search from the match's ball. It shows only when a ball rolls up the stands.

## What slice A taught about size and pace

- **The plan was too small by a factor of 3.6.** It counted 13,118 instructions for M1 and M2 from the entry functions. 47,286 had to be ported, because more than half of the work lies in shared helpers (ability, angles, passing lanes, mathematics).
- Slice A took me 20 hours by the clock up to this report, of them about 10 hours of waiting for usage limits. So about 4,400 instructions per working hour, tests included.
- Most errors were found by comparing whole frames and recorded matches, not single functions: the wait during restarts and the cleared holder of the ball showed only there. Later slices should reach that stage early.

## Slices B to E, estimated again

"At least" is the counted size at the pace of slice A. "At most" uses the factor 3.6 as well. The helpers of slice A exist now, so the truth should lie between. Waiting for usage limits comes on top and doubled the time in slice A.

| Slice | Counted instructions | My working time | Feasible as an exact port? |
|---|---|---|---|
| B one player: run, turn, dribble, kick by controller (M3, M4) | 60,798 and more | 14 to 50 hours | Yes. Running and the way from clip to position are read and recomputed, sharp turns and side steps are read. New: dribbling, trapping, the blend of clips. Animation files must be read at run time. |
| C a goalkeeper and one opponent (M6, contacts of M3, fouls of M8) | not counted (1,006 functions in the animation part of the goalkeeper alone) | no basis yet; count first | Probably. Needs the bodies of players for contacts with the ball, and images of a save and a tackle. |
| D decisions of 22 players and the teams (M5, M7) | 232,015 | 53 to 190 hours | Open. This is 60 percent of the counted code and hardly read. Whether its rules can be checked frame by frame like the kicks has to be shown first. |
| E rules, set pieces, halves, result to the career mode (M8, M9) | 75,249 and M9 not counted | 17 hours at least | Yes for the rules. The flow of a match has to be counted first. |

**Recommendation:** go on with slice B, and start it with a count of everything its functions call, so that its size is known before the port begins. Decide about slice D after slice B, with a sample: port one decision completely and measure. If the exact port of D turns out too large, a behavioural standard with a
written acceptance test is the way out (guide 18.5), and that is the user's decision.

Your part: none for slice B up to the first playable version. After that a controller is needed.
