# Match engine handoff

Updated 2026-12-23. Scope, decisions and criteria: `docs/me/README.md`. Evidence: `docs/me/findings.md`, `docs/me/animation.md`.

## State

- **F2 done: the original match engine runs offline.** From one memory image the game's own code computes the following frames on the Mac, equal to the recorded
  match in every compared byte (507 frames, ball at rest). `src/tools/oracle/match_frames.py` runs frames, `src/tools/me/replay_frames.py` compares them with a
  recording. Result, substitutions and limits: `findings.md`, "a whole frame offline".
- **F5, oracle half, works in principle:** a controller message makes the user's player pass, cross or shoot offline (`messages` and `kick` in `match_frames.py`;
  `findings.md`, "kicks offline"). First table of ball speed against power. Experiments are still private scripts, not a tool.
- **F1 done: exact Windows mathematics** (`f1-math-criteria.md`), including the float mode of the match threads.
- **Ball between two contacts: ported and equal to real matches** (class V4). The first version was wrong for spinning balls; corrected on 2026-12-23. Not used by the host.
- **VM session 1:** matches A and B recorded, with a memory image. Results and lessons: `vm-session-1.md`. Match C (own play), practice and the input replayer's
  test were not run.
- **A1, animation:** formats and one chain from decision to clip are read. The original code reproduces all player positions from the image. Open for reading:
  moment of change, blending, inverse kinematics. Nothing is ported.
- Kick chain, player update chain, randomness, state blocks, set-piece data: read, not ported.
- No change to `src/engine/`, `db/seeds/`, FINDINGS.md or master.

## Next

1. **F5, oracle half: from scripts to a tool.** One small text file per experiment (message, change in the image, seeds, what to measure). First questions: which
   generators feed a kick, shot error against ability, running speed against ability. Scripts: `session1/experiments/x_press.py`, `x_draws.py`, `x_readers.py`.
2. **F3 report:** first frame, object and field that differ, between port, oracle and recording.
3. **A1:** with `match_frames.py`, trace one running player from the action request to the root position and read only what is reached.
4. Clips against positions, and the field comparison of matches A and B, from the existing recordings.
5. A later VM session: match C, practice, input replayer (R4). Needs a controller and a smoother game.
6. Before integration: `gates.sh` on the final unchanged branch, then ask the user. Not requested yet.

## Open questions

- Who writes the match seed at the start of an offline match. Its value is known to differ from match to match.
- Why the player generators start from fixed numbers although 0x1406EB670 was read as using the clock.
- Set pieces, goals and stoppages in the offline frames: not covered by the image. Kicks run, but no recording of them exists to compare with.
- 28 more places read the system clock directly (0x7FFE0008): only the one in match control is read.
- Source of match information +5460; receiver and movement bytes of the controller messages.
- Player slots 0x1409F1B50, 0x1409224D0, 0x1408BED50 and the inner decision functions: not read.
- The no-spin table of the ball state: who fills it is not read.

## Commands

From the worktree root, with `<exe>` the pinned PES2021.exe, `<lib>` = `private-reference/me/crt/ucrtbase.img`, `<s1>` = `private-reference/me/session1/out` and
`<dump>` = `constant_match.raw`. Python is the pesrecomp environment (`PESRECOMP_PY` in CMakeLists.txt), always with `-I`:

- `src/tools/me/replay_frames.py replay <exe> <s1>/me_s5.dmp <lib> <s1>/me_s5_142302_m3 6359 <frames>`: 35 s for the first frame, then 1 to 2 s each.
- `src/tools/me/recording.py summary|compare` on the recordings `me_s5_142302_m3` (match A) and `me_s5_142302_m4` (match B).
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

ctest without `audit_five_seasons` (as in `gates.sh`), all with 0 failed and 0 skipped: 160 before any change; 162 after the ball port (0a5a490);
163 after the recorder (799a6cb); 165 after F1 and the animation work; 167 after whole frames and kicks offline (451 s). `gates.sh` has not been run on this branch.
