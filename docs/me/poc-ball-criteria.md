# POC: ball flight, bounce and roll

Written 2026-12-22, before any port code. Evidence: `docs/me/findings.md`.

## Scope

In: the integrator (Windows 0x140876360), the air forces (0x140874470), the simulation loop (0x140873EE0) and the ball constants
decoded from the owner's own `constant_match.bin`.

Out: what starts a kick (launch speed and spin), contact with players, posts and net, the four trajectory observers, and playback by
frame time. The POC therefore covers the ball between two contacts. It is not a playable ball.

## Acceptance criteria

- P-1 **Constants.** All 66 fields named by the game's reader (0x141E73EE0) are decoded from the shipped section. Every array offset lies
  inside the section and holds six values. A malformed section is refused.
- P-2 **One step.** The port equals the original function, run in the emulation oracle on the same states, bit for bit in position,
  velocity, spin, timers and flags. States cover free flight, bounce, roll, rest, the no-spin mode, all six surface indices, an
  out-of-range index, negative time steps, the first-step flag and match mode 10.
- P-3 **Trajectories.** At least 200 launches of 250 steps are bit-identical to the original loop.
- P-4 **Coverage.** Every basic block of the two original functions is reached by the test states, or listed with the reason it is not.
- P-5 **The test can fail.** At least eight deliberate faults in the port (wrong constant, sign, operation order, branch limit) are each
  detected.
- P-6 **Regression test.** A ctest with synthetic constants needs no game data. A second one replays recorded oracle cases from
  `private-reference/me/` and skips without them.
- P-7 **Project rules.** `src/game/` rules hold: no platform headers, no addresses as data, no game memory layout in the interface.
  Fused multiply-add is off for this code, because it would change the last bit on Apple Silicon.

## What a pass will mean

- Position, velocity and spin: **exact against the original code on the tested states** (oracle equivalence).
- Rotation: depends on `sinf` and `cosf` of the original's runtime library. The oracle uses this Mac's functions for both sides, so a
  pass proves the formula, not the last bit on Windows.
  *Later (F1): the oracle now runs the Windows library's own functions and the port has its own exact copies. Rotation is compared bit for bit
  and is equal, so it is in the same class as position and velocity.*
- It is not proof of in-game behaviour. That needs a capture of a real trajectory: one memory dump while the ball is in the air.
  *Done on 2026-12-23 (class V4): 4,617 moving steps and 114 whole flights from real matches are equal bit for bit, after one error was
  corrected that the oracle could not show (moment of inertia, `findings.md`, "VM session 1"). Test: ctest `ball_capture`.*

## Stop rule

If two distinct approaches fail to bring the original function up in the oracle or to match it, the work moves to foul severity.
