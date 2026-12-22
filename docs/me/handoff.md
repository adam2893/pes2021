# Match engine handoff

Updated 2026-12-22. Scope, decisions and criteria: `docs/me/README.md`. Evidence: `docs/me/findings.md`.

## State

- Step 1 done: **go**. The per-frame match code is almost entirely readable on Windows (0.14 % blocked, 12 calls deep).
- Ball proof of concept done: flight, bounce, roll and constants are ported and equal the original code in the oracle, bit for bit on
  72,000 states. Tests `ball_motion` and `ball_motion_replay`. Not compared with a real match yet, and not used by the host.
- Step 2 in part: the ball chain is mapped; the player and match-state maps are not started.
- No VM use. No change to `src/engine/`, `db/seeds/`, FINDINGS.md or master.

## Next

1. Player and match-state maps; read `*RetryWork` and `match::situation::Loader` as possible snapshot and scenario tools.
2. What sets a kick: callers of 0x140872240, the no-spin table, and any random draws there.
3. When a VM window is agreed: one memory dump with the ball in the air (ball information object, 250 samples) as the first real capture
   to compare with `simulate_ball`.
4. Naming proposals for the ball functions as a file under `docs/me/` (seeds stay untouched until integration).
5. Formal ME roadmap and feasibility assessment.

To record the oracle cases again: `python3 -I src/tools/oracle/spec_ball_motion.py <exe> <constant_match.raw> <cases.bin>` (16 s).

## Shared resources

- Private output: `private-reference/me/` only. Tools there: `dis.py`, `xref.py`, `flow.py`, `callers.py`, `cmp.py`, `ballsets.py`.
- The two-heavy-jobs limit counts the S1b session. Check for its gates before a build, IDA run or ctest.
- The worktree has its own clone of `db/functions.sqlite` and a link to the game folder.

## Baseline

2026-12-22, before any code change: build clean, ctest 160 passed, 0 failed, 0 skipped (454 s; `audit_five_seasons` excluded as in
`gates.sh`). Logs: `logs/me_build.log`, `logs/me_ctest.txt`.
