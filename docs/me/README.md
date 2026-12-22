# Match engine (ME) preliminary investigation

Started 2026-12-22 on branch `worktree-match-engine` (from master 994da36). Brief: `PES 2021 — Match Engine and AI
Reconstruction.md` (repo root of this branch). This is feasibility research, not the start of the ME milestone; S1b stays the
primary project. Nothing here is merged until the user approves integration.

| File | Holds |
|---|---|
| `docs/me/README.md` | scope, decisions, acceptance criteria, order of work |
| `docs/me/findings.md` | evidence and results (this branch's stand-in for FINDINGS.md) |
| `docs/me/handoff.md` | current state and next action |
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
