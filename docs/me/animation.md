# Animation data and root motion

Written 2026-12-22. Why it matters: a player's position on the pitch comes from the root motion of the current animation, so without these
formats and the selection rules there is no player movement (largest risk in `docs/me/roadmap.md`). Addresses are PES2021.exe 1.01.00.
Data: `dt13_all.cpk`, `common/anime/`, unpacked for research in `private-reference/me/anime/`.

## Result in short

- **The formats that carry player movement can be read, including root motion. Confirmed** by comparing two independent sources of the game's own data.
- What decides which animation plays is **read for one kind of movement** (going one way while facing another), from the decision's request to the clip
  number. For the other kinds the table rows are known, not the conditions. The moment of change and inverse kinematics are open. Kicks, tackles and goalkeepers use the same tables; their code
  is not read.
- **From the running clips to the position the rule is known** (2026-12-23, "From clips to the pitch" below): 2,673 steps of 21 players, computed from the clip files alone, agree with
  the original engine within 0.08 mm, except one step with 0.9 mm.
- Nothing of this is ported. No file reader has been added to `src/`.

## Prior work that was reused

- `pes-gani-master` (community, MIT licence): reader for the `.mtar` archives and the `gani` clips. Used as it is.
- `docs/gameplay-discovery-2026-11-21.md`, rows 5 to 7 and 13: which files exist.
- One correction to the community tool: root translation is stored in units of **1/128 metre**, not 0.01 metre.

## Clips

- 4,389 body clips in ten archives (`FoxAnim/Body/body_anime_file0..9.mtar`), 439 in each and 438 in the last.
- **Clip number** = 439 x archive number + position inside the archive ordered by data address. This is the number used by all tables.
  Found from the motion alone: 1,439 of 1,440 clips that fit one record only. **Confirmed.**
- The archive's own key is a hash of the clip name (StrCode32). The executable holds a name for every clip number (pointer table 0x14351E590, 4,389
  entries). **All 4,389 names give the key stored in the archive at that clip number**, so the numbering rule holds for every clip, not only for those
  with a unique motion. The 4,105 names from `Mbinfo/json/anim_infos.json` are the same.

**Root motion check.** The table `Animation.bin` says where the root is at two frames of each clip (frame 1 and the frame where blending out
starts). The clip's own motion, interpolated linearly between its keys, gives:

| | clips | within 0.5 cm | within 2 cm | median difference |
|---|---|---|---|---|
| blend-out frame | 4,344 | 4,311 | 4,336 | 0.09 cm |
| frame 1 | 4,344 | 4,335 | not counted | under 0.05 cm |

Eight clips are further off than 2 cm: four goalkeeper clips, three feints without root motion, one trap. Not explained.

## Motion information (`Mbinfo/bin`)

Loader 0x1406B20E0, one unpacker per table (0x1406AEF60 selects it). The records stay packed in memory. For each clip there is a block of 912 bytes with 22
counters and pointers to its records; 0x1406AE810 gives the pointers, 0x1406B0ED0 the whole object (954 call sites). Table order and limits per clip:
0x14344DC40 (paths), 0x1425DC370 (1, 5, 6, 3, 2, 5, 3, 4, 2, 20, 1, 10, 1, 1, 1, 1, 3, 10, 1, 1, 10, 20).

The first bits of a record hold the clip number minus a base. Mask, base and record size are read from the unpackers (**confirmed**). Field places were
found by comparing records with the named values in `anim_infos.json`: **confirmed** for hit frame and root position (second check below),
**probable** for the others.

| Table | Bytes | Records | Clip base | Fields: first word by bits, then floats by offset |
|---|---|---|---|---|
| Animation | 36 | 4,345 | 0 | 13-22 last frame, 29-30 emotional value, 31 has derivations, 42-51 blend-out frame; root at blend-out z +8, x +12; root at frame 1 x +20, z +24; cancel speed +28; end move angle +32 |
| HitData | 108 | 2,925 | 17 | 13-20 **hit frame**, 21-26 IK end, 27-31 bone + 1, 32-36 IK start; IK target z +12, x +16, y +20; joint z +24, x +28, y +32; **ball z +36, y +40, x +44**; **root x +48, z +56**; root step x +60, z +64; body angle +68; offset z +84, x +88, y +92; root at IK end x +100, z +104; IK margins +8, +52, +72, +76, +80, +96 |
| SubHitData | 32 | 44 | 97 | 11-14 hit frame + 1; ball y +4, z +12, x +20; root x +8, z +16; root step z +24, x +28 |
| HoldData | 16 | 242 | 99 | 13-20 end + 4, 21-26 start, bone above (place not settled); offset z +4, y +8, x +12 |
| JumpData | 4 | 772 | 17 | 13-20 end + 2, 21-28 start |
| CancelData | 12 | 4,819 | 0 | 13-22 frame; root z +4, x +8 |
| RotData | 8 | 4,345 | 0 | 13-23 angle + 878, 32-41 end + 1, 42-51 start + 517 |
| DemoConnectData | 4 | 919 | 85 | 13-21 frame, 22-25 state |
| PersonalizedData | 4 | 71 | 588 (12 bits) | 13 body parts |
| FootType | 4 | 14,455 | 16 | 13-21 frame, 22-23 type |
| DangerData | 4 | 119 | 79 | 13-18 end + 8, 19-22 start |
| PivotInfo | 8 | 1,895 | 26 | 13-21 end, 22-29 start, 30 left or right, 31 end state, 32 start state |
| PivothitInfo | 16 | 1,516 | 523 (12 bits) | 12-17 end + 1, start above (place not settled), 24-28 start state, 29 left or right, 30 end state; position y +4, x +8, z +12 |
| BallData | 20 | 4,345 | 0 | ball angle limits: level min +4, height max +8, level max +12, height min +16 |
| JointPosInfo | 16 | 748 | 190 (11 bits) | 11-17 frame, 18-21 joint + 3; position y +4, x +8, z +12 |
| CameraPickupInfo | 4 | 245 | 238 | 13-21 end, 24-28 start (offsets not settled) |
| NoballMotionInfo, NoballFrameInfo, NoballFootprintInfo | 40, 32, 32 | 1,036, 10,360, 4,806 | 17 | not in the JSON file, not decoded |

Positions are in centimetres, frames as counted in the clips.

**Second check, without the JSON file.** At its hit frame, a clip's own motion must pass through the root position stored in the hit record. It does for
2,484 of 2,733 hits in clips that move (within 0.6 cm), always at exactly the stored frame. The rest are not explained.

**What the hit record means for play:** each ball action states the frame of contact, the ball's position relative to the player at that frame and
the body part. A touch in PES is a fixed point in an animation, corrected by inverse kinematics inside the given margins. **Probable**
(the data says so; the code that applies it is not read).

`anim_infos.json` is a slightly older export: for about 3 % of the clips its values differ from the binary table, and there the clip's
motion agrees with the binary table. The game's code refers only to the binary files. Use the JSON file for names, not for values.

## Selection tables (`AnimeTable/bin`)

Loader 0x1406ABE40, with one parser class per table (`match::anime::ParsedJson...`). Layouts are read from the parsers (**confirmed**); the meaning of
rows and most fields is open.

| Table | Layout |
|---|---|
| Animetable | 3,045 rows of 18 cells, 4 bytes each: bits 0-12 clip number + 1 (0 = none), bit 13 **mirrored** (**confirmed**: 0x1406B50A0 negates the sideways offset when it is set). 14,662 cells are filled, 4,801 of them mirrored, with 3,393 different clips |
| Freemove | 3,874 records of 12 bytes: value A 23 bits, flag at bit 23; value B 23 bits + 200; clip number 12 bits + 34 |
| Freemoveoption | 105 records of 8 bytes: key 26 bits + 590,001, flag at bit 26; clip number 12 bits + 31 |
| Slidedribble | 24,899 records of 28 bytes: decimal-coded key in 20 bits, clip number 12 bits + 525, angle as (15 bits - 9,050) / 100, small fields, four floats |
| Kickinfo, Idletable, Movetable | 151 rows each (16, 20 and 20 bytes), read by one parser (0x1406AA590) into parallel arrays; **guess:** one row per kicking or movement style |
| Parametricblendtable | 449 records of 8 bytes: clip number 12 bits + 1,312, group 7 bits, weight as float |

## Game side, as far as read

**Choosing a clip.** Read in the pseudocode; not run and not seen in a match.

1. The code supplies a row and a column of `Animetable`. 0x1406ABB30 returns the clip number, 0x1406ABD60 the mirror flag, 0x1406ABDD0 whether the cell is filled.
   About 200 functions use the table. The row is not searched for: it is a number that the code of the action knows or computes. One cell is
   replaced in code: row 1989, column 2 gives clip 2484 without mirroring. **Confirmed.**
2. For movement (one branch of 0x1406CAB20) the row comes from a fixed table in the executable: `0x1425DD9B0[8 x speed class + style]`. The speed
   class is 0, 1 or 2, with target speeds of 5, 11 and 16 km/h. In that branch the limits are 5 and 11 km/h of current speed. Style 1 in class 0
   (row 1326) becomes row 1328. **Confirmed.**
3. The column is a direction: 0x1425DD988 gives columns 9, 11, 13, 15, 17 for 0, 45, 90, 135, 180 degrees to one side and 8, 6, 4, 2, 0 to the other.
   **Confirmed** for these rows. The columns of the other side hold the same clips mirrored.
4. The clip names agree with this reading. Row 1325 (class 0) holds `mid_delay_1_1`, `mid_delayslant_1_1`, `mid_delayside_1_1`, `mid_delaybackslant_1_1`,
   `mid_delayback_1_1`. Row 1337 (class 1) has the same names with `2_2` and row 1345 (class 2) with `3_3`. Row 1331 holds the goalkeeper's `gkmovelow` clips.
5. Other actions use the columns differently: over the whole table only 2,155 of 5,812 opposite pairs are the same clip mirrored. The meaning
   of the columns must be read for each action.
6. **From the decision to the row.** The player's decision hands over an action request. 0x1406B7560 turns it into a movement request: style = request +88 (8
   becomes 2), pace = request +92, destination and point to look at from +32 and +20, directions computed with the game's rough arctangent. 0x1406B8340 calls
   it, then 0x1406BA900 once per step, which branches on the present movement state and reaches 0x1406CAB20. Fields of the movement request, **probable**
   from their use: style +0, direction +4, distance to the destination +68, target speed +116, style of the running clip +120, speed class +124, direction
   index +128, blending time +184, next clip +192, mirrored +196. It is kept between frames in the player's animation object at +10096.

So one chain is read from the decision to the clip: action request, movement request, row and column, clip. It covers **one kind of movement**, going one way
while facing another. The other kinds follow the same pattern: fixed row numbers in the code and the same direction table for the column. Their rows are
read, the conditions that choose between the rows are not:

| Kind | Function | Rows (examples) | Clips in columns 9, 11, 13, 15, 17 |
|---|---|---|---|
| start from standing | 0x1406CE820 | 1361-1397 | `idle_0_3_run_000_v3`, `_045`, `_090...`, `_135...`, `_180...` |
| change of direction while running | 0x1406D6780 | 1459-1493 | `run_2_4_000`, `run_2_4_045`, `run_2_4_090`, `run_2_4_135`, `run_2_4_180` |
| from running to sideways or backwards | 0x1406D2F60 | 1498-1506 | `run_2_2_back`, `run_2_2_back_045`, ..., `run_2_2_back_180_relax` |
| from backwards to running | 0x1406D38D0 | 1576-1592 | `back_2_4_run_hurry`, ..., `back_2_4_run_180_hurry` |
| standing | 0x1406B93A0 | 1436-1458, 1595-1638 | column 9 only: `stand_a`, `mid_jocky_standby`, `kickoff_loop_jump`, `gkmovemid_pk...` |

- The two digits in a name go from one pace to the next (`run_2_4`: pace 2 to pace 4). **Probable**, from the names.
- **Standing clips are drawn at random** (0x1406E6BF0: channel 2 of the generator in the action object, +13008), one of 2, 4 or 12. So animation uses random
  numbers. **Confirmed** by reading. *2026-12-23: this generator starts from the clock, a little later for each player.* Whether the choice of a standing clip can change a player's position is not known.

What each style means in play
(for example "delay" or "jockey") follows from the clip names only and is a **guess** until a recording shows it.

**Starting a clip.** 0x1406F0F70 (121 callers) starts one. Its debug text names the arguments: `SetMotion %s(m:%d), startTime, playbackSpeed, duration,
transitionType`. The movement branch starts its clip through the player's animation object instead, with the value 0.1333 in the place of a duration
(**probable**: blending time, 4 frames at 30 per second).

**Time.** Frames in the tables count at 30 per second. The game converts them with `2 x frame / playback speed x rate / 60 + 0.5`, cut to a whole number, with
the rate from 0x14351AE54 (0x1406AF620, 0x1406AF8E0). A replay must use the same rate, or contact frames move. **Confirmed.** The value of the rate in
a match is **54.0** (VM session 1, every frame of three matches). The recorder stores it in every frame. The running clips
are **not** in the recordings of session 1: the recorder read them at a wrong address (corrected). Whole frames computed offline contain them.

**Running clips.** `match::AnimePlayer` (vtable 0x1425E3508) lies in the player's action object (vtable 0x1425E34D8, pointer at player +2008; offsets here count from
the start of that object). It is updated once per frame by 0x141EB4650, called from the
player's update 0x1409F1BB0. The function advances the animation object (+2568), then writes the list of running clips anew. There are up to ten entries of
20 bytes from +852, their count is at +1056:

| Offset in the entry | Content |
|---|---|
| +0 | clip number (**confirmed**) |
| +4 | one byte, 1 = mirrored (**confirmed** by the positions below) |
| +8 | time in seconds (**confirmed**) |
| +12 | time since the frame before (**confirmed**); a clip that was not in the list before gets the frame time +1052 |
| +16 | playback speed (**confirmed:** time step = frame time x this value; an earlier note called it a weight) |

The values come from the animation object of the engine below the game (Fox Engine). It counts time in units of 1/300 second (0x141AF3100) and
keeps 48 bytes for each running clip with the playback speed at +20 (0x141AF3330); its root offset is a separate vector (0x141AF3CA0, 0x141AF7880). The
mixing itself (0x141AEF890 and below) is not read; its result is known, see below.

The clip asked for is at +2784 (16 bits), the frames since its start at +2786 (16 bits, **probable**). The elapsed frame is `rate x time + 0.5`, cut to a whole number (0x1406E68C0). **Confirmed.** At the end the update moves the
second value of the root offset towards zero, by at most 10 km/h for one frame (10000 / (rate x 3600) metres), unless a movement of its own is active.
**Confirmed** as arithmetic; that this value is the sideways offset is **probable**.

**Stature.** Offsets from the motion tables are multiplied by 0.01 (centimetres to metres) and by a factor for each player, kept between 0.9166 and
1.0833 (0x1406E72A0, 0x1406E7830). The factor is the first value of the player's parameter block divided by 180 (0x1406EB210). **Confirmed.** That
this value is the body height is **confirmed** by the match image: 22 whole numbers from 175 to 196. The limits then are 165 and 195 cm. A tall player would cover up to 8 % more ground with the same clip.
The running position uses another factor, see below.

**Position.** The player's late update (0x1409F1640) reads the root position of the running animation through 0x141EB5170 and 0x141AF3CA0 (animation object at
player +2568) and writes a corrected position back through 0x141EB5B30. **Confirmed** by reading.

### From clips to the pitch (2026-12-23)

Method: 130 frames computed offline by the original code (6360 to 6489 of match A). For every player and frame the running clips, their times and weights
were written down. Then the step was computed again from the clip files only and compared with the player's real step. Rules, all **confirmed** by that comparison (class V3):

1. **Step of one clip** = root position at its present time minus the root position at its time one frame before, in the clip's own axes. The sideways part is negated when
   mirrored. Clip frame = 30 x time, counted from 0; between two keys the root moves in a straight line. At the end of a loop the rest and the beginning are added.
2. **Direction:** the step is turned by the player's facing before the frame minus the clip's own turn (yaw of its root rotation) at that time.
3. **Size:** the step is multiplied by the player's body factor at player +1684, kept between 0.9167 and 1.0833 (copies at action object +2560 and +13564). It is near height / 180
   but not equal: three players of 178 cm have 0.9885, 0.9961 and 0.9986. How it is made is not read (**guess:** leg length).
4. **Running mixes two paces.** A run is a set of six clips (probably from slow to fast); two neighbours have a weight above 0, for example 22 % `run_3_3` and 78 % `run_4_4`. The
   steps are added with these weights. The clips run at different rates so that their strides stay together, so their time step is not frame time x speed.
5. **A change of clip is a straight crossfade.** Share of the new clip in frame k = k / (length x 54), k = 1 in the first frame. Lengths seen: 4, 5, 6 and 9 thirtieths of
   a second (20, 38, 34 and 2 times). In its first frame the new clip itself adds no step.
6. **A change inside a change:** only the two newest clips go on playing. An older clip stays as its last own step, which turns with the player, and all fades go on.
7. **Upper-body clips** (`layer_...`) run beside the others and never move the player.

| Situation | Steps | Median error | 99 % below | Largest |
|---|---|---|---|---|
| no change going on | 695 and 1,248 | below 0.001 mm | 0.07 mm | 0.93 mm once, otherwise 0.08 mm |
| change | 422 | 0.001 mm | 0.04 mm | 0.07 mm |
| change inside a change | 308 | 0.001 mm | 0.03 mm | 0.05 mm |

- 59 different clips, 112 m of walking and running, 465 steps faster than 15 km/h. The one large error is the frame in which a mixed run starts its loop again.
- **Fitted, not read:** the length of each change was chosen from eleven values as the one that fits best. Most changes have 7 to 10 frames to decide it.
  The blending time in the movement request (+184) is where it probably comes from.
- **Not covered:** 57 steps that began before the first frame or with an unknown clip, and **one goalkeeper** (player 11), whose steps differ by several millimetres,
  probably through the "movement of its own" named above. No kick at a run, no tackle, no fall and no contact between players was in these frames.
- **The facing itself is not explained.** It follows the clip's turn plus a turn chosen by the decision code: median 0.05, at most 5.6 degrees per frame.
- The errors are not zero, so this is not the bit-exact rule. Order of operations and key decoding would have to be read for that.

**What it means:** given the clips, their start, their speed and the facing, the way over the pitch follows from data files. What remains for player movement is choice:
which clip, when, how fast and how much turning.

**Open:**

- the moment of change: 0x1406BA900 branches on the present movement state (one case read in part);
- which pace weights and which playback speed the game chooses for a run, and the turn per frame;
- how contact with the ball and other players, and inverse kinematics, move the root;
- who reads `Freemove`, `Freemoveoption` and the three 151-row tables. No reader was found next to a call of the table accessor 0x1406ABBA0. `Slidedribble` has
  six readers through 0x1406ABDA0.

## What this changes in the plan

The formats are no longer the risk, the way from a request to a clip is regular, and the way from clips to positions is known. The remaining risk is the decision code
before it. It can be read now, without the VM, and a match image (F2) lets the oracle run them. The roadmap therefore gets a step A1 before M3.

### Cross-platform coverage

The PS4 reference named the loader of the motion tables (PS4 0x6A1790, paths through a pointer table at 0x4825E80) and of the selection
tables (0x739600, 0x6AB2D0). The Windows pair 0x1406B20E0 came from its candidate list and was confirmed by reading. Layouts come from
Windows only. No difference between the platforms was searched for.

### Tools (private, `private-reference/me/tools/`)

`animtables.py` (field places), `rootbin.py` (clip numbers and root motion), `hitroot.py` (hit record against motion), `rootmotion.py` (first version,
against the JSON file), `rowsites.py` and `tableuse.py` (who uses the selection tables and how). In `session1/experiments/`: `x_weights.py` (writes down the running clips of offline frames), `x_nested.py`
(computes the steps from the clip files and compares). Names of all clips and of every row of `Animetable`:
`private-reference/me/anime/clipnames_exe.json` and `animetable_names.tsv`.
