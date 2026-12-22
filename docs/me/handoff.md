# Match engine handoff

Updated 2026-12-22. Scope, decisions and criteria: `docs/me/README.md`. Evidence: `docs/me/findings.md`, `docs/me/animation.md`.

## State

- **F1, exact Windows mathematics: done but for one check.** `src/game/math/` holds the C runtime functions and the game's own sine table and
  arctangent, equal to the original's code. Results and limits: `docs/me/f1-math-criteria.md`. Open: the float mode of the match threads (F1-5,
  VM session 1).
- Ball flight, bounce and roll: ported, class V1, now with rotation. Not compared with a real match, not used by the host.
- **A1, animation:** all file formats that carry movement are decoded and root motion is checked against two sources. For one kind of movement the chain
  from the player's decision to the clip number is read. Open: other movement, moment of change, blending, inverse kinematics. Nothing is ported.
- Kick chain, player update chain, randomness, state blocks, set-piece data and reach of the oracle: read and written down, not ported.
- `match_image.py` turns one memory image into a laboratory for the original functions. Tested on an image taken in the menus.
- Match recorder and decoder: self-tested on the Mac, never run on the VM. It now also stores the running clips of all players.
- No change to `src/engine/`, `db/seeds/`, FINDINGS.md or master. Nothing was sent to the VM.

## Next

1. **VM session 1**, when S1b releases the VM: `docs/me/vm-session-1.md` has the user's steps, the criteria and the agent's procedure.
   Files are staged in `private-reference/me/session1/`. The input replayer's game test (R4) joins only if its four conditions are met.
2. Without the VM: go on with A1 (0x1406BA900 and 0x1406CAB20 for the moment of change; 0x141AEF890 and below for blending), reading only.
   Or the kick solver with made-up records in the oracle.
3. Before integration: `gates.sh` on the final unchanged branch, then ask the user. Not requested yet.

## Open questions

- Match seed offline, frame step and animation rate, source of match information +5460, command format, float mode: VM session 1.
- Online play synchronises its generators. Whether an offline match repeats from equal seeds is not shown; F4 tests it.
- The six clock readers have no effect in a normal match (**probable**, by reading).
- Player slots 0x1409F1B50, 0x1409224D0, 0x1408BED50 and the inner decision functions: not read.
- The no-spin table of the ball state: who fills it is not read.

## Commands

From the worktree root, with `<exe>` the pinned PES2021.exe, `<lib>` = `private-reference/me/crt/ucrtbase.img` and `<dump>` = `constant_match.raw`:

- `src/tools/oracle/spec_ball_motion.py <exe> <dump> <lib> <cases.bin>` records the ball cases again (16 s);
  `probe_kick_launch.py <exe> <dump> <lib>` runs the kick launch (5 s); `match_image.py` reports on an image.
- `src/tools/me/crt_check.sh` compares the mathematics with the original's code; the full run takes over an hour and is not a ctest.
- `src/tools/me/faults.py ball|math ...` shows that the tests can fail.

## Shared resources

- Private output: `private-reference/me/` only. Tools there: `dis.py`, `xref.py`, `flow.py`, `callers.py`, `derived.py` (RTTI hierarchy), `vt.py`,
  `vtstore.py` (class at an offset), `leaoff.py`, `dec.sh` and `show.py` (saved pseudocode), `cmp.py`, `ballsets.py`, `cg.py` (call graph), `needs.py` (what the
  oracle needs), `drawsites.py` and `randreach.py` (generators), `ptrref.py`, `iat.py`, and the animation tools named in `animation.md`.
- The two-heavy-jobs limit counts the S1b session. Check for its gates before a build, IDA run or ctest.
- The worktree has its own clone of `db/functions.sqlite` and a link to the game folder.

## Test runs

ctest without `audit_five_seasons` (as in `gates.sh`), all with 0 failed and 0 skipped: 160 before any change; 162 after the ball port (0a5a490);
163 after the recorder (799a6cb); 165 after F1 and the animation work
(356 s, on an unchanged source tree; only documents changed afterwards). Log: `logs/me_ctest_f1.txt`. `gates.sh` has not been run on this branch.
