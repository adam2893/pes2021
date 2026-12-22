# Match engine handoff

Updated 2026-12-22. Scope, decisions and criteria: `docs/me/README.md`. Evidence: `docs/me/findings.md`.

## State

- Per-frame code: readable on Windows, 39 of 15,303 match functions blocked. Coverage by subsystem is in findings and roadmap.
- Ball flight, bounce and roll: ported, class V1 (rotation V2). Not compared with a real match, not used by the host.
- Kick chain, player update chain, randomness, state blocks, set-piece data and reach of the oracle: read and written down. Nothing of it
  is ported. The kick launch ran in the oracle (class V3).
- Match recorder and decoder: written, self-tested on the Mac, never run on the VM.
- No change to `src/engine/`, `db/seeds/`, FINDINGS.md or master. Nothing was sent to the VM.

## Next

1. **VM session 1**, when S1b releases the VM: `docs/me/vm-session-1.md` has the user's steps, the criteria and the agent's procedure.
   Files are staged in `private-reference/me/session1/`.
2. Without the VM: F1 of `docs/me/roadmap.md` (exact Windows mathematics and the game's own trigonometry). It is needed whatever the VM
   session shows. Then the kick solver with made-up records in the oracle.
3. The user reviews the roadmap. No formal ME work before that.

## Open questions

- Match seed offline, frame step, source of match information +5460, command format: VM session 1.
- Clock readers 0x142133ED0, 0x1404E8F10, 0x1404E99E0, 0x1404E9A80, 0x1404A02F0, 0x1404A1230: not read; an effect on play is not excluded.
- Player slots 0x1409F1B50, 0x1409224D0, 0x1408BED50 and the inner decision functions: not read.
- The no-spin table of the ball state: who fills it is not read.

Oracle runs: `spec_ball_motion.py <exe> <constant_match.raw> <cases.bin>` (16 s) records the ball cases again;
`probe_kick_launch.py <exe> <constant_match.raw>` (5 s) runs the kick launch. Both are in `src/tools/oracle/`.

## Shared resources

- Private output: `private-reference/me/` only. Tools there: `dis.py`, `xref.py`, `flow.py`, `callers.py`, `derived.py` (RTTI hierarchy), `vt.py`,
  `leaoff.py`, `show.py` (saved pseudocode), `cmp.py`, `ballsets.py`, `cg.py` (call graph: up, down, reach), `needs.py` (what the oracle needs for
  a function), `drawsites.py` and `randreach.py` (generators), `ptrref.py`, `iat.py`. `memop.py` misses offsets up to 127.
- The two-heavy-jobs limit counts the S1b session. Check for its gates before a build, IDA run or ctest.
- The worktree has its own clone of `db/functions.sqlite` and a link to the game folder.

## Baseline

2026-12-22, before any code change: build clean, ctest 160 passed, 0 failed, 0 skipped (454 s; `audit_five_seasons` excluded as in
`gates.sh`). Logs: `logs/me_build.log`, `logs/me_ctest.txt`.

After the ball port (0a5a490): 162 passed, 0 failed, 0 skipped (365 s, same exclusion).

After the recorder and the documents of the second message: 163 passed, 0 failed, 0 skipped (339 s, same exclusion). The recorder and
its decoder were changed once more after that run (one recording per match); `me_record` and the ball tests were run again and pass.
