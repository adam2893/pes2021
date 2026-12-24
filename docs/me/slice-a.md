# Slice A: ball contacts (M1) and kicks (M2)

Approved by the user on 2026-12-24 (decision 31 in `README.md`), in parallel with S1d. Track C. Goal: a shot or free kick with the original's flight, error and bounce on an empty pitch, computed by portable code only.
Merging into master needs the user's approval.

## Acceptance criteria (written before the code)

Function level (class V1: bit for bit against the original in the emulator)

- **A-1 Playback.** The ball object with its 250 prepared points: simulate all, take one step along the path, append a point. Equal on made-up launches and on the ball objects of the recorded matches.
- **A-2 Launch.** The functions that write a new ball state (kick, contested kick, direct setting) give the same state and the same path.
- **A-3 Goal and surroundings.** Contact with posts, crossbar, net and whatever else 0x14086D6F0 handles: same new state, on made-up balls around both goals and on every contact of this kind in the recordings.
- **A-4 Touches of a frame.** From the 22 kick records to one result, contested touches included.
- **A-5 Solvers.** Every solver kind (0 to 8) from a kick record to speed and spin. A kind that no image reaches is tested on made-up records and marked so.
- **A-6 Kick parameters.** The launch rules by kind of action that matches use: which of them are ported is stated kind by kind, a kind that is not ported stops with an error and never falls back to another.
- **A-7 Error of a kick.** Effective ability, size of the error, mishit, the draws from the player's own generator (same number of draws in the same order).

Frame level

- **A-8 Swap test.** Inside an offline frame of the original, the port takes the place of the original function; the recorded areas of the following frames stay equal to the run without the swap. On every image that reaches the code; a shot, a free kick, a corner,
  a goal kick, a throw-in, a header and a volley at least. A deliberate fault in the port must make the test fail.
- **A-9 Continuation.** Portable code alone carries the ball of recorded matches from touch to touch, on at least one match that was not used while developing.

State and structure

- **A-10 One match state.** Plain values without pointers: copy = snapshot, assignment = restore, one checksum per frame. Two runs from one snapshot are equal. Ball, players (only what slice A needs) and random generators are parts of it; later slices add parts without changing the existing ones.
- **A-11 Production rules.** No platform headers, no addresses as data, no dependency on captures; tuning values come from the game's data files at run time; unsupported cases stop with an error.
- **A-12 Visible result.** A host command plays one kick from a text file and writes the path of the ball; a picture on the pitch is optional and separate from the simulation.

Out of scope: who decides to kick, how a player moves, goalkeepers, the referee, sound and graphics.

## Progress words

| Word | Meaning |
|---|---|
| identified | address, size and role known (list below) |
| understood | read in full, meaning written down |
| verified | the written rule equals the original in the emulator or a recording |
| ported | portable C++ equals the original, bit for bit unless stated |
| integrated | the portable match step uses it |

"Verified" is a statement about the original game. Only "ported" and "integrated" are progress of the engine. The list per function: `docs/me/slice-a-functions.tsv`; the counts are made from it (`src/tools/me/slice_counts.py`).

## Results so far

All comparisons run the original function and the port on the same input in the emulator and compare every output byte (class V1). The inputs are made up on top of the memory of a running match unless a line says otherwise, so equality covers the sampled inputs, not every input.
The recorded calls are replayed by the test `match_port`; the last column says how many deliberate faults the replay notices.

| Part | Port | Calls compared, 0 different | Faults noticed |
|---|---|---|---|
| Path of the ball, launch, rebound, no-spin list | `ball_path`, `ball_launch` | 1,076 recorded calls | 21 of 21, 18 of 18 |
| Nine kick solvers | `kick_solver` | 515 recorded calls | 44 of 44 |
| Touches of a frame, placing, new path | `ball_control` | 960 + 600, 298, 570 | 35 of 35 |
| Contacts with goals, boards, flags, bodies | `ball_contacts` | 1,300 frames | 46 of 46 |
| Set pieces: launch, spin, error | `set_piece`, `match_random` | 5,450 | 50 of 50 |
| Rise limits of a movement | `kick_motion` | 3,800 recorded, 1,400 more | numbers: 136 of 155 |
| Zone of a kick | `kick_motion` | 2,400 | with the line above |
| Speed limits of a kick | `kick_speed` | 3,800 recorded, 5,900 more | numbers: 311 of 337 |
| Spin of a kick | `kick_spin` | 3,800 recorded, 2,600 more | numbers: 285 of 328 |
| Shot in open play | `shot` | 3,300 recorded, 6,000 more | numbers: 197 of 221 |
| Ability of a kick, pressure on it | `kick_ability` | 1,200 and 2,400 recorded; 10,400 and 7,800 compared in all | numbers, see below |
| Size of the error | `kick_error_size` | 2,400 recorded; 6,500 in all | numbers, see below |
| Error of a kick, limits after it, last touch of a movement | `kick_error` | 2,400 of each recorded; the limits 4,100 in all | numbers, see below |
| Contact of foot and ball, limit of the offset | `foot_contact` | 1,200 and 2,400 recorded; 2,400 and 7,900 in all | numbers, see below |

"Numbers" is a stricter check: every number in the source is changed on its own (2 percent, or 1 for a whole number) and the replay must notice it. The changes that go unnoticed were read one by one. Most cannot matter: starting values that are
always overwritten, limits at exactly 0, labels of kick types whose table rows are equal, integer rounding that hides the change. These real cases were not reached by any made-up call: the movement 2617 in zone 15, a lofted pass by a player who stands within 6 cm of the
3 m limit of a cross, and a ball between 24.5 and 25 km/h in the speed class rule.

### Limits and findings of the shot

- The tuning values of the shot come from the section `shoot.o` of `constant_player.bin`: how far the power gauge reaches by distance to the goal (six steps of 5 m), for controlled and for normal shots. The field names are the game's own.
- Kick type 150 is the end mark of the type table. The original reads past its limit tables for it. The port carries the two values that the original finds there.
- The original has a defect for the movements 2474, 2477 and 2617 in zone 15: it takes the arc cosine of a number slightly above 1 and gets a spin that is not a number. The port keeps it. Whether later code of the original catches it was not checked.
- Not part of the port: who decides to shoot, the target, the power and the asked bend. They are inputs.
- The facts that the shot asks other systems for (nearest pressing opponent, position of the kicking limb, part of a movement) are inputs too. The comparison takes them from the original's own functions.

### Limits and findings of the kick error

- The error falls on the last touch of a movement only. A movement can touch the ball up to five times (byte 1 of its description); the touches before go exactly as planned.
- There are three ways to hit a ball badly (it was too fast, across the run, behind the body). Each of them also cancels a planned flight without spin (knuckle ball).
- A bad contact can cost the player his balance: he then goes on with another movement. The animation side chooses it; for the port it is an input. The recorded calls hold 28 such cases.
- Not ported because nothing in the kick depends on it: the rumble of the controller and the note of the intended path (0x1436F2720; who reads it is open).
- Two defects of the original are kept: a movement without any touch counts on (an unsigned comparison), and for a header across the run the lowest share of the error is not scaled by ability.
