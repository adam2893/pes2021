# Match engine handoff

Updated 2026-12-22. Scope, decisions and criteria: `docs/me/README.md`. Evidence: `docs/me/findings.md`.

## State

- Step 1 done: **go**. The per-frame match code is almost entirely readable on Windows (0.14 % blocked, 12 calls deep).
- Ball proof of concept done: flight, bounce, roll and constants are ported and equal the original code in the oracle, bit for bit on
  72,000 states. Tests `ball_motion` and `ball_motion_replay`. Not compared with a real match yet, and not used by the host.
- Step 2 in part: the ball chain and the match generator are read; the state blocks of all match objects are listed from RTTI. The
  player update and the team AI are not read.
- Built-in snapshot: none in this build. Situation loader: set-piece starting positions only.
- No VM use. No change to `src/engine/`, `db/seeds/`, FINDINGS.md or master.

## Next

1. Read the player update (0x140925750) and the size and fields of the player's state block (+2392).
2. What sets a kick: 0x140871E00 (reads the kick request) and the callers of 0x140872240, the no-spin table, and any random draws there.
   The per-frame contact code is 0x14086D6F0 (about 1,000 lines of pseudocode).
3. Search the match code for other sources of randomness, to judge whether a match repeats from its seed.
4. Naming proposals for the ball and generator functions as a file under `docs/me/` (seeds stay untouched until integration).
5. Formal ME roadmap and feasibility assessment.

## Questions for a VM window (read-only, no patch)

1. **Seed of an offline match.** One-shot breakpoint at 0x1404357C5 (return of the seeding call); r14 is
   `RandomControl`. Read +40 (u32), +44 and +45 (u8), and the channel words from +8. Seed 0 predicts 0, 59, 1. Two matches are enough: equal values mean a fixed seed. If it is not 0, the caller of the writer is
   the next question.
2. **First real trajectory.** With the ball in the air: the ball information object (250 samples of 40 bytes from +0x88) and the ball
   state, to compare with `simulate_ball`.

Both need the S1b session to release the VM first.

To record the oracle cases again: `python3 -I src/tools/oracle/spec_ball_motion.py <exe> <constant_match.raw> <cases.bin>` (16 s).

## Shared resources

- Private output: `private-reference/me/` only. Tools there: `dis.py`, `xref.py`, `flow.py`, `callers.py`, `derived.py` (RTTI hierarchy), `vt.py`,
  `leaoff.py`, `show.py` (saved pseudocode), `cmp.py`, `ballsets.py`.
- The two-heavy-jobs limit counts the S1b session. Check for its gates before a build, IDA run or ctest.
- The worktree has its own clone of `db/functions.sqlite` and a link to the game folder.

## Baseline

2026-12-22, before any code change: build clean, ctest 160 passed, 0 failed, 0 skipped (454 s; `audit_five_seasons` excluded as in
`gates.sh`). Logs: `logs/me_build.log`, `logs/me_ctest.txt`.

After the ball port (0a5a490): 162 passed, 0 failed, 0 skipped (365 s, same exclusion).
