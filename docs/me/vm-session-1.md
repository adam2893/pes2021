# VM session 1: read-only match captures

Approved by the user on 2026-12-22, to run **once S1b releases the VM**. Not run yet. Everything here only reads the game: no debugger,
no breakpoint, no change to the executable, to data files or to saves.

One tool does the whole session. `src/tools/vm/me_record.ps1` waits for the game, notices when a match starts, and stores about 130 small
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
6. Say "done". Close the game or leave it open. The agent stops the recorder and fetches the files.

If the game does not come back 5 minutes after the freeze, or if it crashes, say so and stop there. Nothing is lost: no save is involved.

## What each part answers

| Part | Question | Result that settles it |
|---|---|---|
| A, B | Is the seed of an offline match always the same? | the match-wide values equal in A and B, and equal to the prediction for seed 0 (2683, 6, 1, 0.4118) or not |
| A, B | Are the clock seeds where the static reading puts them? | the untouched channels hold values below 10,000 that differ between A and B |
| A, B | Which object differs first between two matches? | `recording.py compare`: first frame and first area that differ |
| A | Is the simulation step constant, and does one frame give one consistent picture? | step value the same in every frame; share of stable frames |
| A | Does the ported ball equal the real one? | the 250 predicted samples of every flight compared with `simulate_ball` (class V4 for the ball) |
| A | Can the oracle run the original update functions from a real match? | one frame computed from the image equals the next recorded frame |
| C | What does a button press look like as a command? | the command area next to the ball and player reaction |
| C | What does each kind of kick write into the kick record? | records of passes, shots, headers with the resulting ball state |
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

## Why this session is the base for automated experiments

The user's condition was that these captures must also prepare experiments without a person. Each later step depends on one result:

| Automated step | What it takes from this session |
|---|---|
| **Offline experiments in the oracle.** Change one input (ability, position, kick record), run the original function, see the effect. No VM, no person | the image, and the check that one computed frame equals the recorded one |
| **Matches without a person.** Computer against computer needs no controller during play; only the menus need input | match A shows that recording runs unattended. The menus go to the input replayer |
| **Comparing two matches automatically** | the comparison of A and B shows which areas are noise and which are state |
| **Repeating a match from seeds and commands** | location and values of all seeds, and the format of the commands |
| **Fixed scenarios** (free kick, corner, wall) | the trigger for the position files. The forced kick in the ball constants is already checked in the oracle |

So after this session the next request for manual play should be the exception. Still open is the input replayer's last game test (R4 in
`docs/vm-input-replayer-criteria-2026-12-20.md`), which needs the user present once.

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
