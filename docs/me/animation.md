# Animation data and root motion

Written 2026-12-22. Why it matters: a player's position on the pitch comes from the root motion of the current animation, so without these
formats and the selection rules there is no player movement (largest risk in `docs/me/roadmap.md`). Addresses are PES2021.exe 1.01.00.
Data: `dt13_all.cpk`, `common/anime/`, unpacked for research in `private-reference/me/anime/`.

## Result in short

- **The formats that carry player movement can be read, including root motion. Confirmed** by comparing two independent sources of the game's own data.
- What decides which animation plays is **read for one kind of movement** (going one way while facing another), from the decision's request to the clip
  number. For the other kinds the table rows are known, the conditions only in part. Inverse kinematics is open. Kicks, tackles and goalkeepers use the same tables; their code
  is not read.
- **How fast and how sharply a player runs is known** (2026-12-23, "How fast and how sharply a player runs" below): highest speed, change of speed and steering follow from Speed,
  Acceleration, body size, energy and the angle to the target. Every value of 130 offline frames is equal to the original, bit for bit.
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
| HoldData | 16 | 242 | 99 | 13-20 end + 4, 21-26 start, 27-30 body part + 8 (0x1406B0840); offset z +4, y +8, x +12: from the wrist to the ball. In the port `Hold` |
| JumpData | 4 | 772 | 17 | 13-20 end + 2, 21-28 start |
| CancelData | 12 | 4,819 | 0 | 13-22 frame; root z +4, x +8 |
| RotData | 8 | 4,345 | 0 | 13-23 angle + 878, 32-41 end + 1, 42-51 start + 517 |
| DemoConnectData | 4 | 919 | 85 | 13-21 frame, 22-25 state. In the port `Follow`: another movement may be joined on here in the middle of a stride |
| PersonalizedData | 4 | 71 | 588 (12 bits) | 13 another case (nothing read asks for it), 14 trunk, 15 left arm, 16 right arm. In the port `OwnForm` |
| FootType | 4 | 14,455 | 16 | 13-21 frame, 22-23 type |
| DangerData | 4 | 119 | 79 | 13-18 end + 8, 19-22 start |
| PivotInfo | 8 | 1,895 | 26 | 13-21 end, 22-29 start, 30 right, 32 the ankle keeps the height it has in the clip; 31 unread. In the port `Stand`: the foot is on the ground |
| PivothitInfo | 16 | 1,516 | 523 (12 bits) | 12-18 end + 1, 19-23 start, 24-28 frame in which the place is meant, 29 right, 30 on the toes; place y +4, x +8, z +12. In the port `Pivot` |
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
| Kickinfo, Idletable, Movetable | 151 rows each (16, 20 and 20 bytes), read by one parser (0x1406AA590) into parallel arrays. **Confirmed:** one row per type of kick (1 to 150). Idletable (standing) and Movetable (in a run) say which row of Animetable holds the movements, by the height at which the ball is met; all 3,624 cells equal the original's reader |
| Parametricblendtable | 449 records of 8 bytes: clip number 12 bits + 1,312, group 7 bits, weight as float |

## Game side, as far as read

**The 94 actions of a player** and their classes (`match::anime::action::...`; numbers and names from the type information of the objects that 0x1406D9010 hands out, **confirmed**):
0, 1, 55, 77, 78 standing (ResetIdle); 2 Move; 3 StepMove; 4 Dribble; 5 SlideDribble; 6 DribbleStepMove; 7 Trap; 8 to 10 Kick; 11, 12 Sliding; 13 Tackle; 14 Block; 15 Dive; 16 Stagger; 17 FallDown;
18 Feint; 19, 20 Reaction; 21 Dodge; 22 KickoffKickerLoop; 23 KickoffReceiver; 24 KickoffOther; 25 KickoffKicker; 26 ThrowinLoop; 27 ThrowinNormal; 28 ThrowinLong; 29 SeamlessThrowin; 30 to 39 FreeKick...; 40 to 43 QuickRestart...;
44 to 48 Wall...; 49 to 51 CornerKick...; 52 PostManLoop; 53, 54 PenaltyKick...; 56 to 61 the goalkeeper's Catch, Punch, Deflect, SnapUnder, ScoopOut, Block; 62 to 64 GoalKick...; 65 PuntKick; 66 Throw; 67 SeeOff; 68 DropBall;
69 PickupBall; 70 BodyFeint; 71 PreSaving; 72 Jostle; 73 GoalMove; 74 to 76 Demo...; 79 OutofPlay; 80 to 83 InplayDemo...; 84 to 86 GoalEvent...; 87 Injury; 88 ComeBack; 89 PKDemo; 90 to 92 linesmen and referee; 93 AnimeDataDriven.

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
   but not equal: three players of 178 cm have 0.9885, 0.9961 and 0.9986. Rules about distances and heights take height / 180 itself (action object +15128), see `slice-c.md`, "Two sizes of a player". How it is made is not read (**guess:** leg length).
4. **Running mixes two paces.** A run is a set of six clips (probably from slow to fast); two neighbours have a weight above 0, for example 22 % `run_3_3` and 78 % `run_4_4`. The
   steps are added with these weights. The clips run at different rates so that their strides stay together: both share one phase (time / length), which
   advances per frame by (1/54) / (weighted mean of the two lengths), with the weights of the same frame (**confirmed**: 3,117 recorded steps, median error 4e-7).
5. **A change of clip is a straight crossfade.** Share of the new clip in frame k = k / (length x 54), k = 1 in the first frame. Lengths seen: 4, 5, 6 and 9 thirtieths of
   a second (20, 38, 34 and 2 times). In its first frame the new clip itself adds no step.
   The bodies are mixed **bone by bone**, each bone turning on the shorter arc by that share, and the length counts in seconds, not in whole frames (0.2333 s = 12.6 frames). **Confirmed** (29 December) on
   the change from clip 675 to 672 in slide scene d: both ankles within 2 mm of the original in all 12 frames. Mixing the places of the joints instead, as the port did before, was up to 12 cm off.
   **Speeds in a crossfade.** A new clip brings its own play speed and the old one keeps its own. A rule that sets the play speed (0x1406F4E60, or a slow change to it) sets it for all clips that play at that moment, also for the one that fades
   (0x141AF6E40). **Confirmed** on the starts in ten recorded saves.
   **The clock of a clip** counts in ticks of 1/4800 second and is rounded to whole ones; rules that ask whether a frame of the clip has just been passed compare with the difference of the last two rounded times, not with play speed / rate. **Confirmed**: 175 of
   175 recorded times equal bit by bit.
   **Turns.** A rule turns the player in one of three ways: evenly, in place of the clip's turn (0x141EB34B0 with 5th argument 0); evenly, on top of it (argument 1: getting up, the tackle after the touch); or at once, before the clip's turn of the same
   frame is added (0x141EB56D0 with argument 0).
6. **A change inside a change:** only the two newest clips go on playing. An older clip stays as its last own step, which turns with the player, and all fades go on.
7. **Upper-body clips** (`layer_...`) run beside the others and never move the player.

| Situation | Steps | Median error | 99 % below | Largest |
|---|---|---|---|---|
| no change going on | 695 and 1,248 | below 0.001 mm | 0.07 mm | 0.93 mm once, otherwise 0.08 mm |
| change | 422 | 0.001 mm | 0.04 mm | 0.07 mm |
| change inside a change | 308 | 0.001 mm | 0.03 mm | 0.05 mm |

- 59 different clips, 112 m of walking and running, 465 steps faster than 15 km/h. The one large error is the frame in which a mixed run starts its loop again.
- The length of each change was first fitted (eleven values, best fit) and then read from the game: the same length in all 94 changes, the same errors.
- **Not covered:** 57 steps that began before the first frame or with an unknown clip, and **one goalkeeper** (player 11), whose steps differ by several millimetres,
  probably through the "movement of its own" named above. No kick at a run, no tackle, no fall and no contact between players was in these frames.
- The facing follows the clip's own turn plus the steering described in the next section: median 0.05, at most 5.6 degrees per frame.
- The errors are not zero, so this is not the bit-exact rule. Order of operations and key decoding would have to be read for that.

### How fast and how sharply a player runs (2026-12-23)

The decision hands over a target point, a point to look at and a wanted speed. The classes of that speed are 5, 11, 16 and 28 km/h (0x140A76070). Everything after
it follows fixed rules, recomputed in single precision and compared **bit for bit** with the original over 130 offline frames. **Pace** is a number from 0 to 1 (movement request +296, read back from the
animation object, +436). It chooses the two of the six running clips that are mixed: they stand at pace 0, 0.15, 0.3, 0.5, 0.9 and 1.0 with a straight line between them
(0x141AF5100, 0x141AEE840).

| Step | Rule | Where | Compared, equal |
|---|---|---|---|
| highest pace | 1 - 0.085 x (body factor from 0.9166 to 1.0833, as 0 to 1) - 0.1 x (1 - e^2), e = (Speed - tired - 20) / 79 between 0 and 1. Tired: short-term energy from 20 % down to 0 takes away up to 20 points | 0x1406F99F0, 0x1406EAE00; kept at +14204 | 2,860 of 2,860 |
| wanted pace | wanted speed / body factor, then a table of ten straight pieces: 1.15 m/s is 0.15, 3.06 is 0.295, 5.0 is 0.66, 6.5 is 0.82, 8.3 is 0.96, 9.16 is 1.0 | 0x1406B9E80, table 0x1425DE010 | 7,084 of 7,084 direct calls |
| turning costs pace | above 0.5: the part over 0.5 x (1 - angle to the target / 90 degrees); below 11.25 degrees nothing is lost | 0x1406CBF70 | read |
| away from the ball | highest pace x 0.93, less when tired (total energy from 80 % down to 20 %): down to 0.90 when the flag at team +597 is set, else down to 0.88. Without the flag a player with Defensive Awareness below 65 also goes down to 0.88. Near the ball x 1.0 down to 0.96 | 0x1406CBF70 | 263 of 263 |
| speeding up | below pace 0.6: 1 / (1.4 - 0.15 a^2) per second; from 0.6 on: (highest - 0.6) / (1.9 - 0.15 a^2) per second; a = (Acceleration - 40) / 59 between 0 and 1 | 0x1406EAB00, 0x1406E66D0 | 263 of 263 (all changes) |
| slowing down | 1 / (1.25 - 0.2 a^2) per second; one third per second at low pace in one state | the same | included above |
| steering | at most 180 degrees per second up to pace 0.5, falling in a straight line to 15 at highest pace; nothing below 0.3 degrees; in one starting state 33 falling to 3 | 0x1406BA180, applied at 0x1406E6406 | 262 of 262; new facing 68 of 68 |
| playback speed of starts, stops and turns | 0.95 + 0.15 x (body factor as 1 to 0): small players step faster | 0x1406BA070 | 40 of 40 |
| playback speed of the other steps | 0.95 + 0.1 x a^2 + 0.05 x (body factor as 1 to 0). One marked player uses his Defensive Awareness instead of Acceleration (not seen) | 0x1406E9F90, 0x1406E9F10 | 265 of 265 |

All fresh players were in the image, so the tired branches were tried with forced energy values (five and seven settings, 12 frames each): equal in every case. The mixed run itself plays at speed 1.0.

**Check against the pitch:** pace 0.8613 and body factor 0.9711 give 24.42 km/h, the real player 9 ran 24.4 km/h in 16 frames. Pace 0.9227 and 0.9986 give 28.00, player 14 ran 27.7 to 28.3 within a stride.

What the abilities are worth, from these rules (body factor 1.0, fresh):

| Ability | 40 | 60 | 80 | 90 | 99 |
|---|---|---|---|---|---|
| Speed: top speed in km/h | 25.3 | 26.1 | 27.7 | 28.7 | 29.8 |
| Acceleration: seconds from a walk to top speed (Speed 80) | 2.48 | 2.48 | 2.41 | | 2.28 |

So Speed is worth little below 60 and much above 80, Acceleration works mostly through quicker steps outside the straight run (up to 10 %), and body size hardly changes the top speed.

**The team flag +597 is possession** (**confirmed** by reading 0x1404FE9C0 and 0x140A428D0): it is set for the team of the player who owns the ball; without an owner for the team of the last kicker, for a sixth of a second after the kick; after that
for the team of the nearest player. It was set for one team and not for the other in the frames.

**Two kinds of energy.** 0x140A58550 gives the total energy in percent. 0x140A581C0 gives a second, short-term value relative to it. What lowers and refills them is read and checked: `findings.md`, "energy of the players".

**Ability numbers** +39 Speed, +43 Acceleration and +21 Defensive Awareness: **probable**, from the community list (Aoba, +39, +43, +20 named there) and from the values of defenders and forwards. That the rules read these bytes is **confirmed**.

**Turns in the other states.** A walking or jogging player (state 4 below) turns towards the target with at most 180 degrees per second. In a change of direction (state 5) the player turns by a constant amount per frame:
(remaining angle that the clip does not turn itself, request +92) / (54 x length of the clip, +184). After 70 % of the clip (20 % when it goes on in the same direction) 60 or 90 degrees per second towards the target are added.
**Confirmed** by reading 0x1406C4C10 and 0x1406C6480; the values were seen, not recomputed.

**When a player changes.** 0x1406BA900 branches on the movement state; each of the 24 states has one function that decides whether to go on or which clip comes next. Followed over 130 frames
(2,470 of 2,860 player frames; in the others another part of the engine moved the player: goalkeepers and ball actions), with the clips that ran:

| State | Function | What it is (from its clips) | Seen going to |
|---|---|---|---|
| 1 | 0x1406BF0C0 | standing | 4, 7 |
| 3 | 0x1406C0170 | running straight (`run_2_2`, `run_3_3`, `run_4_4`) | 10, 16 |
| 4 | 0x1406C4C10 | walking or jogging in any direction, looking elsewhere (`walkbackslant_1_1`, `backslant_3_3`) | 1, 5, 15 |
| 5 | 0x1406C6480 | change of direction inside state 4 | 1, 4, 8 |
| 7 | 0x1406BDF10 | from standing into a run (`idle_0_3_run`) | 9, 16 |
| 8 | 0x1406C9E20 | stop (`mid_delayside_2_0`) | 1, 4, 19 |
| 9 | 0x1406BB570 | speeding up in a run (`run_2_4`) | 3 |
| 10 | 0x1406BCD20 | slowing down in a run (`run_4_2`) | 3 |
| 12 | 0x1406C14C0 | sharp turn in a run (`run_2_4_135`) | 3, 16 |
| 15 | 0x1406C7400 | from side or back steps, or standing, into a run | 3, 4, 9 |
| 16 | 0x1406C3470 | from a run into side or back steps (`run_3_3_side`) | 1, 4, 15, 19 |
| 19 | 0x1406C8D80 | side steps to the other side (`side_2_2_side`) | 4, 8 |

The other states did not occur; state 6 is set when a runner stops (0x1406D2590), 12 for sharp turns and 18 for falling in one (0x1406D6780). "Seen" is **confirmed**, the names are **probable**. The conditions differ for each state. For a straight run (state 3) they are read:

- **Stop:** at once when no speed is wanted. Otherwise, when a sharp turn would be due (next point) but the target is nearer than a braking distance: 4.0 m in speed class 3 (28 km/h), 2.5 m in class 2
  (16 km/h; 1.0 m when less than that is wanted), else 0.5 m; down to half of it when the target lies more than 90 degrees to the side. **Confirmed** by reading 0x1406C0170, not tried.
- **Sharp turn instead of steering** (0x1406B70D0): always from about 135 degrees on; around 45 and 90 degrees only when the target is near (at 45 also only when the request asks for it, +84). The limit grows with the class: about 45 degrees 0.3,
  0.5, 1.25, 1.5 m plus up to 1 m; about 90 degrees 0.7, 1.25, 2.0, 3.0 m and more. So a runner far from the target curves, a runner near it turns with a clip. **Confirmed** by reading, not tried.
- **Side or back steps** (state 16, 0x1406D2F60, read on 2026-12-24): only when the request asks the player to look elsewhere (+56 = 1). What counts is the angle between the way they run and the way they shall look: up to 50.6 degrees
  they keep running; up to 123.75 degrees (135 when they hardly change direction, less than 33.75) they go into side steps, rows 1494 to 1501, one row for each side; beyond that into back steps, row 1506, or 1503 when little time is left.
  The wanted speed is limited to 5 to 28 km/h. **Confirmed** by reading, not tried.

**Which clip a sharp turn takes** (0x1406D6780, read on 2026-12-24; the clips of these rows do occur in the recordings, the conditions were not tried):

| Speed class now | Usual turn | With acceleration to a sprint | Turning the long way round, towards the ball | With less than 20 energy, 180 degrees |
|---|---|---|---|---|
| 0, 1 | 1459 `run_2_2_*` | 1465 `run_2_4_*`, in a hurry 1468 `run_2_4_*_hurry` | 1461, 1467 `run_2_2_f225`, `run_2_4_f270` | 1462 `run_2_2_180_tired` |
| 2 | 1470 `run_3_3_*`, relaxed styles 1473 | 1475 `run_2_4_*`, in a hurry 1468 | 1472, 1467 | 1474 `run_3_3_180_tired` |
| 3 | 1478 `run_4_4_*` | the same | 1472, 1484 `run_4_2_f225` | not found |

- The column is the direction (45, 90, 135, 180 degrees). When the target is within 3 m, some rows turn by 45 degrees more than asked.
- **In a hurry** (0x1406BA7D0): in play, for about 40 frames of 60 per second after another player's touch of certain kinds (**probable**: rebounds and deflections).

**Players can slip and fall in a sharp turn** (same function; **confirmed** by reading and by the names of the clips). It concerns turns of more than 67.5 degrees by outfield players in speed class 2 (when they want to sprint) and class 3:

| | Dry | Wet |
|---|---|---|
| chance of a hasty turn, class 2 | 3 s % | 15 s + 2 % (5 % beyond 90 degrees) |
| chance of a hasty turn, class 3 | 20 s + 2 % (5 % beyond 90 degrees) | 30 s + 5 % (10 % beyond 90 degrees) |
| fall (`run_3_3_*_slipdown`, state 18), class 2 and 3 | 0 % | 1 % and 2 % |

- A hasty turn is clean with a chance equal to live ability 41 (minus 10 in class 3, minus 20 on a wet pitch); otherwise the player slips or staggers (`run_3_3_090_hurry_slip`, `run_3_3_135_hurry_stagger`). That ability 41 is balance is a **guess**.
- s, 0 to 1, is the pressure of the moment: 1 for a defender who has just been wrong-footed, otherwise up to 0.7 in the first moments after a touch by somebody else.
- **A defender can be wrong-footed.** The ball carrier is an opponent within 5 m and has just changed direction (last touch less than 20 frames ago): then the defender falls with a chance of 0 to 15 % on a dry pitch and 5 to 60 % on a wet one,
  more in a sprint, beyond 78.75 degrees and for one kind of action of the carrier. A second case (an opponent close by who runs one of five certain clips) has 25 % and 95 %.
- "Wet" is byte +18 of the match environment being 1 or 2 together with a second flag. That these mean rain and snow is **probable**: the follow-up 0x1406CBA60 picks other sounds with the flag set.
- In nine recorded matches in fine weather there are 59 clean hasty turns, 5 slips and 1 fall (`x_slips.py`).
- All these chances come from channel 2 of the player's own generator, so a repeated match repeats its slips.

**Length of a change of clip.** The game gives it when it starts the clip (0x1406F0F70). With these values, no longer fitted, the comparison of "From clips to the pitch" gives the same result for all 94 changes.

**What it means:** for a player moving without the ball the way from the decision to the pitch is known: target point, look point and wanted speed give pace, steering and state; the state
gives the clip; clips and pace give the position. Pace, steering and position are checked against the original, the choice of the clip is read for part of the states.

**Open:**

- the conditions of the other states, and which row each of them takes;
- how contact with the ball and other players, and inverse kinematics, move the root; one goalkeeper's own movement;
- who reads `Freemove` and `Freemoveoption`. No reader was found next to a call of the table accessor 0x1406ABBA0. `Slidedribble` has
  six readers through 0x1406ABDA0.

### What turns the trunk (2026-12-27)

The clips alone do not give the direction of a player's trunk. Two layers of the engine turn it further, after the clips are mixed (**confirmed** by reading, and by recomputing every frame of the runs below):

- **Lean** (layer `HumanSlantIk`, +184 of the layers' object): the belly is tilted sideways by the lean of a runner (0x1406CBC10), in front of its own rotation. A second angle does the same with the pelvis, and with it everything above and the legs; the outer leg follows only 81 percent of it, the hips go down by up to 13 cm (at 45 degrees), and the ankle of that leg stays 10 cm above the ground (0x141B29550; the numbers are the same in all 22 live layers, 31 December).
- **Look** (layer `HumanLookAtIk` for the waist, +192; 0x141B2AE20): the angle from the belly to the thing he looks at is limited to 112.5 degrees on either side of the hips. Each frame closes a part of what is left: (left / 90 degrees) squared, between
  0.5 and 1, times a tenth, and never more than 3 degrees. Three tenths of the angle reached turn the belly, a quarter each the chest and the pelvis, and minus four tenths both collars, so that the arms stay behind (read from the live layers, 28 December). The layer fades in and out within 0.1 s.
  Two more layers of the same class turn only the neck (+200) and only the head (+208). The port has the shares of belly, chest, collars and pelvis; the pelvis turns while both ankles stay (`anim::turn_pelvis`).
- **Second clip over the upper body** (arms that reach for an opponent, gestures): which parts it moves is a mask of the rig file `body_skel.frig` (15 parts; number of parts at +12, way to the masks at +28). `UBody` has 0.3 for the belly and 1 from the chest to the hands;
  `UBodyLArm` and `UBodyRArm` are its versions for one arm. It is laid on before lean and look.
- **Running form** (layer `AnimModifyPlugin`): whole degrees in front of the clip's own rotations, by the player's form of running and by his speed; see `slice-c.md`, "Running form". The bend itself is ported (`anim::bent`, 0x141B17960) for hips, belly, chest and
  both arms, because saves use it; each angle turns its part about an axis at rest, after the clip's rotation: hips, belly and chest about x, upper arm and elbow about the vertical, the lift of the arm about the axis across its bone. An elbow never opens
  beyond the straight arm, and the legs do not follow leaning hips. The choice of the angles for running: `next_form` (`running_form.h`).
- The action object keeps the direction of the trunk (+40) one frame late.
- **When he looks:** while moving (0x1406F0C20) and while dribbling (0x1407C1AD0) under conditions on pace, step and clip; not in a trap (0x14079C130), a kick (0x140726C80), a feint (0x1407E06D0) or a dodge (0x14073DD10).
- **What he looks at** is a decision: 22 kinds, 0x1409F4D40 and 0x140A01BE0. What his steps keep in view is another one (0x140515610). Both belong to slice D; until then the port gives the ball for both.

This was the "slow twist" of up to 18 degrees that slice B first listed without a cause. It matters for the match: rules for turns with the ball and for skill moves read the direction of the trunk. Recomputed over chained frames of three moments, the
direction of the trunk is off by 0.035 degrees in the middle case, by less than 0.6 in nine of ten frames, by less than 2.2 in 99 of 100 and at most by 3.7 (crossfades of three clips).

### Layers and fades (2026-12-31)

How a clip that moves only a part of the body (the arms that carry a ball) lies over the others, and how one clip passes into the next. Confirmed: read, and measured bone by bone in the running original during a punt, a throw and a drop.

- **Order.** The layer is laid over each clip that still goes on, before these are mixed: `mix(mix(left stack, layered(older), its share), layered(newest), its share)`. Poses that were left behind stay as they were.
- **Left stack.** Up to ten poses of clips that no longer run, each frozen at the frame in which it was left (0x141B11EE0, 0x141B119C0). A layer that starts during a crossfade freezes the older clip and lets that clip fade in over it again, with the fade of the newest one.
- **Share of a layer.** 0.01 in its first frame, then the time over the fade; at its end from at most 0.99 down over that fade (0x141B11280).
- **Fades are kept for each of 15 parts of the rig,** not for the body as a whole (0x1423B56A0, 0x1423A0740, 0x141B11DF0): 0 to 2 root and hips, 3 to 6 legs and feet, 7 belly, 8 chest, 9 neck, 10 head, 11 left arm, 12 left hand, 13 right arm, 14 right hand. When a new clip starts,
  the parts that a running layer covers wholly go on with their older fade, and the older clip stays alive until every part has done.
- **Masks** (`body_skel.frig`, by the number in 0x1406F0AA0): 0 `LRArm`, 1 `LArm`, 2 `RArm`, 4 `UBody`, 5 `UBodyLArm`, 6 `UBodyRArm`; 3 is not known.
- **Steps on the pitch** are taken from bone 0 of the mixed pose (0x141AFD400), and the facing is read back from it (0x141EB6080).
- `shortcut:` the port keeps one fade for all covered parts together. The original keeps fifteen; two kinds of arm clips within one fade would show the difference.
- Not ported: the modifiers after the mixing for neck and head (0x141B16140).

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
