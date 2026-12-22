# Match engine findings

Evidence for the ME investigation (`docs/me/README.md`). Windows addresses are for the pinned PES2021.exe 1.01.00 (image base
0x140000000). PS4 addresses are RVAs of the decrypted EBOOT (image base 0). Confidence words follow the project scale. Results are
static unless a section names the emulation oracle. Nothing here has been checked in the running game. Validation classes V1 to V4:
`docs/me/README.md`.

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
| P-5 deliberate faults | 18 of 18 detected (`src/tools/me/faults.py ball`) |
| P-6 tests | `ball_motion` (made-up constants) and `ball_motion_replay` (recorded cases; skips without them) |
| P-7 rules | no platform headers, no addresses as data, fused multiply-add off |

- Fidelity: **exact against the original code on the tested states** (oracle equivalence). No capture of a real match has been compared.
- Rotation: first compared with a tolerance, because the port and the oracle used the Mac's sine and cosine. **Since F1 it is exact:** the
  oracle runs the Windows library's own code, the port uses `crt_sin` and `crt_cos`, and all 72,000 states are equal bit for bit.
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
- The setup passes the seed in a message, probably to the opponent of an online match, and there is an `OnlineCommandListener` beside
  `CommandListener`. That fits a match that both sides compute from the same seed and the same commands, which would make the engine
  repeatable. The later section "Sources of
  randomness" follows this up.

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
| `match::AnimePlayer` | +2760, and `anime::Human` +8 | 0x1425E34D8 | called by the player |
| `referee::Referee`, chief, linesman | +2384, `Human` +16; chief and linesman also +12296 | 0x142641E78, 0x1426420F0, 0x142642348 | not read |
| `ai::Team` | +8 | 0x1425C4880 | not read |
| `ai::Judge`, `ai::ActionSelectorManager`, `ai::TeamMemberChange` | +8 | 0x1425C50F0, 0x1425C6380, 0x1425C5FC0 | not read |
| `match::CursorManager`, `record::Record` | +8 | 0x14259BD90, 0x142640180 | not read |
| `match::CommandListener` / `Command`, `CommandPlayer` | +40 / +16 | 0x142599D18, 0x14260D060, 0x142610DF0 | not read |
| 31 animation actions (dribble, trap, kick, tackle, sliding, ...) | mostly +8 | see `private-reference/me/tools/derived.py` | not read |

### Automation leads, evaluated

- **Built-in snapshot: not available.** Only the destructor of `match::Player` takes the address of its state block, so this build has the
  layout but no code that saves or restores it as a block. The table above is a list of candidates, and it is not complete: see "Are the
  state blocks enough to restore a match?".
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

## 2026-12-22: how a kick starts (Windows)

Chain read in IDA, from the player to the ball. **Confirmed** by reading unless marked.

1. **Player, late slot** `match::Player` +0x48 (0x1409F1640) takes the position from the animation's root motion, sets the velocity as the
   position difference, and calls the contact step of the animation player, 0x1406EDCE0.
2. **Contact step.** On the animation's touch event it marks the player's kick record (byte +269: bit 0 touched this frame, bit 1
   contested). 0x1406E3210 and 0x1406E47A0 then fill the record. The second is a switch over the kind of action, with one parameter
   function per kind (0x14080FA80, 0x140810010, 0x140810510, 0x140814640, 0x140815BE0, 0x140816C80, 0x140816D10, 0x140817AD0, 0x140819200,
   0x14081B360, 0x14081B7B0, 0x14081B950, 0x14081C640 and others).
3. **Kick record**, about 288 bytes: kind +0, vectors +32 and +44, solver kind +88 (0 to 8), direct velocity +156, blend with the incoming
   ball +236 / +240 / +252, spin transfer +264, flags +268 / +269. The field meanings are **probable**.
4. **Ball control** (0x140424D70, then 0x140425A90, then 0x140425010) visits the 22 records each frame. For every touching player it
   solves velocity and spin with 0x140865D70, which chooses a solver by kind: 0x140868500 / 0x140868AD0 / 0x140866B60 (kind 0), 0x14086B520 (1),
   0x14086A3F0 (2), 0x140869D10 (3), the velocity as given (4), 0x14086B690 (6), 0x14086AB90 (7), 0x140869500 (8). If several players touch
   the ball in one frame, their results are averaged.
5. **Launch.** 0x140870A40 passes the result to 0x140874860, which writes the ball state (ball +100) and marks it changed (+660, with the
   reason in +664: 1 normal, 2 contested, 3 set directly). 0x140872570 then simulates the next 250 samples.

Other writers of the ball state: the contact code 0x14086D6F0 (read in part; which objects it handles is
not established) and the direct setters 0x1408722C0 and 0x140872240.

### The launch, run in the oracle (class V3)

`src/tools/oracle/probe_kick_launch.py` ran the original launch function on 2,000 made-up kicks with the shipped constants. The ball
state received the requested velocity to within 2.8e-6 m/s and the requested spin to within 0.00012 rad/s. Nothing is ported.

- The spin only matches when the comparison uses the game's own arctangent. The game has its own trigonometry: a sine and cosine table
  (0x140A92C80, 512 entries per quarter turn, linear interpolation) and an approximate arctangent (0x140A92D40, 0x140A92DC0) that is up
  to 0.16 degrees off. An exact port must copy both.
- **The shipped ball constants contain a forced kick.** `speedCustom` replaces the speed and angle of every normal kick by
  `debugKickSpeed` (km/h) and `debugKickAngle`; `rotationCustom` replaces the spin by `curve` and `roll`. Both switches ship as 0. With
  them set, three different kicks gave one identical ball state in the oracle (90 km/h and 20 degrees, as asked). This is a change to a
  data file, not to the executable. That the running game reacts the same way is **probable** until tried.

### Where kick error comes from

The solver and launch path draws no random number: none of the 121 direct draw sites found in the executable's match code lies in it. In
the ball code 0x140870020 seeds the ball's generator and only 0x1408735E0 steps it. The error is added earlier, while the player decides on the
kick, from the player's own generator:

| What | Function | Called from |
|---|---|---|
| shot error | 0x1407324B0 | 0x140731D80 |
| pass planning | 0x1408397A0 | 0x140717C50 |
| two others, purpose not read | 0x140955050, 0x1405AE0E0 | |
| spread by ability: ability 40 to 99 gives a spread of 5.0 down to 0.5 | 0x140A927B0, used by 0x14092ED30 | player decision 0x140928FC0 |

So a port can be tested in two separate parts: the decision with its random draws, and the solver, which always gives the same result
for the same record.

## 2026-12-22: the player update (Windows)

Per frame, for each player (**confirmed** by reading as a chain; what the inner functions decide is not read):

| Slot | Function | Work |
|---|---|---|
| +0x10 | 0x140925750 | frame counter; 0x1408BF090; decision 0x140925470 (0x140926B00 with seven parts, then 0x140928FC0); animation request 0x1408BFCF0 |
| +0x40 | 0x1409F1B50 | not read |
| +0x48 | 0x1409F1640 | position from root motion (0x141EB5170, 0x141EB5B30), velocity, history, contact and kick |
| +0x50 | 0x1409224D0 | not read |
| +0x98 | 0x1408BED50 | not read |

- **Movement comes from animation.** Position is the root motion of the playing animation, and velocity is the difference between two
  positions. Player movement therefore cannot be reproduced without the game's animation data and its selection rules. This is the
  largest single dependency found so far.
- Fields: velocity +1596, position +1572 (x) and +1580 (z), own generator +41832, animation player embedded at +28824 (pointer at +2008).
- Tables of live objects: 0x1436F3FC0 holds the 22 player pointers, 11 per team; the officials follow at 0x1436F4070, 0x1436F4078 and 0x1436F4080.
- Sizes: `Player` 108,000 bytes, of which `AnimePlayer` 15,296; `MatchControl` 13,912; ball 3,432; `Sub` 2,488.

## 2026-12-22: sources of randomness (Windows)

Method: every direct call to a generator function from all match classes, 14 calls deep, plus an import check for clock and `rand`
functions. No `rand` or Mersenne Twister was found in match code; two xorshift generators belong to the tutorial (see the section on the clock
readers below, which corrects an earlier "none"). Limit: calls through pointers are not followed.

**Correction.** The earlier section names two draw functions. There are more: 0x140A924E0 (range), 0x140A92530 (range on channel 1, 65 sites, mostly
AI), 0x140A92590 (Gaussian, channel 2), 0x140A927B0 (Gaussian scaled by ability) and 0x140A92880 (raw step). 0x140A928B0 returns a checksum of the
four channels and draws nothing.

| Generator | Seeded by | Repeats offline? |
|---|---|---|
| match-wide (`RandomControl`) | the match seed in `RandomInfo` | yes, if the seed is fixed (question 1) |
| `Player` +2112 and +2280 | 10,000 and 30,000 times the player's index | yes |
| ball +1192 | match setting (env +20) | yes |
| team AI +27664 | fixed numbers | yes |
| **`Sub` +24** (0x140504100) | the clock, modulo 10,000 | **no** |
| **team AI +3032**, two teams (0x14051E400) | the clock, modulo 10,000 and 1,000 | **no** |
| **each player +41832** (0x1406EB670) | the clock plus the player's index, modulo 10,000 | **no** |
| **control-side object +0x5708** (0x140441FC0) | the clock | **no** |
| four process-wide generators (0x1436F36A8, 0x1436F3778, 0x1436F3800, one behind 0x1401C03F0) | never seeded again while the game runs | no; **guess**: used for presentation only |

- **An offline match does not repeat by itself**, because of the clock seeds: **probable** (static).
- **All of the clock seeds are small numbers written once at the start of a match.** A recording can read them from memory: a channel
  that is seeded but never drawn from still holds its seed.
- **In an online match both machines must agree**, so the game replaces the clock there. `off_1434A2D40` points to an interface
  (`match::registry::online::Interface`): slot 17 answers "is this online", slot 55 supplies the shared seed. Offline a null object
  answers false and 0.
- Clock reads outside the generators: controller rumble (0x1414A4340), and 0x142133ED0, 0x1404E8F10, 0x1404E99E0, 0x1404E9A80, 0x1404A02F0,
  0x1404A1230. These six are read now; see the section on the clock readers below.

### Evidence that the simulation repeats from seeds and commands

- Online, the two machines exchange commands (`OnlineCommandListener`, 0x142160E30). Once per second of play each computes a 16-bit checksum and
  compares it (0x142161A30, 0x142161B90, digest 0x142172D80). It covers the 22 player positions, each player's generator, the officials, the
  ball and the score data. A game built this way must give the same result on both machines from the same seeds and commands.
- **This does not establish that an offline match can be repeated.** Offline play seeds from the clock, may use code that online play does
  not, and the online check covers only the fields it compares, once per second. Offline repeatability is a **hypothesis** until F4
  shows it by experiment: the same seeds and commands twice, compared frame by frame.
- The list of fields in that checksum is the developers' own definition of "the same match", so our comparison tool uses the same fields.

### Threads

- The scheduler runs phases in a fixed order: camera, command, exec, collision (init, parallel part, end), post collision, commit of the
  registry, draw (PS4 notes; the phase names are the same on Windows). Each player has its own listener (0x143445EB8 = 1 player per
  listener), so players may run on several threads in one phase.
- Results should not depend on thread order, for two reasons: each object has its own generator, and objects read each other through a
  registry that is committed once per frame. **Probable**; the running check is open. The process-wide generators are the exception.

## 2026-12-22: are the state blocks enough to restore a match?

**No.** The `RetryWork` blocks are necessary but not sufficient (static, **probable**). Outside them lie:

- the clock-seeded generators in `Sub` and the team AI, and the process-wide generators;
- the registry, which holds two copies of the shared data;
- the state of the animation system and the pointers into loaded animation data;
- timers and counters in the match information and settings objects;
- the pointers between objects, which are valid only in the same process.

The executable has no code that restores these blocks. Writing them back into a running game would mix old and new state, so
restoring inside the game is **not recommended**. Two routes remain:

1. **Snapshot into the oracle.** A full memory image of the paused game holds everything, pointers included. The oracle loads it at the same
   addresses and runs single update functions from it. This needs one image per situation and no change to the game.
2. **Replay from the start.** Record the seeds and the commands, and run the match again. In the port this is the normal mode. In the
   original it needs the seeds written at match start by a debugger (allowed only in an isolated test session).

For the port the lesson is a design rule: all match state in plain values, no pointers and no hidden generators, so that saving and
restoring is a copy.

## 2026-12-22: set-piece practice data as test scenarios

- Two data files hold starting positions: `constant_positionCK` (one layout for players 0 to 10, and nine that set only
  4, 5 or 6 of these players in front of a goal) and `constant_positionPK` (four full layouts of 22 players, and an empty one). One entry
  has 368 bytes: a 16-byte header, then 22 records of
  used flag, player number, x and z. **Confirmed** by reading 0x1404343C0 and decoding both files. Which team players 0 to 10 are is open.
- 0x14041A710 loads them during match setup, only when the restart type in the match information (+5460) is 4 (corner), 5 (free kick)
  or 6 (penalty). What sets that field at setup was not found. The VM session answers it.
- They can be edited to place 22 players anywhere at the start of a practice. They hold no ball state, velocity, stamina or tactics.
- Together with the forced kick in the ball constants this gives a repeatable set-up made of data files only: chosen positions and a
  chosen launch. That is enough for ball, contact, wall and goalkeeper tests. It is not enough for open-play AI.
- The richer `SituationData` types are registered, but nothing in this build uses them (none found).

## 2026-12-22: how far the oracle can go

Static count of what each entry point reaches: functions, instructions, and calls through pointers that need live objects.

| Entry point | Functions | Instructions | What it needs |
|---|---|---|---|
| ball launch | 23 | 1,272 | runs today |
| shot error | 17 | 819 | made-up inputs |
| kick solver | 57 | 8,395 | a kick record; made-up or recorded |
| ball update | 90 | 4,723 | an image of a match |
| command update | 97 | 3,519 | an image of a match |
| pass planning | 243 | 18,862 | an image of a match |
| contact step | 346 | 44,052 | an image of a match |
| player, late slot | 476 | 57,279 | an image of a match |
| player decision | 1,064 | 55,451 | an image of a match |
| referee | 1,191 | 75,249 | an image of a match |
| team AI (`Sub`) | 1,359 | 176,564 | an image; 3 functions are blocked |
| whole player update | 1,960 | 167,690 | an image; 1,102 calls through pointers |

- Imports in all of these are mathematics, locks, events and memory functions. None needs graphics, files or the network. So the oracle can
  **probably** run every one of them from an in-match image. The first image decides it.
- Existing images were taken in menus, without a match.
- **Windows mathematics.** The oracle must run the Windows library's own code from the image, not this Mac's. Over 10,000 inputs each, the two
  differ in the last bit for 0.7 to 5.5 % of inputs (`atan2f` 5.5, `tanf` 4.4, `acosf` 2.5, `sinf` 1.3, `cosf` 1.1, `expf` 0.7, `powf` 0.7) and
  never for `sqrtf`. The VM uses the library's SSE2 code (version 10.0.19041.3636), which the oracle can execute.
  **Corrected below:** the game switches the library's other variant (FMA3) off for a match, so other PCs do not differ on that account.
- An exact port needs its own copy of these functions. It exists since F1 (next sections).

## 2026-12-22: protected-code coverage by subsystem

Per-subsystem runs of `coverage.py`, 12 calls deep. "Blocked" is code that the project's rules exclude.

| Subsystem | Functions | Blocked | Blocked functions |
|---|---|---|---|
| ball | 91 | 0 | |
| match control | 13 | 0 | |
| main | 18 | 0 | |
| referee, per frame | 859 | 0 | |
| AI classes | 1,568 | 0 | |
| goalkeeper animation | 1,006 | 0 | |
| player, per frame | 1,759 | 1 | 0x1440D8900, nine calls deep |
| animation classes | 2,630 | 1 | 0x140788070 |
| team AI, per frame | 1,354 | 3 | 0x140511190, 0x140511830, 0x140A426F0 |
| ball-player AI | 492 | 2 | 0x142134FE0, 0x142135430 |
| controller input | 355 | 1 | 0x1408B66B0 |
| referee classes | 1,652 | 4 | 0x140A38460, 0x140A384F0, 0x140A39180, one more |
| replay | 2,041 | 4 | |
| camera | 1,079 | 5 | |
| match framework | 5,925 | 20 | |
| all match classes | 15,303 | 39 | 0.25 % |

- The subsystems overlap, so the rows do not add up. Counts are **confirmed**; calls through pointers are not followed.
- **Every major subsystem is readable on Windows.** PS4 evidence is needed only for single functions, at most 39.
- None of the 39 has a PS4 pair yet. Each needs a manual pairing first, and only when the work reaches it. Until then a port must
  stop with an explicit "unsupported" at that call.

### Cross-platform coverage of this section

Windows was the source for all of it: the questions concern Windows seeds, clock use, the Windows library and protection. PS4 was used
for the scheduler phases only (earlier notes). The PS4 twins of the kick solver, the player update and the generators were not looked up; no
difference between the platforms was searched for.

## 2026-12-22: F1, which mathematics the match uses

- **The match turns the FMA3 variant off (confirmed, assembly).** The constructor of `game_mode::MatchListener` (0x141FB03D0) reads the library's
  FMA3 switch (`_get_FMA3_enable`, 0x141FB0C0D), keeps the value at 0x1437F89EC and sets the switch to 0 (0x141FB0C1B). The destructor (0x141FB0FD0) puts
  the old value back (0x141FB1174). These are the only uses in the executable. So the SSE2 variant is the reference on every PC with this
  library version, and the earlier risk "PCs with FMA differ" is closed. It suits a game that must compute the same match on two
  machines. That is a reading of intent, not proof that a match repeats.
- **Library:** `ucrtbase.dll` 10.0.19041.3636, time stamp 81cf5d89, taken from a memory image of the VM. A newer Windows may ship other code; not
  checked.
- **Which functions.** From the per-frame code of player, ball, match control and referee, by direct calls (number of calling functions):
  `sqrtf` 292, `cosf` 9, `sinf` 9, `atan2f` 6, `powf` 6, `acosf` 4, `fmodf` 4, `floor` 1, `floorf` 1, `tanf` 1. All match classes together add `atanf` 4, `asinf` 3,
  `expf` 2, `logf` 1, `ceil` and `ceilf`.
- **Floating-point mode.** In an image taken in the menus 66 of 67 threads have MXCSR 0x1F80 (round to nearest, denormals kept). One thread has
  0x9FC0 (denormals flushed); which one it is was not found. Match threads are **not confirmed**: VM session 1 reads them from its image.
- **Processor-dependent instructions.** `rsqrtps` (333 places), `rcpps` (71) and `rcpss` (1) give results that differ between Intel and AMD. From
  the per-frame code of player, ball, AI and referee **none is reached** by direct calls. From all match classes one function is reached,
  0x141EAF270, through camera, replay and demo listeners. Calls through pointers are not followed.
- **The game's own functions.** 0x140A92C80 is amplitude times sine of an angle in degrees (710 call sites): 512 steps per quarter turn with
  linear interpolation. Its table is the sine rounded to six decimals, so the port computes it and holds no game data. 0x140A92D40 (935 call
  sites) with 0x140A92DC0 is an approximate arctangent of two values.

### Result

`src/game/math/crt_math.*` (library) and `angle.*` (the game's own) reproduce these functions. Method, claims and the full table: `docs/me/f1-math-criteria.md`.

### What the comparison taught

- **Sampling missed a real fault.** One constant of the power function had two digits missing. 41 million and 100 million pairs showed no
  difference; one pair in 1,000 million did (1.032958984375 squared, a tie between two floats). The fix came with a second, independent check: every
  constant of the port must occur in the library image. The pair is now in the list of special values.
- **A limit that fits is not the limit.** The cosine changes method at 500,000, not at 8,388,608 as the first differences suggested. Both
  values pass the comparison. The image decides.

## 2026-12-22: the six unread clock readers, and other sources of chance

| Function | What it is | Effect on a normal match |
|---|---|---|
| 0x1404E8F10, 0x1404E99E0, 0x1404E9A80 | camera of the pause menu (`menu::MatchPauseCameraSetting`, `...Bg`) | none on the simulation: **probable** |
| 0x1404A02F0, 0x1404A1230 | tutorial "advanced feints and tricks" (`match::StepupTutorialAdvancedFeintsAndTricks`) | none: **probable** |
| 0x142133ED0 | called by a think unit of the ball player's AI (`match::ai::bp::ThinkUnitOnePattern`, 0x142133C80); one case seeds an xorshift from the clock and picks an opponent | returns at once when registry +944 is empty; that slot belongs to the step-up tutorial: **probable** |

- **Correction:** an earlier note said that match code holds no xorshift. It holds two, 0x142133ED0 and its helper 0x14032B3E0.
- The scan for inline generators was repeated with a working control: it now finds the five known generator functions in match code, and besides
  them only these two. An earlier run searched for the multiplier with the wrong sign and could not have found anything of the kind.
- **Still possible, not excluded:** a time step taken from the real clock (session 1 records the step of every frame); memory that is read before it is
  written; order of threads; results that depend on addresses, such as sorting by pointer; the process-wide generators. None of these
  can be ruled out by reading alone. F4 decides by experiment.
