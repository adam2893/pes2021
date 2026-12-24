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
