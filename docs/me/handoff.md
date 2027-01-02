# Match engine handoff

Updated 2027-01-02. Scope, decisions and criteria: `docs/me/README.md`. Evidence: `docs/me/findings.md`, `docs/me/animation.md`.

## State

- **Slice D, state (2027-01-02, branch `worktree-me-slice-d`, not merged):** eleven against eleven play by themselves (`pes_host --control` recordings with `teams`, and the view). On portable code and compared with the original: the team's shape, keeping the place, marking, who presses and who delays, covering, closing passing lanes, standing behind the one who goes, going for a free ball, getting a pass,
  the wait before a man reacts, what the man with the ball does, and the full back's run past him. Missing: the other runs (PH-21), the team's ideas and moods (PH-11), the teams of a career (PH-13), restarts, clock and result (slice E). The flow of the match is not the original's yet (ME-D1, with the measurements so far). Obligations: ME-D1 to ME-D3, ME-C17, PH-10 to PH-21 in `docs/s1b-obligations.md`.
  Work folder: `private-reference/me/work`; stored calls of the original for the tests: `private-reference/me/port-d`.
  The user's recordings (`private-reference/playtest/me-v2/recordings`) end on this build in: alone f757913a0dc0ceb4, block 5296bc62b85a9a27, defend ede804527f81e139, duel 6a74be5cd6de065d, hands 3cba61c009498649, keeper 7e32c0ba4524589f, solo 08f8d6cc19b50a9e, team 3df0095240a59f97, watch 2c0cbe9de11c2067. They change with every rule that is added; equal values mean that nothing changed.
- **Three sessions, one game:** the graphics session keeps the branch `integration` with the latest compatible work of all three and the joint report. What this branch owes it: the two teams of a match from `match::Setup`, then clock, restarts and result (slice E).
- **Slice C, state (2027-01-01):** one against one with a goalkeeper on portable code: two bodies meet, tackle, slide, press, block, duel, stagger, fall; the goalkeeper moves, saves, catches, throws and kicks; penalties. **Merged into master on 2027-01-01 with open points** (`README.md` 72). Report: `slice-c-report.md`; details: `slice-c.md`.
  **Not fully verified:** the overlap of two bodies reaches 73 % instead of 99 % (C-1); ragdoll and the 49 other misses are mandatory open work (ME-C4, ME-C14, milestone M10). No blocking dependency for slice D was found; duels last longer or shorter because of it. The ball's speed after a parry is not the original's (ME-C16). The user's tests V1 to V3 passed on 2027-01-01 except V3 task 4 (the goalkeeper in the user's hands); a steered opponent was not tried either. Both passed in the retest of 2027-01-02. Open from it: slow running and close control (ME-C17).
- **Slice B, state:** merged on 2026-12-28 with open points (`README.md` 63 to 68; ME-B5, B6, B10, B16, B17). One player is played with controller or keyboard: he runs, turns, dribbles, traps, kicks and does skill moves. Report: `slice-b-report.md`; details and named gaps: `slice-b.md`.
- **Slice A, state:** contacts, kicks and the whole frame of the ball are portable C++ (`src/game/match/`). In running matches from six images the port took the place of the original for 514 frames without a difference. From the recorded kicks alone it carried the ball
  through 38 recorded matches, 1,232,990 frames equal in every byte. `pes_host --data <dir> --kick <file>` plays one kick without the original. Players, their decisions and their animations are inputs until slices B to D.
- **F2 done: the original match engine runs offline.** From one memory image the game's own code computes the following frames on the Mac, equal to the recorded
  match in every compared byte (507 frames with the ball at rest; 162 frames with a header and a volley; 331 frames with a corner, a goal kick and a throw-in; 165 frames with a free kick shot, apart from one value that the recorder read in the middle of a step). `src/tools/oracle/match_frames.py` runs frames, `src/tools/me/replay_frames.py` stores them as a run and compares them
  with a recording. Result, substitutions and limits: `findings.md`, "a whole frame offline".
- **F5, game half, done:** the VM has a separate game copy (`docs/me/vm-lab.md`). There the computer plays both teams, keys and recorder run by script, and whole matches finish with nobody at the VM
  Ten matches in one night: eight complete, two marked `FAILED` because the game started too slowly (`findings.md`, "ten matches in one night").
- **F4, game half, done: equal start numbers give an equal match, from kick-off to the final whistle.** Two starts of the game with number 3 are equal in all 43,671 common frames, goal scene and half time included
  (`findings.md`, "Why equal matches part, and what fixes it"). `lab_run.ps1 -Seeds <match number> -SceneWait 90`. Shown for one number so far.
- **F5, oracle half, done:** `src/tools/me/kick_experiment.py` reads a small text file (kick, player, direction, power, abilities, seeds of the kick error)
  and writes one line per kick, all from the original code. It covers kicks of the player on the ball only. Results so far: which generator makes the kick error,
  how ability and weak foot become one number, how that number becomes the size of the error of a shot or pass (96 runs of four kicks, no difference; the ability
  narrows a bell curve, the limit stays), spread of shots, when a kick is mishit and what that does (108 of 108 runs). `findings.md`, "the action object and how good a kick is".
  How much spin a kick gets is read and checked too (834 of 834 calls). Kick types 1 to 27 are headers. The error and mishit rules hold for one header and one volley too (`findings.md`, "a header and a volley offline").
  Corners, goal kicks, throw-ins, free kick shots and penalties have launch rules of their own, and corners and direct shots a random error of their own; the rules equal the original in every call. For a real free kick shot they give the recorded
  speed to 0.01 m/s, error included; for a real penalty the launch. The shift of the target of the computer's high free kicks is predicted in 32 of 32 real free kicks; the shift of direct shots and the way from the stick to lift and curl equal the original in 3,000 and 4,000 calls
  (`findings.md`, "corner, goal kick and throw-in offline").
  Not checked: a penalty with its image, goalkeepers, and the outline of an off-centre contact.
- **F3 done: one report.** Real game, original offline and port write runs in one format; `src/tools/me/match_report.py` names the first frame, object and field that differ. Ten of ten
  deliberate faults found. The ported ball equals the original offline in a shot that was never played (181 frames).
- **F1 done: exact Windows mathematics** (`f1-math-criteria.md`), including the float mode of the match threads.
- **Ball between two contacts: ported and equal to real matches** (class V4), also as the other parts of the match see it (`see_ball`: 4,613 frames). The first version was wrong for spinning balls; corrected on 2026-12-23. Not used by the host.
- **VM session 1:** matches A and B recorded, with a memory image. Results and lessons: `vm-session-1.md`. Match C (own play), practice and the input replayer's
  test were not run.
- **A1, animation:** formats, one chain from decision to clip, and the whole way from running clips to the position on the pitch (`animation.md`, "From clips to the pitch"):
  2,673 player steps computed from the clip files agree with the original within 0.08 mm, one with 0.9 mm. Highest speed, change of speed and steering of a player are
  recomputed bit for bit ("How fast and how sharply a player runs"). The criterion of A1 is met for running without the ball. What costs and refills energy is read and checked (`findings.md`, "energy of the players"). Open: conditions of the
  other movement states, contacts, one goalkeeper. Nothing is ported.
- Kick chain, player update chain, randomness, state blocks, set-piece data: read, not ported.
- **Merged into master on 2026-12-24** (user decision 25 in `README.md`). `gates.sh` before the merge: tag me2, baseline ag3, 175 of 175 tests, both five-season audits equal to the reference, no input changed. The run on master after it (me2p)
  gave the same result. No change to `db/seeds/` or FINDINGS.md: moving names and findings there is a separate step that needs the user.

## Next

1. The teams of a match from `match::Setup` (formation, roles, sliders, instructions, abilities and styles), so that the interface can start a match of two real teams (PH-13).
2. Runs into the box for a cross (behaviour of work 38), then the slowing down before the offside line (ME-D3). Measure the match again, then a build to watch with the graphics session's picture.
3. A new estimate of slice D from the functions that run in more of the original's frames, in four parts: implementation, verification, M10, open fidelity obligations.
4. The other runs (PH-21), the team's ideas, the remaining tasks of the team (PH-11); then autonomous matches against the original's (ME-D1).
5. Slow running and close control (ME-C17), the three cases of a free ball (ME-D2).
6. M10 (ragdoll, last millimetres of the overlap) before slice D is accepted.

Later:

- The offline free kick stops after 165 frames at the relocated body 0x143F56560, which holds an indirect jump; the classifier does not model these, so the body stays unread. 0x144046290 stays out too (`atan2f`). Whether to widen the classifier is a question for the user.
- A penalty against a real match needs an image: `-Options pk` in lab runs, so that a draw ends in a shoot-out, with `-DumpKind 104:0`. The recordings of `pen1` hold no frames.
- Scripted input in a match of two computer teams: a copied cursor entry takes the player away from the computer, but the kick message has no effect yet (`findings.md`, 2026-12-25). With an image of a steered match it works offline.
- Match C and practice with the user; needs a controller.
- Ask the user: names and findings into the shared lists.

## Open questions

- Penalties, goals and stoppages in the offline frames: no image yet.
- Who chooses target, power, curl and lift of a set piece for the computer: not read.
- 28 more places read the system clock directly (0x7FFE0008): the one in match control and those in the energy values are read (they choose a storage place, no value).
- Source of match information +5460; receiver and movement bytes of the controller messages.
- Player slots 0x1409F1B50, 0x1409224D0, 0x1408BED50 and the inner decision functions: not read.
- The no-spin table of the ball state: who fills it is not read.

## Commands

From the worktree root, with `<exe>` the pinned PES2021.exe, `<lib>` = `private-reference/me/crt/ucrtbase.img`, `<s1>` = `private-reference/me/session1/out` and
`<dump>` = `constant_match.raw`. Python is the pesrecomp environment (`PESRECOMP_PY` in CMakeLists.txt), always with `-I`:

- `src/tools/me/replay_frames.py <exe> <s1>/me_s5.dmp <lib> <s1>/me_s5_142302_m3 6359 <frames> <run to write> [<experiment.txt>]`: 35 s for the first frame, then 1 to 2 s each.
  Runs so far: `private-reference/me/runs/` (`original_600`, `shot`).
- `src/tools/me/match_report.py <run> <run>...`: first difference between runs; a run is named by its file name without `_000.bin.gz`.
- Port against a run: `ball_states.py <out.bin> private-reference/me/ball/cases.bin <run>`, `build-opt/ball_capture_check <out.bin> <port run>`, then `match_report.py`.
- `src/tools/me/kick_experiment.py <exe> <s1>/me_s5.dmp <lib> <experiment.txt>`: 35 s for the first frame, then 25 to 50 s for each kick.
- `src/tools/me/recording.py summary` on the recordings `me_s5_142302_m3` (match A) and `me_s5_142302_m4` (match B).
- `src/tools/oracle/spec_ball_motion.py <exe> <dump> <lib> <cases.bin>` records the ball cases again (22 s);
  `probe_kick_launch.py <exe> <dump> <lib>` runs the kick launch (5 s).
- `src/tools/me/ball_states.py` makes the input of ctest `ball_capture` from the recordings.
- `src/tools/me/crt_check.sh` compares the mathematics with the original's code; the full run takes over an hour and is not a ctest.
- `src/tools/me/faults.py ball|math ...` shows that the tests can fail.

## Shared resources

- Private output: `private-reference/me/` only. Tools there: `dis.py`, `xref.py`, `flow.py`, `callers.py`, `derived.py` (RTTI hierarchy), `vt.py`,
  `vtstore.py` (class at an offset), `leaoff.py`, `dec.sh` and `show.py` (saved pseudocode), `cmp.py`, `ballsets.py`, `cg.py` (call graph), `needs.py` (what the
  oracle needs), `drawsites.py` and `randreach.py` (generators), `ptrref.py`, `iat.py`, and the animation tools named in `animation.md`.
  `session1/`: `instances.py` with `scan8.c` (live objects of a class in 10 s), `dispatch.py` and `tools/` (the experiments behind `match_frames.py`).
- `me_s5.dmp` is the unpacked image (5.3 GB, not backed up); `me_s5.dmp.gz` gives the same bytes. The second image, `me_s2.dmp.gz`, has no recorded next frame.
- **Backup:** works again since 2026-12-23 (S1b session). The VM still keeps a second copy of the recordings and images: `probe6\me_*`, 2.4 GB. Delete them once a later
  backup run is known to contain `me/session1/out`. Never put a cloned repository into `private-reference/`.
- The VM is free. Ask the S1b session (now T7) before using it and tell it afterwards.
- The two-heavy-jobs limit counts the S1b session. Check for its gates before a build, IDA run or ctest.
- The worktree has its own clone of `db/functions.sqlite` and a link to the game folder.

## Test runs

ctest without `audit_five_seasons` (as in `gates.sh`), with 0 failed and 0 skipped up to 167: 160 before any change; 162 after the ball port (0a5a490);
163 after the recorder (799a6cb); 165 after F1 and the animation work; 167 after whole frames and kicks offline (451 s).
With the kick tool and the checkpoint (2026-12-23, 168 tests), two full runs: **each 167 passed, 1 failed, 0 skipped** (502 s and 636 s; the second on cd59cbd, started on a quiet machine,
the other session began its own jobs after five minutes). Both failures are the same check of `replay_input_parse`, "quiet waits until the marker stops": the test measured from the start of PowerShell. Master corrected the test;
the correction came with the merge of c1661f3 (62f97a0).
