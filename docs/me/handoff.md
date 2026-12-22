# Match engine handoff

Updated 2026-12-22. Scope, decisions and criteria: `docs/me/README.md`. Evidence: `docs/me/findings.md`.

## State

- Step 1 done: **go**. The per-frame match code is almost entirely readable on Windows (0.14 % blocked, 12 calls deep).
- Step 2 started: the ball chain is mapped on both platforms down to the integrator.
- Baseline: see "Baseline" below.
- No VM use. No change to `src/game/`, `src/engine/`, `db/seeds/`, FINDINGS.md or master.

## Next

1. Read the Windows integrator 0x140876360 in full (decompile in `private-reference/me/ida/win/`). Its literals and constant offsets
   already equal PS4 0x91E430; the air forces 0x140874470 are read.
2. Find the runtime layout of the ball constants (config id 4, getter 0x141E5CA20).
3. Write the POC acceptance criteria, then run the Windows integrator in the emulation oracle on synthetic states. `sqrtf`, `sinf` and
   `cosf` need handlers; `sqrtf` is exact, the other two affect rotation only.
4. Player and match-state maps; read `*RetryWork` and `match::situation::Loader` as possible snapshot and scenario tools.

## Shared resources

- Private output: `private-reference/me/` only. Tools there: `dis.py`, `xref.py`, `flow.py`, `ballconst.py`, `cmp.py`.
- The two-heavy-jobs limit counts the S1b session. Check for its gates before a build, IDA run or ctest.
- The worktree has its own clone of `db/functions.sqlite` and a link to the game folder.

## Baseline

Running at the time of writing: build-opt (RelWithDebInfo, -O2 -g), then ctest without `audit_five_seasons`. Logs: `logs/me_build.log`,
`logs/me_ctest.txt`. The session 144 reference on master is 160 passed, 0 failed, 0 skipped.
