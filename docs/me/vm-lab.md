# The lab copy of the game on the VM

Created 2026-12-22/23 (user approval 2026-12-22, "Create the separate game copy and Windows user account"). It is the only place for seed writes,
edited practice data and unattended matches. The original installation and the live saves are never used for that.

## What exists

| Thing | Where |
|---|---|
| Game copy | `C:\games\PES2021_lab` (29.8 GB: 12 program files, `Data`, `download`) |
| Windows account | `peslab`, normal user, hidden on the sign-in screen; own documents, settings and temporary files under `C:\Users\peslab` |
| Lab folder | `C:\games\me_lab`: scripts, `rec\` (recordings), `clean_saves\` (settings every match starts from), logs. Only administrators can read it |
| Tasks | `me_lab_start` (starts the copy as `peslab`), `me_lab_run`, `me_lab_keys`, `me_lab_shot`, `me_lab_record`, `me_lab_play` |
| Firewall | the copy cannot reach the network: "PES lab copy offline (Inbound)", "(Outbound)", and two inbound block rules named "eFootball PES 2021" |
| Password of the account | `private-reference/me/vmconfig/peslab.pw`; the VM holds it encrypted in `cred.xml` |

Tools in the repository: `src/tools/vm/lab/`: `lab_run.ps1` (the loop), `lab_menu.txt` and `lab_match.txt` (the keys), `sd_*.txt` (seeds, through the debugger), `lab_start.ps1`, `lab_keys.ps1`, `lab_screen.ps1`, `lab_play.ps1` with `lab_scene.txt` and `lab_feints.txt`; with the shared
`me_record.ps1` and `replay_input.ps1`. Copy them with `PES_VM_PROBE_DIR=C:/games/me_lab src/tools/vm/push_probe.sh <dir>`.

## Isolation, checked

- Free space before copying: enough after the disk of the VM was enlarged (100 to 200 GB); 79 GB free afterwards.
- Seven program files have equal hashes in both folders; 31 data files are equal in name, size and date (not hashed).
- The copy starts on its own under `peslab`. It showed the first-start setup, so it did not find the live settings. Its saves were created only below
  `C:\Users\peslab\Documents\KONAMI`, its temporary files only below `C:\Users\peslab\AppData`. `peslab` has no access to the documents of the normal account.
- A career save of the normal account loads in the copy without a person (tried by the Master League session on 2026-12-25: same user folder number, copied as administrator; afterwards the documents of `peslab` equal `clean_saves` again).
- After the first start the seven live saves and the original executable had the same hashes as before, and nothing in the original folder had changed.
- **Limit:** Windows would let `peslab` write to `C:\games\PES2021`, as any user of this VM can. The rights of the original folder were not changed, because it was to stay
  untouched. The check is the comparison with the stored lists (below).

## Rules

- Changes go only into the copy: edited data files, and seeds through the debugger. The executable stays as it is; nothing touches the protection.
- Every recording from the copy is marked by its folder and name (`me_lab\rec\...`) and never used as a reference capture.
- `lab_run.ps1` stops when the original game or a debugger it did not start is running. Coordinate with the Master League session first anyway.

## A match without a person

`lab_run.ps1 -Tag <name> [-Count n] [-Seeds list] [-SceneWait frames] [-DumpKind list] [-Kicks list] [-Options list]`, started by the task `me_lab_run`. For each match it restores the saved settings, starts the copy, starts the
recorder, sends the keys and closes the copy. The result is one line in `me_lab\runs_<name>.log`: `complete`, or `FAILED` with the reason; `end.png` shows the last screen.

- **The computer plays both teams** in a Local Match with Coach Mode on. No key is needed from kick-off to half time.
- `lab_menu.txt` leads from the start of the game to "Kick Off" (about 4 minutes): Coach Mode, Anderlecht against Antwerp, day, summer and fine weather, normal form for all. Without this
  the game draws weather and form by chance.
- **Menus are recognised, not timed.** `lab_screen.ps1` compares the colours of the screen with `lab_screens.txt` (72 averages per menu) and writes the name of each menu to
  `screens.log`. The keys wait for the right name. Fixed waits failed: the title screen came after 60 to 86 seconds. `lab_screens.txt` is made from pictures by
  `private-reference/me/vmconfig/make_screens.py`. `lab_screen.ps1 -Picture <file>` prints the distance of one picture to every menu. On an unknown screen the keys stop and the run is `FAILED`.
- `-Seeds 1000003,1000003,1000004` attaches the debugger after the menus and gives everything that the game takes from the clock at match start a fixed value (`sd_*.txt`). The list
  holds the match number of each match, from the front again when it ends. **Equal numbers give equal matches** (`findings.md`, "Two starts of the game, one match"). Fixed for every
  match: the ids of the five officials (9 16 21 20 34) and 7001 for the substitutions, both teams, the control object and the 25 action objects. `seeds.log` shows every
  replaced number; a run with fewer than 35 of them is `FAILED`. The kick-off follows after the debugger is attached. Number 35 (since 2026-12-24) is the generator of the scene manager, which the game
  seeds when the program starts, not when the match starts: `sd_main.txt` writes its whole state for seed 7001 (`findings.md`, "Why equal matches part").
- `-Options pk,teams,rain` uses the lines of `lab_menu.txt` that carry these names in brackets: penalty shoot-out after a draw, Club Brugge against Genk, rain. The keys of each run are kept in its folder (`keys_menu.txt`).
  The two menus of the away team are now recognised by their right half, so that they do not depend on the home team. **Prepared on 2026-12-24, not yet run in the game.** The plan for penalties: repeat a number whose match
  ended level with `pk`, which gives a whole shoot-out instead of one penalty by chance. Number 3 does not serve, its match ended 2-0.
- `-Kicks 1500:SHOOT:9:270:0.6` (with `-Seeds`; several with commas) puts one released kick button into the match: frame, LONG_PASS / SHORT_PASS / THROUGH_PASS / SHOOT / CENTERING, player 0 to 21, degrees, power 0 to 1.
  `lab_run.ps1` writes `sd_msgs.txt` from it; breakpoint 2 at 0x1404294C0, which reads the controller messages of the frame, writes the message of controller 0. It works only outside scenes, because breakpoint 2 serves
  the cuts inside them (`sd_wipe.txt` switches it, `$t0` = 1 says that kicks are on), and only for the player who has the ball. `INPUT` lines in `seeds.log` show the kicks that were given. **Run once in the game (`sk3_01`): the
  message was written, the player did not kick.** In a match of two computer teams no cursor stands on a player, and copying one alone is not enough (`findings.md`, section of 2026-12-25). Without `-Kicks` the four breakpoints work as before.
- `-SceneWait 90` keeps the game from starting a scene (goal, free kick, penalty, half time) before 90 frames have passed since it asked for it. Without this the wait is as long as the files take to load, the players
  walk on in that time, and two equal matches part. 0, the default, leaves the game as it is. It holds one status write in the scene object (`sd_ready.txt`, breakpoint 0x141F594ED); when the match clock stands still during
  loading, as before a replay, it lets go after 30 stops, because otherwise the match hangs (seen once, `sw1_01`). `SCENE` lines in `seeds.log` name the frames. `sd_cut.txt` does
  the same for the cuts inside a scene (30 frames), `sd_wipe.txt` for the screen effect before and after it (60 frames), `sd_fade.txt` for the fade before the first cut (20 frames), `sd_last.txt` for the fade at the end of the last
  one (60 frames) and `sd_skip.txt` for a scene that is stopped early (60 frames, never seen). `sd_open.txt` notes the first frame and `sd_ct2.txt` keeps the breakpoints set in new threads. All four breakpoints of the processor are
  in use during the match: 0 changes between the next scene and the end fade ($t13), 1 between loading, first fade and early stop ($t19), 2 stays at the cuts, 3 changes between the two screen effects. The debugger puts the scene breakpoints in when the 25 action objects have their numbers.
- `match_report.py <run> <run>` compares two such recordings. For runs from two starts of the game it leaves out memory addresses, and counts a difference only when it lasts
  longer than five frames, because the recorder can read an object in the middle of its step.
- `-DumpKind 24:1.3,...` saves one memory image just before a player starts that kind of action with the ball higher than that many metres (headers and volleys).
  Height -1 means only during a restart: `25:-1` is a free kick shot, `104:0` a penalty. The run `sp3` (2026-12-24, numbers 6 to 13) waited for these two and got none: neither happened in its
  seven complete matches. A free kick shot was caught later, in `sw3_01` (frame 36,619).
- Match 1 of `sp3` and match 1 of `pen1` were recorded with 0 frames. **Corrected cause** (seen in the running game): the recorder reads 592 bytes per touch record, but the record is
  shorter (416 bytes at most). When it lies at the end of a memory block, the rest cannot be read and the whole frame was dropped. The recorder now stores that rest as zero. The earlier
  explanation, an object that moved, was wrong, and the new search it led to is removed again.
- In `sw2_01` the recorder looked for its five objects while the game was still creating them and found one. It now searches again as long as objects are missing and the match stands at frame 0 (over a minute).
- `lab_match.txt` starts the match and then watches the recorder's log. The match clock stands still in menus, but also in replays (28 seconds at most in the first match). There
  ENTER would open the replay control. So it acts only after 45 seconds without a new frame: half time, highlights, "Rematch".
- A match takes about 20 minutes from start to end, 14 of them play, and 180 MB.
- **Pictures:** `me_lab_shot` runs without a window of its own. A program that opens one takes the keyboard away from the game, and the keys stop after 30 seconds.

## A scripted player (2026-12-27)

The keyboard reaches the player in Free Training, so a scripted player needs neither a controller nor a driver. This answers point 2 of the captures in `slice-b.md`.

- **Keys on the pitch:** arrows = left stick (all or nothing, eight directions), X short pass, W through pass, D long pass (a cross from the wing), A shot (a clearance near his own goal), E sprint, V training menu, Esc leaves it. D or A followed at once by X is
  a kick feint. Q changes the player. The right stick has no key: **skill moves of the right stick cannot be played this way.**
- **Way to the pitch** from the title: Enter, Enter, Enter, nine times down, Enter, down, Enter, home league and team Enter Enter, away league Enter, down, Enter, "Kick Off" Enter, in the training menu up and Enter. X takes the kick-off.
- **Script:** `lab_scene.txt` (runs, turns, sprints, stops, passes, shots) and `lab_feints.txt` (dribbles at three paces, cuts, kick feints), in the grammar of `replay_input.ps1`: wait in milliseconds, then `key <name> 1|0` or `tap <name> <milliseconds>`.
  The task `me_lab_play` runs `lab_play.ps1`, which brings the game to the front and plays one script. Its arguments name the script, the folder and the tag of the last scene; set them before each start.
- **Recording:** `me_record.ps1 -Follow <players>` writes, besides the usual frames, everything that the port needs to start from any frame of these players. Use a new folder for each recording. `player_follow.py live <recording> cursor <output>` cuts it into
  stretches in which one player keeps the cursor and no frame is missing. `player_follow.py compare` then lets the port follow him.
- **Limits:** the recording has the commands the game made of the keys, not the keys; what a player looks at is not in it. Frames that were read while the game changed them end a stretch.
- **Made so far:** `b12s` (12 stretches) and `b12t` (4), together 13,629 frames, about four minutes, in `private-reference/me/lab/`.

## A scripted controller with both sticks (31 December 2026)

The keyboard has no right stick and only eight directions. The debugger can write a whole controller record (buttons, two sticks, 20 bytes) into the game just after it has read the pad (0x140A64B86), so every button and both sticks can be played without a driver or a device.
It changes nothing but this record of the running lab copy.

- **Records:** `src/tools/me/lab_pads.py gestures|duel|mix <file> <seed> [<frames>]`, then `base64` into a `.txt` for `push_probe.sh`. Scripts: `rs_run.ps1` (task `me_lab_pads`), `rs_main.txt`, `rs_pad.txt`, all in `src/tools/vm/lab/`. Record at the same time with
  `me_record.ps1 -Follow 0,1,...,21`; start the recorder about ten seconds before the debugger.
- **On the pitch with opponents:** in the training menu of Free Training "COM players" 11 and the level "Top Player", then kick off with X before the records begin: while they run, keys and pad are not heard. A long table needs a short pass now and then, because a restart waits for the button.
- **One debugger run for each start of the game.** The debugger has to end with its breakpoint cleared and the game running (`bc 0; g`). Ending it from inside a breakpoint (`qd`) or killing it leaves every thread stopped and the debug port taken; `rs_resume.ps1` lets the threads run again,
  but a second debugger cannot attach. Afterwards stop the recorder with `me_record.stop`, then close the lab game.
- **Cuts and comparison:** `live_cuts.py <prefix> <folder>`, `live_stretches.py <library> 12 <folder>/*[0-9].gz`, `live_kicks.py <library> 8 <folder>/*[0-9].gz`.
- **Made so far**, in `private-reference/me/lab/`: `rs1` (72 gestures of the right stick), `du1` and `du4` (duels), `mx1` (everything mixed). `du1` was recorded before the recorder kept every player's orders, so `live_stretches.py` cannot use it.
- **Limits:** the rate is that of the game under the debugger, about real time; frames read while the game changed them end a cut. The records are those of one user with one set of settings.

## Back to the clean state

1. Stop the lab game (only the process from `C:\games\PES2021_lab`).
2. Copy again from the original, which is only read:
   `robocopy C:\games\PES2021\Data C:\games\PES2021_lab\Data /MIR`, the same for `download`, and
   `robocopy C:\games\PES2021 C:\games\PES2021_lab <the 12 program files listed at the top of me_lab\copy.log>`.
3. Delete `C:\Users\peslab\Documents\KONAMI` for a first start, or copy `me_lab\clean_saves` there (the loop does this before every match).

## Removal

Delete `C:\games\PES2021_lab`, `C:\games\me_lab`, the `me_lab_*` tasks, the account `peslab` with its profile, the value `peslab` under
`HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion\Winlogon\SpecialAccounts\UserList`, and the four firewall rules. Before deleting `me_lab`, compare the original with
`live_hashes_before.txt` and `original_data_before.txt`.

## Crash of 24 December

The VM stopped at 13:24 AEDT in the second match of `pn1` and restarted by itself. Windows names the error 0x1A MEMORY_MANAGEMENT with first parameter 0x3F: a page came back from the swap file with a wrong checksum. **The cause is not proved.**

- Checked after it, all clean: online scan of C: (`Repair-Volume -Scan`: no errors found), `PES2021.exe` equal in both game folders, no empty script in `me_lab`. On the server: no message in its log at that time, no disk error counted, the disks report no reallocated or
  pending sectors where they give the values.
- What could matter: the server's memory has no error correction; its kernel had a fault in the graphics driver on 23 December at 18:16, when the VM was stopped for the new definition, and has not been restarted since. A memory test needs a restart of the server, which is the user's decision.
- `pn1_02` is incomplete and must not be used. A run that ends without a line `complete` or `FAILED` means that the machine itself stopped.
