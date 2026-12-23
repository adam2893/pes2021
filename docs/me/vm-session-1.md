# VM session 1: read-only match captures

**Run on 2026-12-23 with matches A and B.** Match C, practice and the replayer test were not run: the game was too slow to play by hand and no
controller was at hand. They wait for a later session. Everything here only reads the game: no debugger, no breakpoint, no change to the
executable, to data files or to saves. The plan below is kept as written; results and what a next session must do differently come first.

## Results

| Criterion | Result |
|---|---|
| V1-1 frames | **pass** with the third recorder version: A 0.71 % missed outside the pause, B 0.1 %. After the image, A missed about a third of the frames for a while |
| V1-2 stable | **pass**: 4 of 24,111 frames unstable |
| V1-3 image | **pass**: all 241 areas of frame 6359 equal the image; players, ball and match information found |
| V1-4 questions | answered: seeds, step (54 per second), ball, float mode, whole frame in the oracle. Open: commands, kick records by kind, set-piece trigger (need C and practice); clips against positions and the field comparison of A and B (recorded, not evaluated); the stature factor (the recorded place holds 0, so the place is wrong. Body height itself is at player +1924: 175 to 196 in this match) |
| V1-5 VM clean | **partly**: no recorder process and no task is left, and nothing outside `probe6\me_*` was changed. The recordings and packed images stay there on purpose until the private backup works again (`handoff.md`) |
| V1-6 reusable | **pass**, and more: whole frames run (`findings.md`, "a whole frame offline") |

## Changes for the next session

- Take the memory image while the ball moves and the computer has it. The recorder takes it after 60 seconds, whatever happens. The image of match A shows a ball that
  lay still for 100 seconds, so the comparison with the game covers no kick. Done in the recorder: after the 60 seconds it waits until the
  ball is faster than 10 m/s.
- The windows `action`, `kick`, `root`, `clips`, `clip`, `motion` and `move` of session 1 were read at a wrong address (inside the player instead of behind its
  pointer +2008) and hold no animation data. Corrected in the recorder, with the generator of the kick error added. Everything else in the recordings is right.
- The computer cannot play both teams with one controller: the menu puts it Home or Away, not in the middle. Hands off the controller works, with
  one press of pass at each kick-off.
- The image takes 4 to 5 minutes and 5.25 GB, not two minutes and 4 GB. The game survives the pause.
- The registry entries are zero between frames, so a match only ends after five seconds without them.
- A task of the Windows scheduler starts below normal priority. The recorder raises its own priority; without that 21 to 25 % of the frames were lost.
- The game ran at 47 to 52 frames per second in the simulation and felt slow. The processor of the VM is the limit (4 threads at 97 %), not the graphics
  card.

One tool does the whole session. `src/tools/vm/me_record.ps1` waits for the game, notices when a match starts, and stores about 240 small
memory areas for every frame of the match. Once, after 60 seconds of open play, it pauses the game and writes a full memory image
(about 4 GB). The game then goes on by itself.

## What the user does

The agent stages and starts the recorder first and says when to begin. The user then plays, with nothing else to start or press.

1. Start the game as usual. Go to an **Exhibition match**. Choose any two teams and **note them**. Put the controller marker in the middle,
   so that **the computer plays both teams**. Keep the default match settings.
2. **Match A.** From kick-off, **do not touch any button for 3 minutes**. After about one minute the picture **freezes for up to a minute
   or two**. That is the memory image being written. Do not close the game. After it runs again, wait one more minute. Then pause and
   leave the match.
3. **Match B.** Go back to the menu and start the same match again: same teams, same settings, computer against computer. Leave it
   alone for 1 minute, then leave the match.
4. **Match C.** Play one exhibition match yourself for about 3 minutes. Use some of everything: short, long and through passes, a cross,
   a header, two or three shots, a tackle. Quality does not matter. Then leave the match.
5. **Practice.** In the training menu, start a corner practice and take one corner. Do the same for a free kick and a penalty, if the menu
   offers them. If one is not there, skip it and say so.
6. Say "done" and leave the game open. The agent stops the recorder and checks that the recordings are complete.
7. **Input replayer test (only if the agent says so).** A separate last part, after the recordings are safe on the Mac. The user loads the
   save the agent names and then only watches: the tool presses the keys itself. Nothing is saved. Details: "Last part" below.

If the game does not come back 5 minutes after the freeze, or if it crashes, say so and stop there. Nothing is lost: no save is involved.

## What each part answers

| Part | Question | Result that settles it |
|---|---|---|
| A, B | Is the seed of an offline match always the same? | the match-wide values equal in A and B, and equal to the prediction for seed 0 (2683, 6, 1, 0.4118) or not |
| A, B | Are the clock seeds where the static reading puts them? (The 22 of the kick error were looked for in the wrong place; found later in the image.) | the untouched channels hold values below 10,000 that differ between A and B |
| A, B | Which object differs first between two matches? | `recording.py compare`: first frame and first area that differ |
| A | Is the simulation step constant, and does one frame give one consistent picture? | step value the same in every frame; share of stable frames |
| A | Does the ported ball equal the real one? | the 250 predicted samples of every flight compared with `simulate_ball` (class V4 for the ball) |
| A | Can the oracle run the original update functions from a real match? | one frame computed from the image equals the next recorded frame |
| C | What does a button press look like as a command? | the command area next to the ball and player reaction |
| C | What does each kind of kick write into the kick record? | records of passes, shots, headers with the resulting ball state |
| A, C | Does the clip that plays give the player's position? (step A1) | for every player and frame: clip number, its time, mirror flag, speed and stature factor, against the root motion in the game's clip files |
| A | At which rate does the match count animation time? | the float `rate` (0x14351AE54) in every frame |
| A | Is the stature factor body height / 180? | the factor of all 22 players against the first value of their parameter block (+1924) |
| A | In which floating-point mode do the match threads run? (F1-5) | MXCSR of every thread, read from the image: 0x1F80 expected |
| Practice | What starts the set-piece layouts? | value of match information +5460, and positions equal to the data file |

## Acceptance criteria

- V1-1 The recorder ran from the first match to the end without an error in its log. At most 1 % of match frames are missing, counted from
  the game's own frame counter, outside the pause for the image.
- V1-2 At least 95 % of the stored frames are stable (two whole reads equal). Below that, unstable frames are left out of every
  comparison and the share is reported.
- V1-3 The image loads in the oracle, and the 22 player objects, the ball and the match information are found in it with the same values as
  in the last recorded frame.
- V1-4 Every question in the table has an answer or is listed as open with the reason. No answer is inferred from missing data.
- V1-5 After the session the VM has no recorder process, no task `pesme1` and no change outside `probe6\me_*`.

- V1-6 The image is reusable: `match_image.py` finds the match objects in it, runs one original function, and `rewind()` restores every byte.

## How the captured match is reused

`src/tools/oracle/match_image.py` turns one memory image into a laboratory on the Mac. It exists and is tested on an older image taken in the menus
(`match_image` in ctest):

- original functions run on the captured state, with the Windows library's own mathematics;
- any input can be changed before a run (ability, position, seed, kick record);
- `rewind()` puts every byte back, so one image serves any number of runs without the game and without a person;
- it lists the match objects and the float mode of every thread;
- memory that the image lacks stops the run with its address. Nothing is filled in.

What only a match image can show: whether the update functions run through with locks, thread-local data and calls through pointers. The image is
kept in `private-reference/me/session1/out/` with its SHA-256 and backed up with the rest of `private-reference/`.

## Last part: the input replayer's game test (R4)

Criteria: `docs/vm-input-replayer-criteria-2026-12-20.md`. This is S1b's tool and test; it joins this session only to save the user a second
appointment. Conditions, all required:

1. The recorder has stopped, its files are on the Mac with equal SHA-256, and `recording.py summary` reads them. So the test cannot touch the
   reference captures.
2. The game was closed and started again after the recordings: the test runs under the debugger, the captures must not.
3. S1b agrees that its probe files and saves are free, and the saves are backed up with MD5 first.
4. The open points of the last try are solved beforehand: key flow on a match day, markers for match start and end and for message
   posters. **They are not solved yet.** Until then this part is left out and the session ends at step 6.

## Why this session is the base for automated experiments

The user's condition was that these captures must also prepare experiments without a person. Each later step depends on one result:

| Automated step | What it takes from this session |
|---|---|
| **Offline experiments in the oracle.** Change one input (ability, position, kick record), run the original function, see the effect. No VM, no person | the image, and the check that one computed frame equals the recorded one |
| **Matches without a person.** Computer against computer needs no controller during play; only the menus need input | match A shows that recording runs unattended. The menus go to the input replayer |
| **Comparing two matches automatically** | the comparison of A and B shows which areas are noise and which are state |
| **Repeating a match from seeds and commands** | location and values of all seeds, and the format of the commands |
| **Fixed scenarios** (free kick, corner, wall) | the trigger for the position files. The forced kick in the ball constants is already checked in the oracle |

So after this session the next request for manual play should be the exception.

## Agent's procedure

Files: `private-reference/me/session1/` (`me_record.ps1`, `me_run1.cmd`, `me_stage1.ps1`, `me_unstage1.ps1`). All names are new on the VM.

1. Confirm in the S1b handoff on master and with the user that the VM is free. Check that no `cdb` and no S1b task runs.
2. Compare the copy with the tracked file: `cmp src/tools/vm/me_record.ps1 private-reference/me/session1/me_record.ps1`.
3. `src/tools/vm/push_probe.sh private-reference/me/session1`
4. `src/tools/vm.sh 'powershell -ExecutionPolicy Bypass -File C:\games\PES2021\probe6\me_stage1.ps1'`. It refuses with less than 12 GB free, runs
   the self-test on the VM and creates the task.
5. `src/tools/vm.sh 'schtasks /run /tn pesme1'`, then check that `me_s1.log` says "recorder start". Tell the user to begin.
6. During play, read `me_s1.log`: "match 1 found" (each match gets its own recording, `_m1`, `_m2` and so on), "layout", "snapshot ok", and one line of frame counts per 30 seconds.
7. At "done": run `me_unstage1.ps1`, fetch `me_s1*` to `private-reference/me/session1/out/`, compare SHA-256 on both sides, then delete the
   files on the VM. The image compresses first (about 4 GB raw; the Mac had 23 GB free on 2026-12-22).
8. `recording.py summary` on each recording, `recording.py compare` on A and B, then the table above.

Known limits: the recorder has passed its self-test on this Mac, not on the VM. Its cost to the game's frame rate is unknown; if match A
runs visibly slower, the user should say so. The pause for the image may trip a timeout in the game, which is why it comes in match A and
not in a match the user plays.
