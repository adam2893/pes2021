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
  launch. **Corrected on 2026-12-23:** the factors 0x14349F740 and 0x14349F780 were taken as the 1.0 in the file. The running game sets them to
  0.0020318 and 492.18 (moment of inertia and its inverse); see "VM session 1".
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
- Does an offline match then always start from seed 0? **No (confirmed on 2026-12-23, three matches):** each match has its own 32-bit seed. See
  "VM session 1". **The writer is found (2026-12-23, confirmed: read, and seen in the lab copy):** step 0x141FB1A50 of the match setup. It seeds a temporary generator with 100 times the clock in
  milliseconds, draws once (channel 1, raw) and stores the result (0x141FB24D5, 0x1421B29B0). In an offline match this happens before any match object is built.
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
| error of every kick (first taken for pass planning) | 0x1408397A0 | 0x140717C50 |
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
- Fields: velocity +1596, position +1572 (x) and +1580 (z), own generator +41832, pointer to the action and animation object at +2008. (An
  earlier version of this note placed that object inside the player at +28824. That was **wrong**, see "the action object" below.)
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
| team AI +27672 (first written here as +27664) | fixed numbers | yes |
| **`Sub` +24** (0x140504100) | the clock, modulo 10,000 | **no** |
| **team AI +3040** (first written here as +3032), two teams (0x14051E400) | the clock, modulo 10,000 and 1,000 | **no** |
| **action object of each player +13008, channel 2** (0x1406EB670); an earlier version named player +41832 | the clock plus the player's index, modulo 10,000 | **no** |
| each player +41832 | built-in numbers, the same for all 22 (three matches) | yes |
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
- The list of fields in that checksum is the developers' own definition of "the same match". The full list and our version of it: "one report for the port, the
  original offline and the real game" (2026-12-23).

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

`src/engine/math/crt_math.*` (library) and `angle.*` (the game's own) reproduce these functions. Method, claims and the full table: `docs/me/f1-math-criteria.md`.
The animation code of the engine (`bends`, `clip`, `limb`) uses them too, so that the Mac and Windows builds calculate alike. Two lengths there came from `std::hypot`, which
is a library function and may differ between systems.

- **The arm and trunk bend (0x141B17960) calculates no length, and ours did.** The original turns 25 fixed axes by the turn that each bone has at rest. Those turns are in a game file that our port did
  not read (`body_render_skel.ask`, bone i at 8 + 44 i + 28; the table of the running match holds the same bits). We had taken the axis from the direction of the bone instead and had to divide by its
  length, with three typed numbers for what was left over. Now the port reads the turns, uses the table of axes and keeps the original's order of operations, its quick normalisation and its library sine
  and cosine. Degrees become radians by one multiplication with 0.017453292 (0x1406EFC40 and its neighbours), as in the port. Result: see `f1-math-criteria.md`, "Bends".
- **The solver for legs and arms (0x1415C0390)** takes `sqrtf` (0x1415A1780) of sums of squares. Ours takes a plain square root too now, but of other sums: it finds the bend another way, behavioural,
  0.2 mm apart in the middle case and 7.5 mm at most. An exact port is registered as ME-C18. The original uses a polynomial of its own for sine and cosine there, not the library's.

`std::sqrt` is rounded exactly by every processor we build for (IEEE 754), so it can only differ if a compiler joins it or its sum with another operation. `-ffp-contract=off` forbids that, and it matters:
the same bend built without the flag differed in the last bit in all of 300 cases. Two tests hold on to it on both systems: the stored calls of the original (`bend.bin`, test `match_port`) and the bits of 400
made-up postures through bend, lean, pelvis, legs and arms (test `anim`). The run on Windows is pending.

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

## 2026-12-23: VM session 1, what the recordings show

Two exhibition matches, "Ashton" against Arsenal, recorded read-only: match A (12,334 frames, with a full memory image at frame 6359) and match B
(11,968 frames). An earlier match (19,329 frames, with an image at its last frame) serves as a third. The user pressed pass once at every kick-off
and nothing else. Files: `private-reference/me/session1/out/`, hashes in `me_hashes.sha256`.

### Seeds: every match has its own (confirmed, three matches)

- `RandomInfo` +24 holds 1,196,413,239 in A, 1,045,304,311 in B and 624,861,799 in the earlier match. The three channels of `RandomControl` start
  at 1000, 2000 and 3000 times that number modulo 2^32, as read. **The guess "always seed 0" is refuted.**
- `Sub` +24 starts from one number below 10,000 and the next two (7921, 4785, 9892). The team AI generators start from the same clock value or a
  value a few steps later. Both as read.
- **The 22 player generators at +41832 do not use the clock in these matches.** All start from the built-in 193488 to 193491 and step through the same
  numbers. They were first drawn from at frame 276. The clock seeding read in 0x1406EB670 belongs to another generator, the one in the action object (below).

### The registry is open only during a frame

The registry (0x1436F3DC8) holds **246 references of 44 kinds**, 40 bytes each: match, ball and environment first, then cameras, referees and
players. Read and write pointers are set during a frame and zero between frames. This is why the first recorder version lost the match every second.
The match frame counter (match information +4504) goes up at the end of a frame. Between frames memory is at rest.

### The ball stores angular momentum, not spin (confirmed)

- 0x140875F20 fills 0x14349F740 with the moment of inertia of a hollow ball (0.0020318) and 0x14349F780 with its inverse (492.18). The file holds 1.0 in
  both. It is called only when a ball is created for a match (0x14086CA60 from 0x140424CB0, and 0x140870020 from 0x14086FFF0). Evidence: the code, the
  values in both images, the formula, and the 1.0 still in memory in two Master League captures without a match (S1b probes 64 and 65b).
  An earlier version of this note said it runs before `main`; that was **wrong**.
- The first version of the port used the 1.0 and was therefore wrong for every spinning ball, although it equalled the oracle bit for bit: the oracle had
  the same file values. **Rule for all oracle work: the initialised data in the file is not the data of a running match. Take globals from an image of a
  match, or run the code that sets them first.**
- Corrected in port and oracle, all cases recorded again: 0 differences. **Against the real matches: 4,617 moving steps equal in every bit, rotation
  included, and 114 whole flights equal in position, velocity and angular momentum.** 360 frames had the ball carried by a player. One frame is set by
  other code (a goalkeeper lets the ball go). Test: ctest `ball_capture`. Class V4 for the ball between contacts.

### Float mode

All 63 threads of the match image have MXCSR 0x1F80 (criterion F1-5): rounding to nearest, denormals kept.

## 2026-12-23: a whole frame offline

**The original match engine runs outside the game, on the Mac, and gives the same match, bit for bit.** Tools: `src/tools/oracle/match_frames.py` (runs
frames), `src/tools/me/replay_frames.py` (compares with the recording), ctest `match_frames`.

### What runs

One call of the game's dispatcher (0x141B4F730) after the commit of the registry (0x141B6EED0). It visits the 65 match listeners by phase. The phases are read
from the job graph in the image, which **confirms** the order that was only read on PS4:

| Order | Phase | Listeners |
|---|---|---|
| 1 | begin, command | 1 each |
| 2 | exec | 22 players, chief referee with both linesmen, ball control, main, sub, match control |
| 3 | collision: init, step, end | 1, 5, 1 |
| 4 | post collision | 22 players, and one for referees and ball |
| 5 | commit registry | 1 |
| 6 | camera, draw | 1 each |
| 7 | record, record replay, end | 1 each |

### Substitutions, all stated in the tool

- The thread pool is replaced by one job after another. Locks and `Sleep` do nothing.
- Of the five collision jobs the last registered one does the step. It must run first when nothing runs in parallel.
- The performance counter moves on by a fixed amount per reading. The allocator is the oracle's own.
- 18 listeners outside the match are left out (interface, scripts, sound). None of them is needed for the values compared.

### Result

Match A from its image on (frame 6359), `replay_frames.py`:

- **600 frames computed in one chain (6360 to 6959), 507 of them recorded: 0 bytes wrong.** 241 areas with 55,688 bytes were compared in each frame; 468,916
  words changed in the game during these frames. 44 differences are the value read between two steps (below); padding and the clock hash are not compared.
- **What happened in these frames:** the ball lay still at the feet of the user's player, who got no input. The other players ran, up to 44 m each. No kick,
  no flight, no contact of players with the ball. The result covers movement, positioning, decisions without the ball and the bookkeeping of the match.
- One frame was also computed with the objects in other orders, and 30 frames twice with different leftovers in unused memory: no other differences.

### Bytes that are not match state

Found by running the same frames twice with different leftovers on the stack and a different system clock, and comparing the two runs:

- **Match information +4484 to +4502 belongs to one protected value.** It is stored in changing places, with a hash salted from the system clock
  (0x7FFE0008, `KUSER_SHARED_DATA`). 0x140A3CBC0 writes it. The value itself is not affected.
- Padding bytes in five recorded player areas (`action`, `root`, `clips`, `motion`, `move`) keep whatever the stack held before. They differ from match to match
  and mean nothing. These areas are not the animation data their names say, see "the action object" below.
- **Correction to the list of clock readers:** the executable reads 0x7FFE0008 directly at 29 places. The earlier list looked for calls and missed them.
  The one in the match frame is the salt above. The others are not read; those near 0x140A57BB6 to 0x140A595CB have the same shape (**guess**).

### What it means

- **The simulation is repeatable (confirmed for the tested frames).** Same state in, same match out. The order of the objects did not matter in the
  one frame tested for it: players in reverse, and referee, ball and controllers before the players, gave the same result.
- One value, player +1728 (three floats, the look or hand target; meaning **guess**), is written twice per frame, by the player step and by the draw step.
  The recorder sometimes reads between the two. Both values are reproduced.
- Experiments on whole situations need no game, no VM and no person: change a byte in the image, run frames, compare.
- **Limits:** one image, from open play, with the ball at rest. The comparison with the real game covers no kick, tackle, set piece, goal or stoppage.
  Kicks do run offline (next section), but no recording exists to compare those runs with.
  A new class of memory or a new import stops the run with its address.

## 2026-12-23: kicks offline, from a controller message

**A button press written into the offline match makes the user's player pass, cross or shoot, with the game's own code.** Tool: `match_frames.py`
(`messages`, `kick`, `action`). Class V3: the runs start from a state equal to the game's, but no recording exists of these kicks.

### The controller message (confirmed for kicks)

Each frame the command step (0x14042A4B0) copies 24 messages of 180 bytes into the match, one per controller; 0x1404294C0 then reads them. A message is present
for one frame only. Layout for kicks (0x140A65A00):

| Byte | Content |
|---|---|
| +0 | message type |
| +4, 2 bytes | direction in degrees |
| +6, +7 | two values in 127ths; +7 is the power |
| +8, 4 bytes | flags; for passes and long balls bit 8 or 16 selects a variant (0x140518960) |
| +12 | recorded as 0xFF; probably the receiver, 0xFF = none (**guess**) |
| +13 | number of the player who must kick |

- **0x140927600 gives the message only to the player named in +13.** For everyone else it is replaced by an empty one. This cost several runs: the recorded
  message names player 10, who took the kick-off, and player 5 had the ball.
- The type leads through a table (0x1426468F0, 20 bytes each) to an action number, and the game itself has the names of the actions (0x1434A4D50): 0x50 LONG_PASS,
  0x52 SHORT_PASS, 0x53 THROUGH_PASS, 0x55 SHOOT, 0x57 CENTERING, 0x58 CLEAR, 0x5B KICK_FEINT, 0x09 MOVE_KEEP (sent while the kick button is held), 0x3A FREE_RUN.
- The power gauge in the command area is not needed for the kick. With and without it the ball leaves in the same way.

### First experiments

Same state each time: player 5 stands with the ball, one message in frame 6361, direction 245 degrees. One run each.

| Message | Power | Kick action | Contact in frame | Ball speed | Ball direction |
|---|---|---|---|---|---|
| short pass | 10 % | 9 | 6380 | 46.3 km/h | -158 |
| short pass | 31 % | 9 | 6380 | 48.4 km/h | -158 |
| short pass | 60 % | 9 | 6380 | 59.6 km/h | -155 |
| short pass | 100 % | 9 | 6384 | 69.5 km/h | -153 |
| through pass | 50 % | 9 | 6377 | 69.9 km/h | -154 |
| long pass | 50 % | 8 | 6378 | 62.0 km/h | -156 |
| cross | 50 % | 8 | 6378 | 91.5 km/h | 22 |
| shot | 50 % | 10 | 6378 | 87.6 km/h | 6 |

- The recorded pass at the kick-off of the same match, 31 % power, left at 50 km/h.
- The ball always leaves in animation frame 18 of the kick, which is the contact frame stored in the action state (GetActionState, 0x140A48910: kind +1, frame
  +26, contact frame +28).
- The shot and the cross go toward the goal of the opponents (its centre lies at 8 degrees from the ball), not in the direction of the message.
- Player 5's own generator (+41832) is first used in the frame after the contact. It adds no error to these kicks. The error comes from the action object's
  generator (below).
- With the message that is sent while the button is held (0x09) and nothing after it, the player touches the ball at the next contact frame of his dribble (17 km/h).

### New substitutions

`_finite`, `memchr` and other functions without side effects run as the real library code from the image. The shared lock functions do nothing.

## 2026-12-23: the action object and how good a kick is

### The action object (confirmed; corrects an earlier note)

Every player has a separate object for the present action and its animation: pointer at player +2008, again at +44328, vtable 0x1425E34D8. It is **not**
inside the player at +28824. Checked in the image for all 22 players: the root place at object +8 equals the player's position, and +15128 equals the body
height divided by 180. All offsets in `animation.md` count from the start of this object.

- **Consequence:** the areas `action`, `kick`, `root`, `clips`, `clip`, `motion` and `move` in the recordings of session 1 come from a wrong address. They were
  reproduced offline like all others, but they say nothing about animation. The recorder is corrected.
- The object has its own generator at +13008 (`Random_LcgSet_Draw`, channel 2, through 0x1406E6BF0 for a number and 0x1406EBF30 for a chance in percent).
- **That generator starts from the clock** (0x1406EB670: milliseconds plus the player's index, modulo 10,000). Checked by stepping the 22 captured generators
  backwards: each reaches one start below 10,000 after 711 to 4,634 steps, and the starts rise with the player's index from 4,637 to 5,086, about 19 per player.
  That is the time the set-up of one player takes. **Confirmed.** To repeat a match, these 22 numbers must be fixed too. An image is enough to recover them.
- 25 more objects draw one random number each in every frame (0x1408C0B94). What they are is not read. 22 players and 3 referees would fit (**guess**).

### Which random numbers move a shot (class V3, experiment)

Shot at 50 % power, same state, one generator changed per run:

| Changed | Effect on the ball at the contact |
|---|---|
| player's own generator (+41832) | none |
| match generator | none |
| **action object's generator (+13008)** | direction, height, spin, a little speed |

Draws happen in the first two frames after the button (11 and 12 draws) and again at the contact, 17 frames later. The early ones and part of the later ones belong to the
plan of the kick: 0x140721800 plans the spin and 0x14071ECF0 the top speed. **The error itself is drawn only at the contact**, in 0x1408397A0 ("How an ability
becomes the size of the error" below; an earlier version of this note put it into the plan).

### The effective ability (confirmed: read, and equal to the original in the oracle)

0x14071D770 turns ability, skills, foot and situation into one number between 0 and 1:

1. **Ability by kind of kick:** shot = finishing (+26); short and through pass = low pass (+27), but lofted pass (+28) for the high variants; header = heading (+29).
   The numbers are positions in the live ability bytes (GetActionState_B +112, one byte per ability).
2. **Plus 5 for each skill that fits** the situation. Seen: skill numbers 6, 7, 8, 10, 14, 31, 39 and 40.
3. **Minus the weak foot,** when the kick uses the other foot than ability byte +52 says: `3 + 12 x (3 - w) / 3`, with 22 in the place of 12 for one kind of shot, where w is
   byte +38, from 0 to 3. So **+38 is the weak foot accuracy.** The community notes call it "Conditioning".
4. **Curve:**

| Ability x | Result |
|---|---|
| below 60 | (x - 40) x 0.1 / 20, not below 0 |
| 60 to 95 | 0.1 + (x - 60) x 0.85 / 35 |
| from 95 | 0.95 + (x - 95) x 0.05 / 4 |

**So the ability counts little below 60 and above 95, and nearly all of the difference lies between.** Checked against the original function with the ability
changed in the image, all equal in every bit: finishing with all 60 values from 40 to 99, lofted pass with 11 values, and the weak foot with 56 cases (shot and
pass, accuracy 0 to 3, seven abilities). Skills, headers and a bonus of up to 10 points
(by direction and by +10088, only when +10084 is below 360) are read only.

- **What the weak foot costs a shot:** a finishing of 99 counts as 1.00 with the good foot, and as 0.96, 0.80, 0.63 or 0.44 with the weak foot (accuracy 3, 2, 1, 0).
  A finishing of 75 falls from 0.46 to 0.05 at accuracy 0.
- **A shot settles its foot one frame late.** With the preferred foot swapped, the first frame of the shot is planned with the preferred foot (byte +6586 of the
  part at +2744) and has no penalty; from the second frame on it is the foot of the animation, with the penalty. A short pass in the same position used the
  foot of the animation from the first frame. One position tried; the rule behind it is not read.
- In the first frames of a short pass the planner asks for the lofted pass; the low pass follows from the start of the kick animation.
- **How to change an ability in the image:** the live bytes exist twice, 0x15C0 bytes apart (current and next). Both must be written, or the change is gone after one frame.

### Direction of a shot against finishing

48 shots with `kick_experiment.py`: the same position and message as above (power 50 %), four values of finishing, and the same 12 seeds of the kick generator for
each. Input and output: `session1/experiments/shot_spread.txt`, `shot_spread_1.tsv`, `shot_spread_2.tsv`.

| Finishing (effective, foot of the animation = preferred) | Direction: mean, spread | Height angle: mean, spread | Speed: mean, spread |
|---|---|---|---|
| 40 (0.00) | 10.1, 2.0 degrees | 7.7, 1.3 degrees | 88.1, 0.5 km/h |
| 65 (0.22) | 10.4, 2.2 | 7.7, 1.1 | 88.1, 0.7 |
| 80 (0.59) | 10.1, 1.6 | 7.3, 0.7 | 88.3, 0.6 |
| 99 (1.00) | 10.1, 1.0 | 7.1, 0.4 | 88.3, 0.6 |

Spread is the standard deviation.

- **A better finisher shoots closer to one line, not faster.** From 65 to 99 the spread of the direction falls to about half, that of the height to
  about a third. The mean direction and the speed do not depend on finishing here.
- With 12 seeds the ratio of two spreads is loose: resampled, 65 against 99 gives 1.4 to 3.3 in direction and 2.2 to 3.5 in height (95 %). **40 and 65 cannot be told apart**, which
  agrees with the flat start of the curve.
- For one seed, the shots of all four abilities mostly lie on one side of the mean and come closer to it as finishing rises. Three seeds are exceptions (6, 7 and 8:
  40 is closer than 65, or 99 farther than 80). The reason is in the next section: the ability changes the width of a bell curve that is cut off at its limit and drawn again, so another
  width can lead to another draw.
- **Limits.** One position, about 72 m from the goal: flown on with the ported ball, none of the 25 shots tried reaches the goal line. So these numbers describe the launch,
  not goals. A position near the goal needs another image, or players moved in this one. The other players were the same in all runs.

### How an ability becomes the size of the error (confirmed: read, and equal to the original in the oracle)

At the contact the game first computes the perfect launch, then spoils it. 0x14083CC30 decides how much can go wrong, 0x1408397A0 draws and applies it. Direction,
height angle and speed each get three numbers:

| | Limit | Width of the bell curve | Chance of the positive side (this shot) |
|---|---|---|---|
| Direction | (1 - Q) x 22.5 degrees | 0.75 + 4.25 x (1 - W) x (1 - W) | 50 % |
| Height angle | (1 - Q) x 22.5 degrees | same rule | 75 % (too high) |
| Speed | (1 - Q) x 30 %; for shots with contact group 1 or 2 only a quarter of it | same rule | 0 % (always too slow) |

- Q and W are between 0 and 1. Each is mixed from four factors (0x1408413C0: sorted from the largest, then again and again `r = (r x next + next) / 2`), so the worst factor
  counts most. Three of the factors describe the situation: position of the ball and body, speed, opponents close by.
- **The ability enters W as `0.25 + 0.75 x e`,** with e the effective ability of the section above. In Q it only has small effects through the situation.
- The error is `|N - 50| / 50 x limit`. N is a number from 0 to 99 from a bell curve around 50 (0x140A92590, Box-Muller with a table for the logarithm); numbers outside are drawn again.
- A second roll can move the error towards its full limit: `error x (1 - s) + limit x s`. It is the second chance of a poor contact that did not happen (next section). Seen in passes, not in the two shots.
- A third outcome is a poor contact, see the next section. It occurred in 26 of 48 passes and in none of the 48 shots.
- The result goes through the game's rough arctangent and sine table, then through 0x140720AE0, which adds the way the ball was already moving. In the test shot that step leaves about 81 % of the error in direction.

**So a good finisher does not have a smaller worst case, but far fewer bad shots.** The test shot at 50 % power:

| Finishing | Limit of direction | Width | Spread of direction by this rule | after 0x140720AE0 (x 0.81) | measured above, 12 shots |
|---|---|---|---|---|---|
| 40 | 5.3 degrees | 3.50 | 2.9 | 2.3 | 2.0 |
| 65 | 5.2 | 2.68 | 2.7 | 2.2 | 2.2 |
| 80 | 4.9 | 1.63 | 2.1 | 1.7 | 1.6 |
| 99 | 4.7 | 0.93 | 1.2 | 1.0 | 1.0 |

Full power doubles the limits (9.9 degrees at 65, 9.8 at 99): there the factor of the situation falls from 0.85 to 0.61.

**Check** (`session1/experiments/x_error_rule.py`, output `error_rule.txt`): the contact frame of four kicks (shots at 50 % and 100 % power, short pass, long pass), four values of the
ability and six states of the generator each, 96 runs. The rule computed outside the original agrees in all of them: effective ability 96 of 96, mixed factors 576 of 576 and limits and
widths 576 of 576 in every bit; effect on the launch 210 of 210 within 0.0001 degrees and 0.00001 of the speed. The other 26 runs were poor contacts.

**Limits.** One player and one position; whether other feet and body parts follow the same rule was not tried. How the situation factors are computed is read in outline only: they are long tables by body part,
direction and speed. The predicted spreads come from a simulation of the rule with an exact logarithm, not from the original function. Headers, volleys and
set pieces were not tried. Nothing is ported.

### When a kick is mishit (confirmed: read, and equal to the original in the oracle; two of the three causes with a forced ball or run)

0x14083CC30 also decides whether the foot meets the ball poorly. Each of three causes has a value p. The largest value wins.

| Kind | Cause | p |
|---|---|---|
| 0 | The ball arrives too fast | `(K - k x e x e) x c`; K is 0.85, 0.90, 0.95, 0.68 and k 0.2, 0.2, 0.2, 0.08 for contact group 0 to 3 |
| 1 | The player runs fast and kicks across the own run | grows from 16 km/h to 24 km/h (21 km/h at 90 degrees and more) and with the angle between run and kick; falls with e |
| 2 | The kick goes backwards past the body (contact parts 0, 2, 15 and 17) | falls linearly with e. Group 1: `0.4 + 0.4 x c1 - 0.3 x e`, c1 grows with the planned speed of the ball: 0 at 50 km/h, 0.9 at 60 km/h |

- **Kind 0:** c is 0 at a lower and 1 at an upper speed of the ball. For contact group 2 they are 22 and 44 km/h with e = 0, and 38 and 52 km/h with e = 1, times a factor for the direction (0x140840570: about 0.33
  for a pass behind the body, 0.82 for the pass at 60 degrees, 0.99 for the shot). The speed that counts is the mean of the ball's speed and its speed relative to the player. A skill (number 11 for shots, 12 otherwise) takes off 20 %.
- **Roll:** kind 0 needs none and takes over p as the share. Kinds 1 and 2 are rolled against `int(100 x p)`. If that fails, a second roll against the same number sets the share s = p of the normal error;
  otherwise the kick has the normal error with s = 0.

**What a poor contact does:**

- **Kinds 1 and 2:** the direction misses by `max(limit, 8 degrees) x sin(90 + 45 x (1 - r / 1000))`, r from 0 to 999, so always by 71 to 100 % of the limit. The speed loses its full limit. The height
  keeps its bell curve. The point of contact also moves away from the centre of the ball, which adds spin.
- **Kind 0:** direction, height and speed stay as planned, but the foot meets the ball up to about 0.25 off its centre (unit not established). 0x140720AE0 turns that into the
  miss: 0 to 18 degrees sideways and between 33 % slower and 6 % faster in the test kicks. If neither of its two rolls succeeds, the kick gets the plain normal error, without a share (seen on 2026-12-23 in a volley: 9 runs).

**Meaning for play:** a first-time kick at a fast ball, a kick across the own run and a pass behind the body each have their own risk. A better ability lowers it, but even at 99 a hard pass
behind the body still has a chance of 45 % (63 to 69 % at 40).

**Check** (`session1/experiments/x_poor_rule.py`, outputs `pr_a.txt`, `pr_b.txt`, `pr_c.txt`): two short passes and a shot, abilities 40, 80 and 99, three states of the generator, twelve situations, 108 runs.
Kind, chance and share equal in 108 of 108. Effect of kinds 1 and 2 before 0x140720AE0 equal in 40 of 40, within 0.01 degrees and 0.00003 of the speed.

**Limits.** In the recorded scene the ball is at rest and the player slow, so for kinds 0 and 1 the speed of the ball or of the player was forced for the contact only (the original code with
changed inputs, not a situation from a match). Contact groups 0 and 3 did not occur in these kicks: their numbers are read, not checked. The factor of 0x140840570 and the
size of the offset of kind 0 are read in outline. Goalkeepers, headers, volleys and set pieces were not tried.

### Which part of the body, and headers in recordings (2026-12-23)

- **Kick type** (confirmed: read): an int16 at action object +10066. The table 0x14344E380 has a row of 16 bytes per kick type; byte 13 is the contact group of the mishit rule.

  | Group | Kick types |
  |---|---|
  | 0 | 57-64, 77-80, 82, 84-96, 107, 111-115, 118-120, 123, 130-136, 140-142, 146-148 |
  | 1 | 33-38, 42-56, 75, 76, 81, 83, 98, 99, 102, 104, 106, 108, 109, 116, 117, 126-129, 138, 139, 143-145 |
  | 2 | 28-32, 39-41, 65-74, 97, 100, 101, 103, 105, 110, 121, 122, 124, 125, 137 |
  | 3 | 1-27, 149 |

- **Group 3 is the head** (confirmed: read). Byte 12 of the same row is the kind of technique, and 0x14071D770 takes the heading ability exactly for the kinds 0 and 1. In the table these are the kick types
  1 to 27 and 149: the same rows that have group 3, and no others. Kind 1 (types 11, 13, 20, 21) is a second sort of header; what sets it apart is not read.
- Kinds 2 to 12 are played with the foot or body and use finishing, low pass or lofted pass. For kind 4 the weak foot costs up to 25 instead of 15 points. Row 0 (kind 13, group 4) stands for "none".
- **A headed shot with skill 6 counts 5 points more** (confirmed: read): only when the game's kind of play is a shot. The weak foot, the other skills and the bonus of up to 10 points do not apply to headers.
- **Kind of action** (byte at action object +9305) at the ball contacts of the first lab match, 272 contacts: 3 (126, dribbling and trapping), 22 (56, passes), 18 (15, hard kicks), 72 (11), 24 (12, clearances with foot
  and head), 25 (7), 21 (3, headers). The meanings in brackets are **guesses** from ball height and speed.
- **Seen in a whole match** (lab copy, run `s8_01`, 39,768 recorded frames, 245 kicks with a kick type; `tools/kinds.py`). All 29 kicks of group 3 met the ball between 1.28 and 2.70 m. That agrees with the reading. Of the other
  214 kicks two met it above 1.2 m. The fastest ball by group: 104 km/h (group 2), 81 (group 1), 67 (group 0), 62 (head). That groups 2, 1 and 0 are instep, inside and outside of the foot is a **guess**.
- **Volleys are kick types of their own only in part:** the types 59, 60, 66 and 68 met the ball at 0.6 to 1.95 m, but type 59 also at 0.11 m. One shot at 0.77 m was type 66, one kick at 1.95 m type 68.
- **Restarts:** the three kicks in phase 3 (free kick or kick-off) used type 42, as a normal pass does. No corner, penalty or direct free kick was identified, so set pieces stay open.
- **How the parameters are chosen** (confirmed: read): 0x1406E47A0 takes 0x14080FA80 for kinds 19 and 97, 0x140810010 for kind 21, else 0x140814640. For the kinds of clip 9, 31, 37, 41, 51 and 64 it takes
  0x14081B950 (kind 24), 0x14081B7B0 (kind 28) or 0x140819200.
- **Lead time** (measured): in that match the action of a header starts 15 to 27 steps before the ball is met, with the ball between 1.8 and 2.4 m high at contact. So an image taken at the start of the action still has the
  whole header ahead of it, and the original code can play it offline.

### How much spin a kick gets (confirmed: read, and equal to the original in the oracle for the kinds in the table)

0x140721800 gives the ball its spin. It depends on the kick type and on one angle (its fifth argument, probably how far the kick turns across the body; not followed). Only for a few kick types does an ability count.
The two numbers are rotation about the axis across the flight (negative = backspin) and about the vertical axis (side spin, sign for one foot; the other foot mirrors it). S(a, b) rises from 0 at a to 1 at b.

| Kick types or kind of technique | Backspin | Side spin |
|---|---|---|
| **Headers** (kinds 0 and 1), also kinds 5, 6, 8 and 10 | -1 | 0 |
| Kind 2 (instep, types 28-30, 34, 36-38) | -2.9 to -3.1 | -1.5 - 2.3 x S(20, 120 degrees), up to 0.5 more by chance |
| Kinds 3 and 12, group 0 / 1 / 2 | -0.25 / -1.5 / -2.5 | -3.8 x sin(90 degrees x S(20, 120)), at least 0 / 1 / 1.5 |
| Kind 7, group 1 / 2 | -1.2 / -2.0 | 3 x S(10, 80) |
| Kind 9 | +1.5 | 4 x S(3, 20) |
| Kind 11 | -3.8 to -4.0 | -3.3 x S(20, 120) |
| **Types 100 and 101** | -1.5 | -(5.5 + 2.5 x c x c), up to 1.5 less at high power |
| **Type 102** | -1.5 | -(5 + 2 x c x c), up to 1 less |
| **Types 103 and 104** | a quarter of the side spin | **+(5 + 2.5 x c x c)**, up to 1.25 less: bends the other way |
| Type 31 | -8 | small |
| Type 70 / 81 / 108 | -5 / 0 / 0 | 2 / 0.5 / -1 |

- **c is curl:** ability number 33 as `(x - 40) / 59`, less up to 24 points for the weak foot (`3 + 21 x (3 - w) / 3`). The name "curl" is **probable**: this function is the only direct reader of number 33 found (`tools/ability_sites.py`).
  So a player's curl does nothing in an ordinary pass, shot or header. It counts in the curled kick types 100 to 104, and in kind 2 close to the goal at an angle of more than 30 degrees (read only).
- Kind 4 (types 65, 66, 69, 72-74, 105, 122, 123) rolls whether the ball bends in or out: -0.5 to -1.5 backspin and up to 3 side spin (read; the size of the first part seen, the chances not checked).
- A ball that already moves adds its own part (0x14071ECF0 and 0x140875170), at most 6.5 and only when the relative speed is low; the total is at most 8.5. Read only: in the test the ball was at rest.
- Unit: revolutions per second fits the angular momentum seen in the test kicks (**probable**).

**Check** (`session1/experiments/x_spin.py`, `x_spin_rule.py`, `spin_table.txt`): the original function called inside one offline frame with each of the 149 kick types, two values of curl and five angles, 894 calls, chance numbers forced to 0.
The rule agrees within the two decimals printed in 834 of 834 calls; the other 60 are kind 4, whose rolls were not predicted. Whole kicks agree with it: four shots with curl 40, 60, 80 and 99 are equal in every digit, and so are two long passes.

### How a shot is aimed (probable: read, partly followed)

0x1406E4874 picks the function by kind of action; a normal shot goes to 0x1408183C0. It takes the aim point (action object +11220), the spin from 0x140721800 and the speed from 0x14080EFC0,
flies the ball forward for up to 250 steps and turns the launch back by the angle that the spin would bend it. So the curve is compensated before the error is added. Forcing single
draws showed it: another choice of spin turned the launch by 5 degrees with nothing else changed (`draw_force.txt`). Limits on the height come from 0x14071CDE0, and the pressure of the three nearest opponents
from 0x140723320.

## 2026-12-23: energy of the players

Every player has two kinds of energy: a large store for the whole match and a small one for sprints. The code was read, and followed over 60 offline
frames of match A with all 22 players (`session1/experiments/x_energy.py`, output `energy_60.txt`). "Frame" is one of 54 per second.

**Total energy.** Two protected whole numbers in the player state: the present value at +200 and the capacity at +232. 0x140A58550 gives the percentage.

- **Capacity at the start of the match** (0x140922DD0) = 400 x S x k, with changes for form and position:
  - S is byte +53 of the squad record (**probable:** Stamina), at least 5, raised by 10 % from 70 on, 20 % from 80, 30 % from 90 and 40 % from 95, cut to a whole number.
  - Form of the day (squad record +88): 0 adds 6,000 k, 1 adds 2,000 k, 2 changes nothing, 3 takes 4,000 k away, 4 takes 8,000 k away.
  - Position 0 (goalkeeper) adds 8,000 k. The result is never below 16,000 k.
  - k is the number at +88 of the match environment object (`match::registry::MatchEnvRef`, registry +704). It is 10.0 in match A. **Probable:** length of the match in
    minutes. The costs per frame do not depend on it, so a longer match needs a larger store.
- **Start value** = capacity x fitness (squad record +93, at least 10 %).
- **Change per frame** (0x14092FAD0) = 60 x n / 54, cut to a whole number. It runs only while the ball is in play (match information +4460 = 1; meaning **probable**).

| speed | n | change per frame |
|---|---|---|
| standing (up to 0.05 km/h) | +9 | +10 |
| up to 8 km/h | +7 | +7 |
| up to 13.5 km/h | -1 | -1 |
| up to 22 km/h | -15 | -16 |
| faster | -19 | -21 |

n is 5 lower when the short-term energy is not full, and 1 lower when the player's own team does not have the ball situation (**probable**). In some movement states it is 2, 3
or 10 lower, and there are extra costs for other situations. Their conditions are read only in part.
- **Half-time** (0x140923060) gives back 9,000 k, for positions 1 and 2 another 3,600 k, for positions 3 to 6 another 7,200 k. Before extra time it is 5,400 k, and 1,800 k or 3,600 k more.

**Short-term energy.** One protected number at +264, at most 1,920 x total percentage, where the percentage counts as at least 20. 0x140A581C0 gives it in percent of that maximum.
Change per frame (0x14092B950):

| | without the ball | with the ball |
|---|---|---|
| up to 22 km/h | +5 | +3 |
| faster | -3 | -4 |

A full store of 1,920 lasts 11.9 s of sprinting, or 8.9 s with the ball, and fills again in 7.1 s. What little energy does to pace and acceleration is in `animation.md`,
"How fast and how sharply a player runs".

**Checked against the original:**

| what | result |
|---|---|
| capacity | 22 of 22 players equal, with forms 0, 1, 2 and 4 and both goalkeepers |
| short-term change | 1,320 of 1,320 equal: 1,192 times +5, 60 times +3, 68 times -3 |
| total change | 1,320 changes, each one a value the rule allows. The small deductions were allowed for, not predicted one by one |

**Read only, not seen in a run:** form 3, a sprint with the ball (-4), half-time and extra time, the larger deductions.

**The protected numbers** are a scrambled copy with a check value, stored by the game's own ordinary code. Each write picks one of four places with the system clock (0x7FFE0008).
This explains some of the clock readers that were open: there the clock decides where a number is stored, not its value. These bytes can differ between two equal
runs, so a comparison of memory must leave them out.

Cross-platform note: Windows only. The Windows functions are short and readable, and they could be run; PS4 was not consulted.

## 2026-12-23: one report for the port, the original offline and the real game (F3)

**A difference between two runs of a match is now named: first frame, object, field, both values.** A run is a set of files in the recorder's format. The real game writes
them (`me_record.ps1`); the original running offline (`replay_frames.py`, also with a kick from an experiment file) and the ported ball (`ball_capture_check`) write them too. `match_report.py` compares any of them, bit for bit.

### Results

| Comparison | Result |
|---|---|
| original offline against the real game, match A | 600 frames run, 507 of them recorded, 241 areas: no difference; 44 values read between the two steps that write them |
| ported ball against the real game, matches A and B | 4,613 frames in which a kicked ball flies, bounces or rolls: position and velocity equal in all, rotation equal in 4,520 and explained in 93 (below) |
| ported ball against the original offline, a shot that was never played in the game | 181 frames of the flight: no difference, rotation included |
| ten deliberate faults, put into the memory of the running original | all ten found in the right frame, object and field (ctest `match_frames`) |
| the same run twice | no difference |

### The ball as the match sees it

The path of a kick is computed once. In each frame the game takes the next point of it and stores what the rest of the match works with, at +100 of the ball object. **Confirmed**
by reading 0x140870E90 and by the 4,613 frames; ported as `see_ball`:

- **Position:** the point of the path.
- **Velocity:** the way since the last point times the frame rate. This is not the velocity of the simulation: at a bounce the ball the players see is slower or faster than the one that is computed.
- **Rotation:** the one of the path, brought to length 1 once more by the draw step (0x14086D570). This changes the last digit at most.

The last point has two effects on recordings. In 23 frames the recorder read the rotation between the two steps. In 70 frames it is off by the last digit, because the recorded launch rotation is
the rounded one and the flight was computed with the one before: for two of the three flights whose end differs, a neighbour that rounds to the recorded value gives the exact end; for the third none was found
within two digits (**probable** there). Two samples of match A hold the ball of the next frame, read while that frame was computed.
Fractions of a step (slow motion, **guess**) did not occur and are not ported.

### The checksum of the online match

0x142161B90 adds up: x and z of the 22 players, the chief referee and the two linesmen together; the four words of each player's generator; launch and end state of the ball; the first point of its path; the
total energy of players 0 to 20 (its loop ends one too early, so player 21 is left out); statistics, score data and values of the controllers. The report computes the recorded part of it and says when the
online check would have noticed a difference. The way the numbers are combined is checked against the original function 0x142172D80 (ctest `match_frames`).
This corrects the shorter list in "Evidence that the simulation repeats": **confirmed** by reading for places, generators, ball and energy, **probable** for the rest.

### Matches A and B from the first frame

Same teams, no input. **What differs at the start is the clock:** the generators of `Sub` and of the two teams, the match-wide numbers, and unused memory. All 22 players stand on the same places, with the same
own generators, until frame 275. The first visible difference is in frame 61: three players move by 1 mm or less, each of them in only one of the two matches. **Probable:** idle movements chosen by the clock-seeded generator
of the action object, which these recordings do not hold. The kick-off (frame 275) then spreads the difference to all.
For F4 this is good news: the numbers to write at the start of a match for a repeat are few and known by address.

**Name found on the way:** player and official +1584 hold the last position (three floats). Moving a player before a frame changes this field and the velocity, not the new place, which comes from the animation.

## 2026-12-23: two starts of the game, one match (F4, game half)

**Two separate starts of the original game played the same first half, 19,857 frames long, to the last bit.** Only the numbers that the game takes from the clock were replaced
(lab copy, through a debugger). Players, officials, ball, kicks and all recorded generators agree. So a match is fixed by its start numbers **up to the first goal or half time**
(corrected on 2026-12-24, see "ten matches in one night": this half had no goal), and an experiment can repeat that stretch and change one thing in it.

| | Runs `s11_01` and `s15_01`, computer against computer, no input during play |
|---|---|
| Frames in both recordings, first half | 19,687 of 19,857 |
| Areas compared | 285, together 57,008 bytes per frame |
| Lasting differences in the first half | **none** |
| Areas that differ for one to three frames | read by the recorder in the middle of a step; equal again afterwards |
| Checksum of the game's own online check (recorded part) | equal in 19,664 frames; the other 23 are such reads |
| First lasting difference | frame 19,858, at half time |

- **What must be fixed (confirmed: read, and shown by the two runs):** 34 numbers.

  | Number | Where | Value in the lab |
  |---|---|---|
  | match number | 0x141FB24D5, match setup | chosen per match (`-Seeds`) |
  | ids of the five officials | taken over at 0x141FBA563, match setup | 9 16 21 20 34 |
  | substitutions (`Sub`) | 0x140504311 | 7001 |
  | both teams | 0x14051E501 | 7001 |
  | control object | 0x1404422A7 | 7001 |
  | action objects of three officials and 22 players | 0x1406EBAC9 | 7001 |

- **The five officials were the last piece.** With other ids the chief referee moved differently from frame 115 on, about 1 % per step, and through the referee the whole match changed (first
  a player at frame 339, a kick at 534, the ball at 570). That the numbers are ids of officials is **probable**: five numbers from 1 to 35, different in every match, and they change the steps of the
  referee and nothing else at first. That the ids stand for bodies of different height is a **guess**.
- **Where they come from** (read): the match settings, a block at +219488 of the edit data, hold them at +112. 0x141FB9FB0 copies them through 0x1414C1080 into the match environment. In Master League
  0x141551080 fills them: 35 ids in seven groups of five, by competition, shuffled. Its seed row calls them "pass ids" (`MLUserMatch_ShufflePassIds`); **they are most likely the match officials.**
  **They do not come from the clock (correction of 2026-12-26):** in a career its own generator draws them there, checked by the Master League work against 20,522 recorded matches. 0x141FBA563 only takes them over.
- **Match environment** (probable: read and seen): reached without an open registry by `[[[0x1436F3DC8] + 696] + 16]`. The values in use start at +4, the values for the next frame at +0x94; 0x14041B530 copies the second
  set over the first. The officials are at +0x34 and +0xC4.
- **Half time ends at a different frame** (cause and remedy: "Why equal matches part" below; solved in the lab copy on 2026-12-24). While the second half is prepared all players stand still. `s15_01` left this pause one frame earlier than `s11_01`. Shifted by one frame both runs agree
  for another 184 frames. Then the players' own draws part during the kick-off. **Probable:** something there depends on the absolute number of the frame. For a repeat of a whole match the length of the
  pause has to be fixed too.
- **A third start** (`h1_01`, same numbers) was equal too, in all its 1,081 frames.
- **The original offline gives the same match** (next section): so the offline runs, too, can be checked against recordings of moments that lie after the image.
- **Not shown:** that a match with input by a person repeats, and that other teams, weather or stadiums repeat.

**The report tool** compares two starts of the game now (`match_report.py <run> <run>`). It leaves out memory addresses and bytes that nothing writes (table `TWO_STARTS`, measured with this pair), and counts a
difference only when it lasts longer than five frames. A match that went another way never became equal again.

**Other clock readers, no effect on the match so far:** 0x1420AF930 belongs to `match::PlaybackController` (replays). 0x141FB2980 fills eleven numbers of the setup object (+108076).

## 2026-12-23: a header and a volley offline (F2 and F5)

The lab run `h1_01` saved memory images at the moment a player began to head or volley the ball. It has the same start numbers as `s11_01` and `s15_01`, so those two recordings show what the
real game did next. **The original offline did the same, in every compared byte:**

| Image | What follows | Against the real game |
|---|---|---|
| frame 1126 | header, player 13, kick type 8, ball at 2.57 m, contact in frame 1153 | 61 frames, 285 areas, equal to both recordings |
| frame 383 | volley, player 4, kick type 43, ball at 0.45 m, contact in frame 452 | 101 frames, 285 areas, equal to both recordings |

**This closes a limit of the offline frames:** until now they were checked only with the ball at rest and without a kick. Here the ball flies, two players play it, and the launch with its random error is that of the real match.

### How a header goes wrong (confirmed: read, and equal to the original in the oracle; one header, partly with another ball)

Headers follow the rules of the sections "How an ability becomes the size of the error" and "When a kick is mishit", with the numbers of contact group 3. Checked with the header of
frame 1153, heading 40, 65, 80 and 99 (`x_error_rule.py`, `x_poor_rule.py`, outputs `head_*.txt`):

| Check | Equal |
|---|---|
| effective ability, mixed factors, limits and widths | 24 of 24, 144 of 144, 144 of 144, in every bit |
| effect on direction, height and speed, ball forced to stand still | 72 of 72, within 0.0001 degrees |
| which mishit, its chance and its share, twelve situations | 108 of 108 |

- **A header of a fast ball is a "too fast" contact.** The ball came in at 55 km/h (falling included). For the head the harmless speed is low: 57 - 23 w km/h with e = 0 and 65 - 23 w with e = 1, the share reaches its
  limit 20 to 23 km/h above that, and all of it is multiplied by the factor for the direction (62, 70 and so on instead for the other value of a flag that is not understood). Here w was 1 and the factor 0.37 to 0.47. So a
  ball of 13 to 20 km/h was already too fast, and from 21 to 30 km/h the share was at its limit. The recorded header was such a contact.
- **Heading hardly helps there:** the share falls only from 0.68 (heading 40) to 0.60 (heading 99). The head then meets the ball beside its centre, by the same distance for every heading ability; in the recorded situation the
  ball left 9 to 12 degrees off the planned direction (three states of the generator).
- **The ball leaves the head with 40 to 52 % of the planned speed,** in normal contacts too. So this is how a head passes on speed (0x140720AE0), not a fault of the header. For the volley it is about 100 %.
- **With a slow ball** the limit of the direction is 13.1 degrees with heading 40 and 11.2 with 99 (the test shot: 5.3 and 4.7), and the bell curve narrows from 4.0 to 1.8. So a good header is steadier, but the
  worst case stays large. The height is always too high (24 of 24 runs) and the speed always too low (24 of 24).
- This is the first "too fast" contact of an unchanged scene. The earlier ones had a forced ball.

### The volley follows the same rules (confirmed in the same way; one volley with the weaker foot)

Player 4 meets a falling ball of 43 km/h at 0.45 m (kick type 43, contact group 1, a pass). Mixed factors 216 of 216, limits and widths 216 of 216, effects 27 of 27; mishit, chance and share 36 of 36.

- **A first-time kick at a falling ball is a "too fast" contact as well,** and here the ability matters: the share is 0.52 with low pass 40, 0.30 with 80 and 0.04 with 99. With 99, 7 of 9 runs still ended as a normal kick, with 80 2 of 9, with 40 and 65 none.
- **There is no rule of its own for volleys** in this chain: kick type, contact group and the speed of the ball decide. The volley keeps 98 to 102 % of the planned speed.
- The error of the speed goes both ways here (4 slower, 5 faster of 9), unlike in the test shot and the header, where it was always slower.

**Limits of both.** One header and one volley. The causes "running across" and "past the body" did not occur with the head. The other sort of header (kick types 11, 13, 20, 21) was not tried. The factor of the direction and
w are taken from the running original, not computed.

## 2026-12-24: ten matches in one night, and how far equal start numbers carry (F5, game half)

**Ten matches ran with nobody at the machine: eight complete, two marked `FAILED` with a reason.** Run `night1`, 3 hours 6 minutes, match numbers 1 1 2 2 3 3 4 4 5 5.

| | |
|---|---|
| Complete | 02 to 08 and 10, 19 to 26 minutes each |
| Failed | 01: no window within 90 s. 09: still on the loading ring after 180 s (picture). Both are slow starts of the game; the loop went on by itself |
| Restored | saved settings copied back before every match; afterwards the seven live saves and the original program had their old hashes, and no file in the original folder was newer |
| Changed since | waits raised to 180 s for the window and 360 s for the title |

**Pairs with equal numbers, compared with `match_report.py`** (the last one from two different runs):

| Pair | Number | Equal until | What happens there |
|---|---|---|---|
| 07, 08 | 4 | frame 18,597 | half time; no goal before |
| 05, 06 | 3 | frame 2,521 | 56 and 67 frames after a goal, the goal scene starts |
| 03, 04 | 2 | frame 2,466 | the first frame after a goal |
| 10, `sp1_02` | 5 | frame 13,469 | the first frame after a goal. `sp1_02` was frozen for its images before that: taking an image does not change the match |

- **Correction: a match repeats until its first goal or half time, not for a whole half in general.** The pair of 2026-12-23 had no goal in its first half.
- **Why a goal ends it** (read; the last step is **probable**): byte +4535 of the match information stays 1 until the goal scene begins. The match control clears it (0x14044B5F0) when the status of the scene
  (`Control` +472) is 10. The status machine 0x14047C830 waits in status 3 until the scene object reports 4 at its own +472, then in status 4 for a screen effect, then takes one frame per status. The wait
  in status 3 looks like loading from disk: for the same goal it took 49 and 60 frames with number 2, 56 and 67 with number 3. In the equal stretch of the runs `s8_01`, `s11_01` and `s15_01` two free kicks
  had equal waits (213 and 193 frames). Other free kicks took 145 to 182 frames, so a scene before a free kick may vary too (**guess**; no equal pair shows it). The players walk during the wait, so its
  length changes the match.
- **Corrected on 2026-12-24:** an earlier version said that half time ends with a key of our own script. It does not: the players take their places nine frames before the pause menu opens, and the match clock stands still in that
  menu, so the moment of the key has no influence. Half time is a scene like the one after a goal; its length differed (470 and 472 frames), not its loading.
- In run 04 ten players instead of eleven reacted to the goal. The next section explains it.
- **Use:** take experiments from the stretch before the first goal, or continue offline from an image. The next section fixes the waits through the debugger.
- **A changed match number changes the match:** 5 and 1000003 (the runs of 2026-12-23) part from 1 at frame 801, 4 parts from 1 at frame 3,478. Numbers 2 and 3 played the same match up to the goal at frame 2,466.
- `match_report.py` got more bytes that are no match state (`TWO_STARTS`); with them it names the frames in the table by itself.

### Why equal matches part, and what fixes it (lab copy only)

Things that are not part of the match reach into it at every scene (goal, free kick, penalty, half time, replay): files that load, and a layer of the menus that runs on a thread of its own. Read in the code and seen in the running game with breakpoints:

| Cause | Where | Seen | Hold in the lab copy |
|---|---|---|---|
| **Loading:** the match waits until the files of the scene are loaded; the players walk on meanwhile | scene object 0x141F59380, state 3 to 4 at 0x141F594ED, asked by the control status machine 0x14047C830 in status 3 | 4 to 40 frames | always 90 frames |
| **Loading of the next camera cut** inside a scene | 0x141F598D6; the scene counts the waited frames at +596 | 0 to 12 frames | always 30 frames |
| **Screen effect of the menus** before and after a scene; the menus run on a thread of their own | 0x140A67AA0 asked in status 4 (0x14047CBF3) and 11 (0x14047CEAA) | one frame of difference after the goal scene | always 60 frames, from run `sw4` on |
| **Fade before the first cut and at the end of the last one**, drawn by the same layer | 0x141F5A0B0 (class FixDemoManager, slot +0x98) asks the fade object 0x141F159F0; answers used at 0x141F59667 and 0x141F57409 | running for 1 to 3 frames before, 4 or 5 at the end; the scene ended at 3,976, 3,978 or 3,979 | 20 and 60 questions, one per frame, from run `sw6` on |
| **End of a scene asked for by the menus, or next cut not loaded in time** | control status 14, 0x14047D017 | never in the matches so far | 60 frames, prepared |
| **Generator of the scene manager** (object 0x1437F5D50, seeded from the clock when the program starts, 0x141F4C950) | 0x141F51FD0, 0x141F52060 | chooses the goal scene and with it how many team mates join the scorer (0x140A60590, `Sub` +141, 0x140504D20) | state for seed 7001 |

- **Result: a whole match repeats.** With all these holds two starts of the game with number 3 (`sw6_01`, `sw6_02`) played the same match from kick-off to the final whistle (frame 42,836) and its end scene, goal scene and half time included: in all 43,671
  frames that both recordings hold (last frame 43,843), the ball, the places of all 22 players, the phase of the match and the generators are equal, apart from single frames that the recorder read in the middle of a step
  (`x_whole_match.py`). All 31 scene events fall on the same frames. The real loading and drawing times below them differ from run to run, as before.
- **One value stays different from the second half on, and it is a real difference, not a reading error:** a running time in the ball object (+10540) is 10 ahead in one run. It grows by 10 in every frame while the clock of the match runs
  (43,143 of 43,623 frames; 0x140A579B0) and is set to 0 when the ball is set up for a half (0x140A571F0). In frame 23,845 one run set it to 0 first and added 10 afterwards, the other the other way round (`x_ball_clock.py`). **Confirmed** by the
  recorded values. That two jobs of the same frame ran in another order is **probable**: it is the only explanation found, the order was not watched.
- What the value does: its only reader (0x140A57750) turns it into minutes and seconds and then into a share between 0 and 1 for the object that draws the ball (0x140873BA0, +96). **Probable:** how worn or dirty the ball looks. No reader in the
  movement or decision code was found (all code outside `.impdata` searched), and nothing else in the recordings changed.
- **Three kinds of difference between equal matches**, to be kept apart: (1) real and lasting: only this value so far; (2) read in the middle of a step: gone after at most five frames, other places each time; (3) memory that nothing writes, and
  addresses (table `TWO_STARTS`).
- **On the way there:** nothing held: apart at 2,521 at the latest. Loading, cuts and generator held (`sw3`): equal to 3,918. Screen effect held as well (`sw4`): cuts equal, end of the scene one frame apart. Both fades held as well (`sw6`): equal to the end.
- **Limits:** shown for one match number, one pair of teams, fine weather, computer against computer. Another number has not been repeated yet.
- **Clock of a scene (confirmed):** a cut moves by 60/54 sixtieths of a second per frame, so a cut with a length of 200 takes 180 frames. The rate 54 is a constant (0x141E532C0), not measured, and the lengths of the cuts were the
  same in all runs. The scene is an object of class `FixDemoMatch` (RTTI); its cuts come from `common/demo/fixdemo`.
- That the scene manager's number caused the ten instead of eleven players of run 04 is **probable**: the choice of the scene decides that number, and with the number fixed both runs of `sw3` had the same players. It was not turned back to show the opposite.
- These holds change the match compared with an untouched game (longer waits before scenes). Recordings made with them are experiments, never reference captures.

### Set pieces in these recordings (confirmed: 104 restarts, by place on the pitch)

Match information +5460 is the kind of restart. It keeps its value until the kick.

| +5460 | Restart | Place of the ball | Seen | Action kinds of the taker (action object +9305) |
|---|---|---|---|---|
| 1 | kick-off | 0, 0 | 30 | 22 |
| 2 | throw-in | side line, 34 m | 13 | 99 (35 to 42 km/h) and 100 (40 to 76 km/h) |
| 3 | goal kick | 47.8, 2.6 | 26 | 22 low (84 to 89 km/h, 6 to 8 degrees), 98 high (103 to 106 km/h, 20 degrees) |
| 4 | corner | 52.3, 33.2 | 16 | 18 high (91 to 99 km/h, 14 to 17 degrees), 22 low (42 to 77 km/h) |
| 5 | free kick | anywhere | 18 | 18 (13 times), 19 (3), 22, 25 |
| 6 | penalty | 41.6, 0 | 1 | 104 |
| 7 | end of a half | | 16 | |

- The taker's action starts 75 to 96 frames before the kick, for a throw-in 20 frames. The recorder can take images there now (`-DumpKind 18:0,98:0,99:0`).
- Kind 25 is a shot (**confirmed**: 78 contacts of this kind in open play and one direct free kick at 107 km/h). Speed, height, direction and spin are in the next section.

## 2026-12-24: corner, goal kick and throw-in offline, and their launch rules (F2 and F5)

**The original offline plays a corner, a goal kick and a throw-in as the real match did.** The rules below give the same launch and the same random error as the original code in every call. A corner has a random error of its own kind;
the goal kick and the throw-in have none. The one recorded penalty fits its rule.

**Correction:** commit 6b11f8e said that none of the three has a random error. That was wrong for the corner: its error is added after the launch function, in another place than for open play. The recording showed it (99.85 km/h, the launch
rule alone gives 97.70).

### Four set pieces against the real match (confirmed)

Images from the lab run `sp1` (match numbers 7001 and 5), replayed with `replay_frames.py` and compared with the recording by `match_report.py`, 285 areas per frame:

| Restart | Image, player | Frames compared | Result |
|---|---|---|---|
| throw-in | `me_sp1_02_k99`, 3 | 71 | all equal |
| goal kick | `me_sp1_02_k98`, 11 | 120 | equal; one frame was read by the recorder in the middle of a step |
| corner | `me_sp1_01_k18`, 5 | 140 | equal apart from the frame of the image itself (2 areas), two frames read in the middle of a step, and three frames of the value that is written twice per frame |
| free kick shot | `me_sw3_01_k25` (match number 3, frame 36,619), 20 | 165, of them 71 after the kick | equal apart from three frames of the same value (where players 7, 8 and 9 look) |

The first free kick run ended at frame 36,746 because the original then calls 0x1409D6C20, whose body lies among the relocated functions and is not on the project's list. The only reason is its call of `sqrtf`, an import that the list of
allowed library functions does not hold. The oracle refused it, as it should. **Since 2026-12-24 `sqrtf` is allowed** (user decision) and the oracle stops at a negative argument (`pesemu.py`; tests in `tests/tools/pesemu_relocated_test.py`). Zero, positive numbers, -0
and NaN only return a value, read in the library's code (0x34CE0, version 10.0.19041.3636). Six bodies joined the list, 1,590 in all: 0x143FA8420, 0x1440ECF40, 0x14415B290, 0x1448EEC30, 0x15B6EE400 and 0x15B6EFA70. An earlier count here said seven; the
seventh, 0x144046290, also calls `atan2f` and stays out. Repeated with the new list, the run goes on to frame 36,784: 165 frames, the first
127 equal to the earlier run, and against the recording only the three frames of the table differ. It then stops at the relocated body 0x143F56560 (stub 0x140511190), which is not on the list because it holds an indirect jump, a form that `classify_relocated.py` does
not model. It was not read.

The kick or throw lies inside the compared stretch each time.

**The written rules give the same free kick shot** (`x_sp_rule.py` and `x_sp_error.py` with this image; **confirmed**). Player 20 (kicking power 73, place kicking 75, curl 77), type 33, 30 m from the goal, power 0.796, no lift, curl 0.1:

| | Speed towards goal, up, sideways (m/s) |
|---|---|
| launch rule, without error | 23.708, 7.311, 14.693 (103.8 km/h) |
| with the random error, from the draws of the player's generator | 24.413, 7.470, 14.589 |
| real match, frame 36,713 | 24.41, 7.47, 14.59 |

The same runs called the original 1,000 more times with made-up inputs inside this free kick: 5,005 of 5,005 launch values and 1,001 of 1,001 errors equal. The earlier 20,010 and 12,000 calls had been made inside a corner.

### Which functions a set piece uses

- The three functions that give an open-play kick its random error (0x14083CC30, 0x1408397A0, 0x1408413C0) are not called for these three (**confirmed**, seen offline).
- 0x1406E47A0 picks the launch function by the type of kick: types 32, 38 and 50 (corner) go to 0x140816D10 when the kick already has a power, type 63 (long goal kick) to 0x140810840, types 33 and 39 to the same launch as a
  **direct shot**, types 27 and 28 (throw-in) to 0x14081C640. Without a power, types 32, 38 and 50 take the pass functions of open play. Type 54 (penalty) goes to 0x140815BE0. Type 25 goes to 0x1408145B0 and types 56 to 61 to
  functions of their own: not checked.
- Then 0x1406E2EA0 lets the solver make the launch and calls the error function of the action. For the corner that is 0x140731D80 with 0x1407324B0 (next but one heading). In the goal kick and the throw-in the ball gets exactly
  what the launch function wrote, and no error function runs (**confirmed**, one kick each).
- Target, power, curl and lift come from the decision code (not read). The recordings hold them: action object +11208 aim, +11212 lift, +11216 power, +11252 target.

### The launch of corners, goal kicks and direct free kicks (0x140816DB0, 0x14080E9D0, 0x14081CBE0)

`private-reference/me/session1/experiments/x_sp_rule.py` calls the original 2,001 times in each of the two images with made-up inputs and compares direction, height, speed, forward spin and side spin:
**20,010 of 20,010 values equal** (within 0.0001 degrees, 0.00004 km/h and 0.000001 of spin), and no call to any of the eight generator functions watched. **Confirmed** as rules of the code. The direct shot equals a real one too (table above). The random error of the next heading comes on top.

Words: `c` = curl (-1 to 1), `lift` (-1 to 1), `p` = power (0 to 1), `part(x, a, b)` = how far x is from a to b, limited to 0 and 1. `far` = the larger of the distances of the ball from the penalty area line and from the middle axis.
`shot` = distance from the place of the restart (match information +5468) to the middle of the goal. Abilities are the bytes +42 (kicking power), +32 (place kicking) and +33 (curl) of the live values; these three names are **probable**.

- **Direction:** the aim angle, turned by -4 `c` degrees for a curl with the inside of the foot, by a fixed 2 degrees with the outside, and by 1 degree when `c` lies between -0.2 and 0.2. The foot is live byte +52.
- **Height** (rise for 7.5 m of level way):
  - goal kick 2.7 - 0.6 lift; low technique (byte +329 is 3) 3.5 - 0.4 lift + 0.4 |c|
  - other 1.1 + 0.8 t + (1.3 + 0.6 t) (1 - lift)/2 + 1.1 |c|, with t = part(far, 30, 50)
  - direct shot (2 + |c|) part(p, 0.15, 1) + 0.8 - 0.2 part(shot, 20, 35); with p up to 0.15 it is 0.3
- **Speed in km/h:**
  - p up to 0.4: 45 + 35 p/0.4 + 10 part(far, 10, 35) + 4 lift, 5 less with the low technique
  - p above 0.4: 87 + (2p - 1)(top - 87) + 8 lift (2 - 2p, limited to 1), with top = 101.5 (goal kick 103) + 7 k - 7 (1 - part(far, 0, 35)) and k = part(kicking power, 40, 95) squared
  - direct shot: 93 + 20 part(shot, 20, 40) + 7 lift, never above 100 + 20 k
- **Side spin:** -c times a limit. With q = (0.6 part(curl, 40, 99) + 0.4 part(place kicking, 40, 99)) squared:
  - goal kick 1; direct shot 5 + 2.5 q - 2.5 part(distance from the ball to the goal, 15, 35)
  - other 4 + 2.5 q - 0.5 (1 at 10 m from the middle line, 0 at the penalty area line) - 0.9 part(p, 0.5, 1)
  - a curl with the outside of the foot keeps a quarter of it. Skill bit 0x8000 keeps 0.3 to 0.5 (more from 23 to 30 m). That this bit is the skill Outside Curler is **probable** (by its effect).
- **Forward spin** (negative is backspin):
  - goal kick -4 (0.9 - 0.1 lift); other -(0.9 - 0.1 lift) times a tenth of the distance to the goal, limited to 2 to 4
  - stick forward: 2.5 w times the stick (0.3 to 0.8) + 0.1, with w = 0.7 part(place kicking, 40, 95) + 0.3 part(curl, 40, 95); the outside of the foot reduces it as above
  - direct shot with the stick at rest or back: 3 times the stick - 1.3 + w, or 0.4 when the side spin is above 1.5
- **Goal kick without a chosen power** (type 63, 0x1408101D0): p = 0.05 + 0.95 part(distance to the target, 15, 60). The real goal kick agrees (59.86 m, 0.9970). The aim is turned against the curl by 0x1404BCAD0; the size of that turn is not checked.
- **Read, not checked:** a kick without spin (record byte +56) takes its small spin from the decimals of the ball position and the frame number, not from a generator. Player number 1624 has limits of his own (110 and 140 km/h instead of 93 and 100 + 20 k).

### The random error of corners and direct free kicks (0x1407324B0)

`x_sp_error.py` calls the original 12,000 times with made-up ability, lift, power, foot, launch, spin and all six kick types. The original draws its own numbers, the rule gets the same numbers: **12,000 of 12,000 equal**, in the shape of
the three bell curves, velocity and spin. **Confirmed.** Generator: the player's own (0x1406E6BF0).

- **Ability:** place kicking (live byte +32), minus 5 for a curl with the outside of the foot, plus 3 when the lift is below -0.1, minus 1 when it lies between -0.1 and 0. With a = part(ability, 40, 99): s = 1 / (1 + exp(5.5 a - 3.0))
  and size k = 0.4 + s / 4.2. So the best taker keeps about two thirds of the size of the worst, and the middle of the curves falls too.
- **Lift** (the stick up or down) sets a factor f and a tilt b: above 0.9: 1.3 and 18; above 0.4: 1.2 and 10; above -0.1: 1.15 and 5; down to -0.9: 1.0 and -5; below: 1.3 and -15.
- **Three bell curves** e1, e2, e3 from 0 to 0.99 with the middle 0.5 + 0.5 m, m = 2 s - 0.5 (f - 1) - 0.2, limited to -0.7 and 1. A coin decides whether e1 is wide (4.0) and e2 narrow (1.5) or the other way round; e3 has 2.5.
- **Signs:** e1 is positive with a chance that falls with the power (between 0.35 and 0.65, drawn towards one half by f), and then counts 0.8, else 0.7. e2 is a coin. e3 is positive in about 60 + b per cent, or 30 + b when e1 and e2 are both above 0.1.
- **Effect:**

| Kick | Height, degrees | Direction, degrees | Speed | Spin |
|---|---|---|---|---|
| types 32, 38, 50 (50 is the corner; the others probably high free kicks) | -4.5 f k e1 | 4.0 f k e2 | +3.75 % x f k e3 | 30 % x f k: twice e3 less when faster, half of it more when slower |
| types 33, 39 (direct shot) | -3.5 f k e1 | 2.5 f k e2 | +6 % x f k e3 | 15 %, the same way |
| type 63 | none | 2.0 k e2 | +3 % x k e3 | none; not used by the goal kick of the recording |

Mean size for lift 0 and power 0.75, computed from the rule with 40,000 kicks each:

| Place kicking | Corner: height, direction, speed | Direct shot: height, direction, speed |
|---|---|---|
| 40 | 1.7 degrees, 2.1 degrees, 1.9 % | 1.3 degrees, 1.3 degrees, 3.1 % |
| 70 | 1.4, 1.7, 1.6 % | 1.1, 1.1, 2.5 % |
| 99 | 0.7, 0.9, 0.8 % | 0.6, 0.6, 1.3 % |

- **Second roll for direct shots** (0x140731D80, types 33 and 39): `x_sp_second.py` calls the original 1,500 times with made-up shots and lets it fly them: **1,500 of 1,500 decisions equal** (**confirmed** as a rule of the code). When
  the ball with its error would cross the goal line under the bar (2.38 m) and within a metre inside a post (3.60 m), a random number below 100 is drawn; is it below 100 s s, the error is drawn again, from the launch without error.
  s = 1 / (1 + exp(5.5 a - 3)), a = part(place kicking, 40, 99). So a weak taker loses most lucky shots into the corner and a good one keeps them: second roll in 160 of 178 such shots with place kicking 30 to 49, 127 of 210 with 50 to 69,
  31 of 149 with 70 to 84, 8 of 144 with 85 to 99. Free kick types 32 and 50 never roll twice.
- The game's own arctangent is up to 0.16 degrees off the exact one. A port needs that table to be equal bit for bit.

### The throw-in (0x14081C640)

`x_throw_rule.py` calls the original 1,500 times with made-up targets, receivers and the skill bit: **1,500 of 1,500 equal** in flight time and forward spin, no random number. **Confirmed.**

- The function sets a **flight time**, not a speed; the solver turns it into a launch. No ability is read, only skill bit 0x80000 (Long Throw: **probable**, by its effect).
- With d = distance from the thrower to the target: slowest throw 35 km/h, fastest 50, both 10 more between 10 and 20 m (table 25 of the game's constants). Only the skill allows the fastest; without it the limit lies at 80 % of the range.
- To nobody, or to a receiver within 2 m of the target: up to 12 m the slowest throw; from there to 20 m the flight time moves 80 % (with the skill 100 %) of the way to that of the fastest throw allowed.
- To a receiver who must run: the ball arrives when they do. They run at 20.8 km/h, plus up to 0.3 s when the target is 30 to 50 degrees off the way the thrower faces; beyond 60 degrees 16 km/h and 0.5 s.
  The slowest and the fastest throw stay the limits. The code uses the receiver's own speed when it is higher than 20.8 km/h: read, not met in the test.
- Forward spin: -0.5 up to 5 m, falling to -4 at 35 m.

### The penalty (0x140815BE0, chip 0x140815960)

`x_pen_rule.py` calls the original in the frame of the corner with made-up targets, power and kicking power: **3,000 of 3,000 calls equal** (1,757 normal, 1,243 chips), no random number. **Confirmed** as a rule of the code; the constants are
table 54 of the game. **It holds in a real match too:** for the penalty in `night1_05` (frame 7,230: power 0.75, target height 0.978 m)
it gives 89.738 km/h, the recording has 89.737, and the spin agrees. So type 54 is the penalty (**confirmed**).

- `up` = part(target height, 0.11 m, 2.22 m), that is from the ball on the ground to just under the crossbar.
- Speed: 65 + 10 up + 30 part(p, 0.2, 1) + 10 part(kicking power, 40, 99) part(p, 0.75, 1) km/h, so 65 to 115. Forward spin: -1 - p/2 - up.
- Chip (byte +330 of the kick is 2): always 50 km/h, 20 to 35 degrees steep, 20 + 15 (1 - cos(90 degrees x target height / 2.44)), forward spin -4.
- The only ability in it is kicking power. The rest is in the target.

### The error of a penalty: its target moves (0x1406E3210, 0x1406B4000)

In the frame of the kick the target gets a random shift to the side and another in height, each evenly spread between -size and +size (generator of the player; the height never goes below the ground). In the recorded penalty it moved from
height 1.22 m and side 2.66 m to 0.98 m and 3.31 m (**confirmed** for this kick). `x_pen_error.py` compares the size with the original: **4,000 of 4,000 calls equal** (**confirmed**):

- a = part(0.6 place kicking + 0.4 finishing, 40, 99); finishing is live byte +26. Half goal width 3.66 m, crossbar 2.44 m.
- size in metres = 0.5 - 0.2 a + part(p, 0.2, 1) (0.8 - 0.3 a) + part(side, 1.22, 3.29) (0.15 - 0.1 a) + part(height, 0.61, 2.20) (0.3 - 0.2 a).
- Skill bit 0x20000000 takes 0.1 off (Penalty Specialist: **probable**, by its effect). A chip adds 0.4, or 0.2 with skill bit 0x80000000 (Chip Shot Control: **probable**).
- So a full-power penalty into the top corner can miss its aim by up to 1.75 m with the worst taker and 0.95 m with the best; a soft one along the ground by 0.5 m and 0.3 m. The power costs most.
- Even spread is read, not counted. There is no pressure or fatigue in this function.

### High free kicks of the computer: the target moves as well (0x1406E3210, confirmed in real matches)

The computer gives most of its restarts no power: 30 of 31 free kicks and 11 of 31 corners (the short ones) in 14 recordings. For a high free kick without power the target gets a random shift in the frame of the kick:

- size in metres = (3 - 1.5 b) (0.45 + 0.5 part(d, 18, 38)) + 1.5 - 0.75 b, with b = part(place kicking, 40, 99) squared and d the distance from the ball to the target in space, height included. That is up to 4.35 m for the worst taker
  and 2.17 m for the best from 38 m on, and 3.0 m and 1.5 m from about 20 m.
- Side first, then length, each evenly spread between -size and +size in millimetres: number below 32,768 from channel 2 of the player's generator, sign from `number % 100` (50 and more is minus), then the next number modulo size.
- **Checked against the real matches** (`x_fk_shift.py`): from the recorded generator state before the kick the rule gives both shifts of **32 of 32** free kicks to 0.1 mm (29 different ones; three are repeats of a match with the same number).
  The only unknown in that check was place kicking. It came out as one value per player over all matches, and for all seven takers it is the value in the memory of the game (`x_place_kicking.py`, image `sp1_01`). **Confirmed.**
- This is the first set-piece rule that is confirmed by predicting random results of real matches and not only by calling the original.
- **Direct shots without power (kick types 33, 39, 43) move in side and height**, not in length: size in metres = (2.5 - 1.5 b) (0.45 + 0.3 part(d, 15, 30)) + 1.5 - b + (1 - b / 2) part(height of the target, 0, height of the bar)
  + 0.5 (1 - level / 6), with b and d as above and a level of the team from 0 to 6. Side as above; then 75 in 100 go up and 25 down by a number below size, never under the ground. The computer gives its shots a power, so no recorded kick used
  this. **Confirmed for the rule:** the original, called in the frame of the free kick of `sw3_01` with made-up targets, abilities, levels and generator states, gave **3,000 of 3,000** results equal in every bit, high free kicks included
  (`x_shift_call.py`). Which team value the level is: not read.

**From the stick to lift and curl** (end of the same function, **confirmed** the same way: 4,000 of 4,000 calls with made-up sticks, both feet and seven kick types; `x_stick_call.py`). Angle = direction of the stick away from its position "back" (180 degrees):

| Angle | Lift, only with the stick more than half way out | Curl, with any stick |
|---|---|---|
| below 22.5 | 1 | 0.1 |
| 22.5 to 66.5 | 0.5 | 0.5 |
| 66.5 to 112.5 | 0 | 0.75 |
| 112.5 to 157.5 | -0.5 | 1 |
| 157.5 and more | -1 | 0.1 |

- Sign of the curl: against the side of the stick; for the 0.1 it is that of the foot (right-footed +, left-footed -; which value of the foot means which is **probable**).
- A third number goes with it: -0.45 for crosses and high balls; for shots -0.3 without real curl, else 0.2, 0.6 or 1.0 for curl 0.5, 0.75 or 1.
- The angle is the game's own arctangent, up to 0.16 degrees from the exact one. With the exact angle 9 of the 4,000 results differ, so a port must use the game's.
- The recorded values fit (corner: 0.5 and -0.5; goal kick: 0 and 0.1).

### Limits

- One direct free kick shot is compared with a real match, and one penalty by its numbers only: no image of a penalty yet. The run `sp3` (2026-12-24, eight matches, seven complete) waited for both and got neither; the free kick
  shot came in `sw3_01`. The only recorded penalty is in `night1_05` at frame 7,230, after its first goal.
- Low free kicks without power (action kinds 19 and 22) are not compared.
- Not read: how the computer chooses target, power, curl and lift, and how a person's controller reaches the stick value and the target.
- PS4: `ps4ref.py win` has no pair for the four functions. The Windows code was clear and is checked by calls, so no PS4 reading was done.

## A change of possession ends every task (2027-01-02)

Confirmed by the machine code, 0x1404F78DB: in the frame in which the ball changes sides the team clears the task of each of its eleven men, before it gives any new one (+536 of the team's data is 0
then; it counts the frames since). The port lacked this. Men kept the covering task after their own team had won the ball and stood more than 30 m from their places for as long as it had it, so that the man
with the ball found nobody to pass to: in the test of two whole teams one side kept the ball for 1,051 of 1,350 frames with one pass. The test `practice` showed it by its rule that nobody may stay far from
his place without coming nearer. The same number replaces the match's own frame counter in the marker's rule (`MarkerSight::since_turnover`), where it had been taken for something else.

## Who runs, and the run past the man with the ball (2027-01-02)

**Who is sent (confirmed in the live checks).** Every second frame (frame & 1 equals the side) the original goes through its kinds of runs (0x140525530), before it gives the marking tasks. A kind looks for its
men, and each run is then written into the man's order as a task with a small set of flags (+648 of the team's data) that say which way he goes. Ported and equal to the original: the full back who overlaps
(task 48), the run to a cross, the run beside the goal and the free rooms they need (`runs.h`, `run_overlap.cpp`, `run_to_cross.cpp`, `run_beside_goal.cpp`, `free_rooms.h`). Only the overlap is used in the match: for the
others the way of running is not ported, and nobody is sent into the box until it is (`RunSight::into_the_box`, PH-21).

**How he runs (0x1426369B0, `run_past.h`).** The goal is a place 5 m behind the last defender, outside everybody who is ahead of him on his side, at least as wide as the penalty area and at most 32 m from the
middle. If he is behind the ball he first goes to the outside of the man who has it. He waits before the line while the way for a pass is not open. He changes his mind in three stages: he looks, he goes inside, he
goes straight; once straight, always straight.

- *The line of offside "in a moment" (0x1405997F0).* Asked with 0 frames it does not mean now. It means the moment at which a ball played to this man would reach him (`RunRules::frames_to_play`).
- *One fault of the original that the port keeps:* beside the man with the ball it counts the opponents near the line, and those who are not on the pitch count too.
- *A man who is himself at the ball* looks up his own distance in his own list of neighbours. He does not stand in it, so the original reads the last, empty entry, which is 0 m in a running match. The two cases in
  which pace differed came from our made-up scenes, which had 1,000,000 there. The port reads the same entry.

**Not ported, and registered:** the slowing down just before the line (0x140592120, 2,330 instructions; also missing in `walk_joining.cpp`), and the way round other men (0x140518CD0).

## A coach's game plan and a man's styles as the match reads them (2027-01-02)

0x141FC1590 turns the coach's record into the game plan of the match. What counts of it is chosen by 0x1408C5920: the three formations (kick-off, with the ball, without it) only with "Fluid Formation", else the first
for all three.

- *Places (confirmed, 180 of 180 equal to the bit, all three tactics of both teams of the recorded match).* The editor's two numbers are steps: the pitch has seven strips of 15 steps in each direction, and a place is
  the middle of its step (0x14051B3F0). The goalkeeper stands at x = -50.
- *A line-up with too few or too many men in a row is corrected (read only, probable):* exactly one goalkeeper, two to five defenders, one to six midfielders, one to five forwards.
- *Byte +0x1469 of the plan is "Fluid Formation".* It had been taken for "a man who stays before the defence".
- *The three values at +436 of a man in the list (confirmed, 22 of 22 men)* are the stars of the squad list for dribbling, low and lofted passes (0x141513A50), which the interface has already.
- *Playing styles (14 of 21 seen in the recorded match, the rest probable):* the bits follow the order of the game's own list, not the numbers in his data. 0x142613D20 says in which roles each counts.
- *The computer's seven styles (confirmed for those 22 men):* bits 0 to 6 are the fields 60, 62, 61, 65, 63, 66 and 64.
- *The men are numbered in the order of the places* of the line-up, the goalkeeper first.

## 2026-12-25: the ball of recorded matches, and what recordings hold (slice A)

Results of the port: `slice-a.md`. Facts about the original that came out of it:

- **The end of the ball's frame waits (confirmed: machine code of 0x140424D70, 38 recordings).** The step of the match (match information +4528) decides whether anyone can touch the ball: in 20 to 22 and 3 yes, in 1 only for a scene that moves the ball or while
  the match is stopped (+4885, or +141 of the options at registry +424), in all others only for a scene that moves the ball. Step 1 also clears the three landings, the three bounces and the landing on the pitch in the new path (0x1408709B0).
- **Who has the ball (+668) is cleared by the contacts in every frame** (0x14086F870, 0x14086F88D) and set again at the end of the frame (0x140872200, only caller 0x140425D8E). On the way to a restart it stays 0.
- **When two players touch the ball in one frame, the order of the teams matters** (105 frames with two or more players at the ball): the recorded target is that of one or the other order. The flag that decides (+597 of the team data) is read; that it means "had the ball last" is a **guess**.
- **An obstacle contact can come in every frame:** a ball that rolls up the stands is reported there again and again (kind 12).

What a recording of `me_record.ps1` holds, for later checks:

- `touchN` is a word that says whether the record is set, then the 288 bytes of the kick record of player N. The state of play (`info.state`, `info.play`) is written after the ball has moved, so the ball of a frame saw the values of the frame before.
- Not recorded: contacts with bodies and flags, the rotation of the hands, a player's height, the team flag +597, the whole path of the ball (only its end).
- The recorder reads while the game runs. In 38 recordings 0.3 percent of the frames are read too late, in the middle of a frame, or missing. `pen1` holds no frames at all.

Two rules that forced steps brought out (confirmed: machine code, watched in the running original, port equal in 208 whole frames):

- **The rest flag of the ball (+659) is the "held in the hands" of the last frame.** 0x1408724A0 copies it before the physics of every frame; the report at the end of the frame (0x140872C10) sets it again.
- **The rotation of the ball is rounded only when the ball is drawn:** the rest of the frame ran, the step is not 3, the match shows the ball (match information +6015 = 0) and a path was published (+10536).

A steered player offline (image k99, one try, **probable**): with a cursor entry of a steered player copied onto player 5 of the computer's team, that player no longer makes the kick that the computer had decided (contact 115 frames after the image), so the entry
takes the player away from the computer. The released SHOOT message of controller 0 in frames 95 and 118 did not make the player kick within 135 frames. Without the entry the message changes nothing. What else a message needs is not known. In `me_s5.dmp`, where a user steers, written messages do give kicks.
