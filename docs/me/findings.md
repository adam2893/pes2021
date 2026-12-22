# Match engine findings

Evidence for the ME investigation (`docs/me/README.md`). Windows addresses are for the pinned PES2021.exe 1.01.00 (image base
0x140000000). PS4 addresses are RVAs of the decrypted EBOOT (image base 0). Confidence words follow the project scale. All results
are static; nothing here has been checked at run time.

## 2026-12-22: step 1, the per-frame update and protected-code coverage

### The per-frame chain on Windows

The PS4 chain was read earlier (`private-reference/enrichment/me/sched/notes.md`, F1-F9). The Windows side:

- `0x140418940` registers the match's listeners with the scheduler. It binds these objects to "exec" listeners (read in the existing
  Windows decompile): 22 players at match +0x10 (11 per side), three referees at +0xC0, the ball at +0x7B0, the main object at
  +0x780, the sub object at +0x788, the control object at +0x778, and an optional object at +0xD8. **confirmed** (static).
- Each frame the exec listener walks its targets. `0x140A8EFF0` calls virtual slot 2 (`[vtable+0x10]`) with (context, dt) when the
  match is running. `0x140A8F0F0` calls slot 3 (`[vtable+0x18]`) with (context) otherwise. **confirmed** from the assembly. PS4 uses
  slots 3 and 4, because its tables hold two destructors.

| Target | Class (RTTI) | Table | Running slot | Evidence for the class |
|---|---|---|---|---|
| players | `match::Player` | 0x1426329A8 | 0x140925750 | RTTI name and slot shape; the store into the match array is not traced: **probable** |
| ball | `match::BallControl` | 0x1425988B0 | 0x140424BC0 | equals PS4 table 0x48123E8 slot for slot (same six empty slots); the PS4 update 0x2E0110 has the same call order and registry offsets: **probable** |
| control | `match::MatchControl` | 0x1425984C0 | 0x140421BC0 | constructor 0x14041F9A0, called by the registration, stores this table: **confirmed** |
| sub | `match::Sub` | 0x142597580 | 0x14041ECF0 | constructor 0x14041E4D0, called by the registration, stores this table: **confirmed** |
| main | `match::Main` | 0x142597020 | 0x14041E2B0 | constructor 0x14041E180 is a relocated body outside the allowlist and was not read; class from RTTI and position: **probable** |
| referees | `match::referee::RefereeChief`, `RefereeLinesman` | 0x1426420F0, 0x142642348 | 0x140A36760 | RTTI name and slot shape; store not traced: **probable** |
| optional | open | | | constructor 0x1404347E0 not read; the PS4 twin is a tutorial panel |

### Protected-code coverage

Tool: `src/tools/me/coverage.py` (runs in seconds; full output in `private-reference/me/coverage/`). Seeds are the virtual functions of
every `match::` class named by RTTI, and separately the per-frame slots above. It follows direct calls, tail jumps, leaf thunks and
the listed calls of eligible relocated bodies. "Blocked" means a relocated body that the project's classifier does not list, or any
other target in protected space.

| Set | Functions | Ordinary | Relocated, eligible | Blocked | Blocked % |
|---|---|---|---|---|---|
| per-frame slots, 12 calls deep | 2,823 | 2,806 | 13 | 4 | 0.14 |
| ball slot, 12 deep | 91 | 91 | 0 | 0 | 0 |
| player slot, 12 deep | 1,759 | 1,749 | 9 | 1 | 0.06 |
| all `match::` virtual functions | 2,682 | 2,649 | 30 | 3 | 0.11 |
| the same, 12 deep | 15,303 | 15,111 | 153 | 39 | 0.25 |
| control: referee seeds, 12 deep | 412 | 405 | 5 | 2 | 0.49 |

- These counts are **confirmed** as counts. The reading "the match engine is almost entirely readable" is **probable**.
- The blocked functions are spread thinly: 39 in all, none in the ball code and none in the virtual functions of the AI classes. Two
  sit two calls below the ball-player AI. The PS4 reference has no match row for any of the 39 (stub or body), so a PS4 reading
  would first need a manual pairing.
- The call graph omits jumps whose target is not a function start, so a zero there proves nothing. The tool therefore also decodes
  the bytes of all 11,590 reached ordinary functions. It found three branches into protected space. None is reachable by direct flow
  from its function's entry, and each of those functions contains indirect jumps, so they are **probably** jump-table data.
- Limit: 12,350 indirect call sites in the reached set are not followed. Seeding with every `match::` virtual function covers many of
  their targets, but not callbacks or classes outside `match::`.

**Result: go.** This closes the open risk of `docs/engineering-audit-2026-12-01.md` section 4 and guide question 7, within the limit above.

## 2026-12-22: step 2, first results

### Air forces (read on both platforms)

Below a horizontal speed of 2.78 m/s (squared limit 7.716) only gravity acts, 9.80665 downwards. Above it:

- Drag is -0.5 x coefficient x 1.293 x 0.037110474 (the ball's cross-section) x speed, times the velocity. The speed is first reshaped
  between two limits from the constants block, so drag drops in a middle speed band.
- The Magnus force is the cross product of velocity and spin, scaled by a speed that is capped at 23.61 m/s (85 km/h).
- When the byte at state +116 is set, the spin is taken from a table of six vectors in the state, one per 0.4 s, instead of the ball's
  own spin. The force then scales with the constants the game itself names `nonSpinMin`, `nonSpinMax` and `nonSpinRate`, so this is the
  no-spin (knuckle) shot: **probable**. The first contact with the ground clears it. Where the six vectors are filled, and whether that
  uses random draws, is open.

### The ball moves along a precomputed trajectory

Read on PS4 (settled Hex-Rays text), with the Windows twins located and the ball functions decompiled in IDA. The two integrators
use the same 19 float literals and the same 41 offsets into the constants block, with none left over on either side. The air-force
helper was read in full on Windows and has the same formula on PS4. Function identity across platforms: **cross-platform
corroborated**. Equal behaviour is **probable** until both are run on the same inputs.

| Role | Windows | PS4 |
|---|---|---|
| ball update, running slot | 0x140424BC0 | 0x2E0110 |
| step along the trajectory by dt | 0x140870E90 | 0x909620 |
| sample i of the trajectory | 0x140A6CF70 | 0xBE0900 |
| simulate the whole trajectory (250 samples) | 0x140876020 | 0x91F610 (not read) |
| append one sample | 0x140876200 | 0x91FBC0 |
| simulation loop (observers, out, state, constants, rate, reset, count) | 0x140873EE0 | 0x91F9C0 |
| integrator: flight, bounce, roll, spin | 0x140876360 | 0x91E430 |
| air forces: gravity, drag, Magnus | 0x140874470 | 0x91F3D0 |

- The ball information object holds 250 samples of 40 bytes from +0x88: position (3 floats), rotation quaternion (4 floats), spin
  (3 floats). Offsets and count **confirmed** on both platforms (Windows assembly of 0x140A6CF70 and the 0xFA count in 0x140876020);
  the field meanings are **probable** (PS4 use).
- The update interpolates between two samples, drops the samples that have passed, and appends one simulated sample per step.
- The integrator takes the state (position, velocity, spin, surface index, timers), a constants block, the time step and flags. The
  PS4 body has no random draw. It reads two unit constants held in globals, and the match mode: in mode 10 the ground lies 2.55 m lower
  outside |x| > 60 or |z| > 39.7.
- The Windows integrator's imported math calls are `sqrtf` (seven sites), and `sinf` / `cosf` (one each). On PS4 the sine and cosine
  serve only the rotation quaternion. `sqrtf` is correctly rounded on every platform, so position and velocity can be compared bit
  for bit.
- 39 other call sites use the same integrator (0x14085C000-0x14086C000 and others), so the port would also serve the code that
  predicts passes and shots. That use is a **guess** until those callers are read.
- The loop's time step is 1 / rate (a float global read by 0x141E532D0). The first step after a kick may keep the launch velocity.
  0x140872240 sets position, velocity and spin of a new kick (found in the callers, effects read only in part: **probable**).

### The ball constants

- 0x141E73720 expands the shipped section `ball.o` (1,040 bytes of `constant_match.bin`) into the runtime block: scalars are copied in
  order, and 24 fields are offsets to six values, one per pitch surface. 0x141E73EE0 names all 66 fields. **Confirmed**: the loader was
  run in the oracle on the shipped section and six variants, and `decode_ball_constants` gives the same 740 bytes each time.
- The integrator divides by `gounnderprob` (one fast flat contact in that many becomes a skidding grounder). The remainder of the ball's
  x position in millimetres decides, not a random draw. A mod that sets it to 0 would crash the original; the decoder refuses it.
- By the drag formula, a mod that sets `dragSpeedMax` above twice `dragSpeedMin` gives negative drag at some speeds. Shipped: 97 and 57.

## 2026-12-22: the ball proof of concept passes

`src/game/match/ball_constants.*` and `ball_motion.*` port the loader, the integrator, the air forces and the loop. The original
functions ran in the emulation oracle (`src/tools/oracle/spec_ball_motion.py`) and their results were recorded in
`private-reference/me/ball/cases.bin`. Criteria: `docs/me/poc-ball-criteria.md`.

| Criterion | Result |
|---|---|
| P-1 constants | 7 sections equal to the game's loader, byte for byte; malformed sections refused |
| P-2 one step | 12,000 steps, 0 differ in position, velocity, spin, timer or flag |
| P-3 trajectories | 240 launches x 250 steps = 60,000 states, 32,970 ground contacts, 0 differ |
| P-4 coverage | 1,110 of 1,110 instructions of the integrator and the air forces reached |
| P-5 deliberate faults | 18 of 18 detected (`src/tools/me/ball_faults.py`) |
| P-6 tests | `ball_motion` (made-up constants) and `ball_motion_replay` (recorded cases; skips without them) |
| P-7 rules | no platform headers, no addresses as data, fused multiply-add off |

- Fidelity: **exact against the original code on the tested states** (oracle equivalence). No capture of a real match has been compared.
- Rotation: 0 states outside the tolerance (1e-6 for a step, 1e-4 for a trajectory). The last bit differs in part because clang merges
  `sinf` and `cosf` into one call; with two separate calls an earlier recording of 5,000 states matched bit for bit. The Windows
  library's own last bit is untested.
- Float mode: recording a quarter of the steps again with denormals flushed changed nothing. Static search found denormal flushing only in
  two places that restore the old mode afterwards (0x1422D2470, 0x14238F56E). A mode set by the protected start-up code or a system
  library would not be seen by this search.
- Not covered: the four observers of the loop, the state bytes the integrator never touches (+36 and +140 to +267), and what sets the
  launch. The unit factors 0x14349F740 and 0x14349F780 are taken as the 1.0 in the file; a run-time change is not excluded.
- One harness error is worth remembering: the first variants wrote float bits into an integer field that ships as 0
  (`boundCheckRotationDecRate`), which made the ball reach 10^14 m/s. The port still matched, but those flights tested little. The
  recording was made again with integer fields kept integer.

### Random numbers of a match (Windows, read in full)

- `match::RandomControl` (constructor 0x1404356E0, table 0x14259BC00) holds the match's own generator: three channels of the four-channel
  LCG already named in the seeds (`Random_LcgSet_*`; formula there). State at object +8. **Confirmed** by reading.
- Its base constructor 0x1404357E0 seeds from the clock. The constructor then calls 0x140435E10, which seeds the channels again with
  1000, 2000 and 3000 times one number: `RandomInfo` +24 in the match registry. **Confirmed** by reading. So one 32-bit number fixes the
  starting state of all three channels.
- 0x140435BA0 draws four values when the object is created, and 0x140435EF0 draws four more: a raw draw, 0-99, 0-1 and a fraction. All are
  published in `RandomInfo`, where any match code can read them. The second function is called by 0x140435B30, whose caller was not
  found; that it runs once per update is **probable** (its shape: draw, publish, release).
- `RandomInfo` starts as zero (0x140A6CB80). The only writer of the seed found is step 5 of the match setup (0x141FE20A0). It takes the
  number from a message; step 4 sends this machine's own seed. No other writer was found, in ordinary code or in the 1,584 listed
  relocated bodies.
- Does an offline match then always start from seed 0? **Guess**, with evidence on both sides. For: no other writer is visible. Against:
  step 4 would be pointless if the seed it sends were always 0, so a writer may sit in unlisted protected code or work through a stored
  pointer. Question 1 for the VM in the handoff settles it.
- Prediction for a runtime check, computed by the original functions in the oracle: with seed 0 the constructor leaves 0, 59, 1 at
  `RandomControl` +40, +44, +45, and the per-match values are 2683, 6, 1 and 0.4118. With seed 1 they are 4447, 15, 0 and 31387, 71, 1, 0.0068.
- The setup passes the seed in a message, probably to the opponent of an online match, and there is an `OnlineCommandListener` beside `CommandListener`. That fits a match that
  both sides compute from the same seed and the same commands, which would make the engine repeatable: **guess**. Other sources of
  randomness (clock, other generators, thread order) have not been searched for.

### Where the true match state lives (Windows, RTTI)

Every match object keeps its restorable state in a base class named `<Class>RetryWork`, at a fixed offset. The rest of the object is
references and derived data. Offsets are from the RTTI hierarchy: **confirmed** as class layout. That the block holds the whole state is
**probable** (the developers' name for it), and the block sizes are not measured.

| Object | State block at | Table | Update |
|---|---|---|---|
| `match::Match` | +8 (+8 is the setup step) | 0x142596DC8 | 0x14041AAE0 (setup steps) |
| `match::MatchControl` | +24 | 0x1425984C0 | 0x140421BC0 |
| `match::Sub` | +16 | 0x142597580 | 0x14041ECF0 |
| `match::RandomControl` | +8 | 0x14259BC00 | 0x140435EF0 |
| `match::BallControl` | +24 | 0x1425988B0 | 0x140424BC0 |
| `match::Player` | +2392, and `Human` +16 | 0x1426329A8 | 0x140925750 |
| `match::AnimePlayer` | +2760, and `anime::Human` +8 | 0x1425E34D8 | not read |
| `referee::Referee`, chief, linesman | +2384, `Human` +16; chief and linesman also +12296 | 0x142641E78, 0x1426420F0, 0x142642348 | not read |
| `ai::Team` | +8 | 0x1425C4880 | not read |
| `ai::Judge`, `ai::ActionSelectorManager`, `ai::TeamMemberChange` | +8 | 0x1425C50F0, 0x1425C6380, 0x1425C5FC0 | not read |
| `match::CursorManager`, `record::Record` | +8 | 0x14259BD90, 0x142640180 | not read |
| `match::CommandListener` / `Command`, `CommandPlayer` | +40 / +16 | 0x142599D18, 0x14260D060, 0x142610DF0 | not read |
| 31 animation actions (dribble, trap, kick, tackle, sliding, ...) | mostly +8 | see `private-reference/me/tools/derived.py` | not read |

### Automation leads, evaluated

- **Built-in snapshot: not available.** Only the destructor of `match::Player` takes the address of its state block, so this build has the
  layout but no code that saves or restores it as a block. The table above is still the list of what a snapshot tool would have to copy.
- **Situation loader: narrow but usable.** `match::situation::Loader` (0x1404341D0, reader 0x1404343C0) reads 22 entries (used flag, player
  number, x, z) from a small constants file. The match setup asks for `positionCK_<n>_<m>` or `positionPK_<n>` and only for the set-piece
  practice kinds. These are plain files in `constant_positionCK.bin` and `constant_positionPK.bin`, so starting positions there can be
  changed without touching the executable. The richer `SituationData` types (ball, players, routes) are registered, but no user was found
  yet.
- No string hints at a built-in headless or computer-versus-computer debug mode (11 patterns searched). A missing string proves nothing.

### Cross-platform coverage

PS4 was used for the ball because its pseudocode is complete and settled, and Windows for the coverage question because protection
exists only there. New candidate pairs: the eight rows of the table above, and `match::BallControl` = PS4 table 0x48123E8. The table
0x4812530 (22 slots against 20) is a candidate for `match::MatchControl`, by position and size only. None is registered in seeds.
