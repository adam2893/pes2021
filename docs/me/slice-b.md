# Slice B: player movement and ball control (M3 in part, M4)

Investigation of 2026-12-25 and plan. Track C. Base: decisions 37 to 44 in `README.md`. Goal: one player who walks, runs, turns, dribbles, traps and kicks on command, in portable code, together with the ball and the kicks of slice A.
Status: **finished on 2026-12-27, waiting for the user's acceptance** (approved on 2026-12-25, decisions 45 to 55 in `README.md`; report: `slice-b-report.md`). Words of confidence: confirmed (read and seen or run), probable, guess. Functions one by one: `slice-b-functions.tsv`.

## How a steered player gets through a frame

Read in the machine code and seen in traces of offline frames (**confirmed** unless marked).

| Step | Function | What it does | Belongs to |
|---|---|---|---|
| 1 | 19 classes `match::pad::ThinkUnit*` | buttons and sticks become one message: type, direction in degrees, strength in 127ths, extras | B, commands |
| 2 | 0x1404294C0, 0x140927600 | the message reaches the player on whom the controller's cursor stands | B, commands |
| 3 | 0x140929A00 | what the computer would do with this player; runs for steered players too | D. For a steered player B takes only the actions below |
| 4 | 0x14092A340, 0x14092C9F0 | the message type chooses the action (table 0x1426468F0) and overrides step 3; classes `match::player::Action*` fill the **action request** | B, actions |
| 5 | 0x1409F4DB0, 0x1409307C0 | direction and strength go into the request, some requests are refused or delayed | B, commands |
| 6 | 0x1409F4D40 | where the player looks | B, clip to pitch |
| 7 | 0x1406E5FC0 | the request goes to the present state (`match::anime::action::*`: move, step move, dribble, trap, feint and others), which picks the clip | B, movement and ball control |
| 8 | 0x1406B8340, 0x1406BA900 | movement states: 24 of them, one function each | B, movement |
| 9 | 0x141AF52B0, 0x141AF61C0, 0x141EB4650 (with 0x141AEF890) | the animation engine starts, runs and mixes the clips | B, own version (see "Exact or behavioural") |
| 10 | 0x1409F1640 | the new position from the root of the clips; the touch of the ball | B; the touch itself is slice A |

**The border.** Everything behind the action request (steps 7 to 10) is the same for a steered player and for a computer player. So the action request is the seam: slice B replaces what lies behind it for all outfield players, and slice D later only has to
produce requests. The swap test uses the same seam.

**Messages of movement** (**confirmed**: read; dribbling and passing also run offline, see below): without the ball 0x34, with button 11 0x35, with button 9 0x37; with the ball 0x46, with button 11 0x47, and 0x4A when only the second
stick is moved (corrected 1 January; bit 25 of its second word tells that the stick has just been pushed). With button 9 and the ball the message stays 0x46 and only bit 24 of its second word is set (corrected 29 December): two runs of the original over 120 frames with and without that bit, stick held, with two sharp turns, are equal in place, speed, facing, action and movement. Who reads the bit is not known. That button 11 is the sprint and button 9 the slow pace is **probable**: offline the same player reaches 17 km/h with the ball after 60 frames of 0x47 and 13 km/h after 60 frames of 0x46 (that run held a skill command for another player in frames 39 to 42, which the game drops). All movement messages pack the direction in bits 0 to 8 and the strength in bits 9 to 15 of the word at byte 4. Skill moves are message 0x5C: direction (bytes 4, 5), strength (8), number of the skill 0 to 43 (9), side (bit 0 of byte 10), and the number of the player it is meant for (bits 1 to 7 of byte 10): 0x140927600 drops a skill command for anybody but the steered player, and kicks have the same check (**confirmed**: read and run). Which stick movement gives which skill
is looked up in a list of entries of 292 bytes (**confirmed**); that the list comes from a data file is **probable**.

## Size

Static call graph from the entry functions; slice A, goalkeepers, the computer's own choice and the animation engine cut off. This is an upper limit: it holds every state that could be reached from these functions.

| Part | Functions | Instructions | Ran: functions | Ran: instructions |
|---|---|---|---|---|
| B1 game data | 435 | 17,654 | 16 | 86 |
| B3 movement, 24 states | 339 | 40,190 | 219 | 12,208 |
| B2 clip to pitch, corrections, look | 444 | 39,319 | 240 | 13,712 |
| B5 dribbling | 239 | 48,505 | 37 | 1,978 |
| B7 trapping | 334 | 32,225 | 55 | 2,204 |
| B8 skill moves | 68 | 14,795 | 2 | 4 |
| B4 commands | 267 | 21,132 | 82 | 4,140 |
| B5, B8 actions: move, dribble, skill move | 64 | 7,004 | 8 | 191 |
| B7 action: receive the ball | 131 | 18,079 | 53 | 4,780 |
| B6 actions: shot, short and long pass | 113 | 20,307 | 24 | 2,601 |
| **all** | 2,434 | 259,210 | 736 | 41,904 |

Each function is counted once, in the first part that needs it.

- "Ran" counts what was executed for outfield players in six match images and two steered scenes, mostly in their first frame. It is a low lower limit: no trap and no skill move happened, and the tool missed code in later frames (repaired since, not repeated).
- **Slice A for comparison:** 53,276 instructions identified, 47,286 ported.
- The earlier figure of 60,798 for slice B counted the entry functions only.
- **Correction for B6 (2026-12-26):** the table counts the kick's actions but not the rules that choose and play the clip of a kick: another 133 functions with 31,621 instructions (class `match::anime::action::Kick`). Five commanded kicks traced in the
  emulator (short pass, long pass and shot from standing, pass and shot out of a run) ran 107 functions and 16,247 instructions: 12,142 of the clip rules and 4,105 of the request. The estimate of 3 to 4 hours for B6 was therefore too low; expect 8 to 11.
  **What B6 takes** (as planned; what came of it is under Progress): the request of a steered player, the picture of the situation, the test whether a clip fits, the choice of clip, row and column for balls on the ground, run-up, pull to the ball, steps, contact and end. **What it reports as missing:**
  kicks at balls in the air (0x1408272A0, 0x14082D2D0), an opponent in the way (0x14082C5D0, slice C), the rescue on the goal line (0x140831EA0), and the requests the computer and set pieces make (slice D).
  **State (2026-12-26):** what a player sees before he kicks (`kick_situation.h`, 0x140833CD0) is ported: 200 made-up situations on a recorded match image gave 200 equal results, random numbers included. The way
  round the opponents (0x1406D9A90) and the frame in which somebody else will touch the ball are taken from the original in this check (the way round is ported since 31 December, slice C). Next: the choice of the clip (0x1408364D0, 0x140829E80).
- Reading of the running part is far ahead of the rest: highest speed, change of speed, steering, 12 of 24 movement states, turns, slips and the way from clip to position are read, the numbers among them compared with the original (`animation.md`).

**Which functions matter for the match** (offline test: one function of the original returns at once, all recorded areas of 22 players and the ball are compared over 12 frames, two images):

| Function | Size with callees | Switched off | Consequence |
|---|---|---|---|
| 0x1409F4D40, where the player looks | 6,970 | place of the look at once, positions from frame 2 | in slice B |
| 0x1406F19F0, foot planting (see the end of this document) | 14,838 | body values in frame 2, a position in frame 11 | read early; stays out, presentation |
| 0x1406F6790, notes and counters of the action | 3,179 | body values, positions from frame 2 | in slice B |
| 0x1406EF340 and 0x1409F1E70, late part of the step | 990 and 8,410 | the ball in frame 1 | in slice B |
| 0x1406CBC10, lean of a runner | 215 | positions from frame 5 | in slice B |
| 0x1406F8B20 | 6,956 | nothing in one image, positions from frame 5 in the other | in slice B |
| 0x1408C4EA0 and 0x140431DC0, players against each other (**probable**) | 887 and 377 | positions in frame 1 and 2 | slice C |
| 0x142106110, changes requests after the message | 6,193 | actions of two computer players from frame 2 | slice D, unless it touches a steered player |
| 0x1406FBE30, 0x1408C42B0, 0x14092F390 | 2,062, 240, 230 | nothing (the first in both images, the others in one) | left out |
| 0x1406FF2E0, 0x1406F8060, 0x1408C48C0 | 2,469, 227, 4,021 | nothing in one image; the first acts only while a ball is being taken | tested again in a trap and a dribble before they are left out |

"Nothing" holds for these 12 frames, not for every situation.

## What belongs to slice B and what does not

| Asked for | In slice B | Later |
|---|---|---|
| walking, running, sprinting, acceleration, slowing down, turning, change of direction, transitions | all of it, for outfield players | goalkeeper movement 0x140714AD0 (24,254 instructions): C |
| dribbling, close control | the three dribble states and the ball touches in them | being tackled while dribbling: C |
| receiving and trapping | trap state, choice of the trap, its error | who runs for the ball among team-mates: D |
| feints and skill moves | states Feint and KickFeint, table of commands | which skill the computer chooses: D |
| choice of clips, transitions, mixing | all that moves the player or times a touch | upper-body layers, faces, hands: presentation |
| foot placement, body position, timing of contact | place and frame of the contact, correction of the root towards the ball | exact joints for drawing: presentation |
| attributes | Speed, Acceleration, balance, ball control, dribbling, tight possession, body size, energy, as far as these functions read them | |
| controller commands | run, sprint, slow, dribble, trap, skill, short and long pass, shot | through pass (16,052 instructions more, needs team-mates): D; team commands: D |
| stumbling, falling, shoulder contact (`Stagger`, `FallDown`, `Jostle`, `Dodge`) | falls in a sharp turn only | needs an opponent: C |

## Packages

Hours are my own working time at the measured pace of slice A (4,400 instructions per hour, tests and documents included), for 60 to 75 percent of the static size; waiting for usage limits is not included.

| | Package | Needs | Hours | Check |
|---|---|---|---|---|
| B1 | **Game data:** clips (root and the joints of the feet), motion records, selection tables, command table of the skills, read at run time through the virtual file system | nothing | 3 | every record against the original's readers: exhaustive |
| B2 | **Clip to pitch:** clock of the clips, crossfades, mixing of two paces, correction towards the ball, position and heading | B1 | 5 to 7 | 24 million recorded player frames; one-step error |
| B3 | **Movement:** movement request, pace, steering, 24 states, turns, slips | B1, B2 | 6 to 7 | function level; clip sequence of the recordings |
| B4 | **Commands:** sticks and buttons to messages, messages to requests | none | 3 | function level, all 19 classes |
| | *First visible result:* a player runs over the pitch by command | B1 to B4 | about 18 in total | |
| B5 | **Dribbling:** three states, touches, change of direction with the ball | B3, slice A | 8 to 9 | function level; 6,000 recorded dribble and trap steps |
| B6 | **Kick by command:** shot, short and long pass of a steered player without a receiver | B4, slice A | 3 to 4; corrected 2026-12-26: 8 to 11 | function level; offline steered scenes |
| | *Demonstration of slice B:* run, dribble, kick | B1 to B6 | about 30 in total | |
| B7 | **Receiving and trapping** | B5 | 7 to 9 | recorded traps, 330 clips of traps |
| B8 | **Skill moves** | B5 | 3 | offline and scripted lab scenes |
| B9 | **Integration:** player step inside `MatchState`, swap test, followed recordings, planted faults, gates, report | all | 4 to 6 | full gates once |
| | **Total** | | **42 to 51**; corrected 2026-12-26: 47 to 58 | |

The count of slice A was too small by a factor of 3.6 because it left out what the entry functions call. This one follows every direct call. What it can still miss are calls through tables of methods; with those the total could reach about 60 hours.

The first package that can go wrong is B3: 24 states whose conditions are read for 12. If a state costs more than twice its share, it is recorded and the state stops with an error, instead of holding up the slice.

## Acceptance criteria (written before the code)

- **B-1 Data.** Every clip, motion record and table cell used by the port equals what the original's readers return. The files come from the user's installation at run time; a changed file in a mod archive changes the movement without a new build (one test with an edited copy).
- **B-2 Movement rules.** Request, pace, steering, state changes, clip choice and random draws equal the original bit for bit on made-up and recorded inputs, state by state. A state that is not ported stops with an error.
- **B-3 Position.** From the recorded clips of one frame the port gives the next position within 0.1 mm and the heading within 0.05 degrees for 99.9 percent of the recorded frames of outfield players in moving, dribbling, trapping and skill states; the rest is listed by cause.
- **B-4 Dribbling, B-5 Trapping, B-6 Skill moves.** Function level as B-2. The frame of the touch, the foot and the ball's new speed equal the original in every offline scene.
- **B-7 Commands.** For the same buttons and sticks the port writes the same message, and for the same message the same action request. The controller is described by plain values; no device code in `src/game/`.
- **B-8 Swap test.** In offline frames of the original the port takes the place of steps 7 to 10 for all outfield players. The ball stays equal, positions stay within the limit of B-3 per step, and the same clips run. Every image and the steered scenes; a planted fault must be noticed.
- **B-9 Followed players.** Portable code alone carries outfield players of recorded matches from their recorded requests for at least five seconds: same clips in 99 percent of the frames, at the end within 10 cm. At least one match that was not used while developing.
- **B-9b Longer stretches** (user's requirement). Stretches of 15 to 60 seconds are followed as well: how far the position drifts, how often another clip runs, and whether a touch of the ball is missed because of it. Reported as a distribution, no fixed limit beforehand.
- **B-10 State.** The player is part of the one `MatchState`: snapshot, restore and replay give the same bits.
- **B-11 Planted faults.** Each package has its list; what no check notices is written down.
- **B-11b Functions left out** (user's requirement). The switch-off test is repeated in scenes of movement, dribbling, trapping and a skill move before a function counts as unnecessary.
- **B-12 Scripted scenes of the game.** At least one unattended lab match in which a scripted player runs, turns, dribbles, traps, shoots and does skill moves; the port gets the same script.
- **B-13 Demonstration.** See below.
- **B-14 Production rules** as A-11.

The numbers in B-3 and B-9 are proposals. The rule found on 2026-12-23 already gives 0.08 mm at worst for 2,673 steps with one exception of 0.9 mm.

## Exact or behavioural

| Part | Proposal | Why |
|---|---|---|
| data, movement rules, dribbling, trapping, skill moves, commands, random draws | exact | ordinary arithmetic and tables like slice A; they decide how the game feels |
| animation engine: clock and mixing of clips | **behavioural**, within 0.1 mm per step | a general engine of 26,630 instructions; our own rule of a few lines already agrees within 0.08 mm |
| position in a long run | behavioural as a result of the line above | tiny differences add up; B-9 sets the limit |
| lean of the body, upper-body layers | left to presentation | changes nothing in the recorded state |

Implementation and confidence are kept apart: "exact" says that the code follows the original's; how well it is checked is said for each package.

## Existing evidence and tools

- **35 recordings** with 1.2 million frames of play: per player and frame the position, speed, state of the random numbers, action, running clips with their times, last clip start and the movement request. 24.5 million frames of outfield players, 1,615 different clips.
- Share of the clips of a kind that the recordings contain: running 97 of 167, side and back steps 85 of 130, running with the ball 128 of 255, dribbling 41 of 88, traps 160 of 295. **Thin:** skill moves 60 of 315, dribbling with side steps (`dribbleslide`) 5 of 112.
- **Seven memory images** in which whole frames of the original run offline, one of them with a steered player on the ball.
- **Steering works offline without a controller:** message 0x46 makes the player play the ball in the given direction and run after it, from standing to 11 km/h in 45 frames; without a message he stands still; a pass message plays the pass. A skill move starts too: message `5c000000 f500 0000 7f 03 0a 00` (skill 3 for player 5) begins
  action 27 in its first frame and the feint's action 18 in the next; skills 3 and 10 were tried. Earlier commands failed only because they named player 0.
- **The files can be used directly:** the engine's file system reads all 416 files under `common/anime/` from the user's installation, equal byte for byte to the copies used for research; a later archive takes precedence.
- Tools of slice A: comparison of single functions, swap inside running frames, planted faults, replay of recorded calls, comparison of recordings, function lists. New for slice B: trace of a frame by part of the player's update, and the switch-off test (`frame_trace.py`, `switch_off.py`), and scripted steering (`steer.py`), all in `src/tools/me/`.

## Blockers and protected code

- Of the functions listed, eight lie in the relocated area. Seven are on the approved list. **0x1408B66B0** (one method of the button combination "super cancel") is not: it stays unread, and the combination is built from its visible effect or stops with an error.
- **Both versions of the game:** Windows is the source for all of the above. Of the 40 largest functions of the list 22 have a strong match in the PS4 reference, 8 a candidate, 10 none. No PS4 code was read for this document, because nothing on Windows was unreadable; the matches serve as a
  second reading where a rule stays unclear. No difference between the versions was searched for.
- 0x1406F19F0, the largest unknown at the start, is foot planting and stays out (last section).

## Captures and automation

1. **Offline first.** Scripted messages on the steered image cover running, dribbling, passing and shooting. More steered images follow from step 2.
2. **One unattended lab match with a live controller.** So far the lab plays computer against computer (Coach Mode on). With Coach Mode off one team has a controller. Two ways to steer it: timed keys, which the lab script already sends to the menus, or messages written at 0x1404294C0 as in
   `-Kicks`. The recorder saves the frames and an image before each new kind of action. A list of scenes: sprint and stop, turns of 45 to 180 degrees at three speeds, side steps, dribble at three paces, sharp cuts with the ball, traps of ground and high balls, shot, passes, each skill number.
   **Answered on 2026-12-27:** keys reach the player in Free Training (`vm-lab.md`, "A scripted player"). The right stick has no key.
3. The virtual controller (a driver on the VM) is not needed for this and is not proposed.
4. The VM and heavy runs are shared with the S1e session; the lab match runs at a time agreed with it, about 25 minutes per match.

**By hand:** nothing planned. If neither keys nor messages reach the player, one session of about 20 minutes with a controller, all scenes in one list, together with the open shot check of slice A (ME-A6).

## What can be done together

- B2 and B3 share the recordings, one reader and one comparison program; B5, B7 and B8 share the clip data, the correction towards the ball and the touches of slice A.
- One lab match serves B-12, the skill moves, the rarely seen dribbling clips and ME-A6.
- While developing only focused tests run; the full gates run once at the end and once after the merge, with the scripted managers.

## The demonstration

`pes_host --data <dir> --control <file>`: a text file gives buttons and sticks by frame; one player starts on an empty pitch with a ball. Portable code only, no recording as input. He runs, sprints, stops, turns, collects the ball, dribbles through a change of direction, does one skill move and shoots at
the goal; the ball follows slice A. Output: one line per frame (position, heading, speed, state, clip, ball), one checksum, and a simple picture of the path on the pitch. Two runs give the same checksum, and a run that is saved and restored in the middle gives it too.

## Progress

### B1 game data: done (2026-12-25)

- `src/engine/formats/anim/` reads the clip archives (way and turn of the root), seven motion tables, `Animetable`, `Slidedribble` and `Parametricblendtable`; `src/engine/anim/`
  loads all of them through the virtual file system. A clip is found by its name's key, as the game does, so an archive written anew by a tool keeps its numbering. The
  names are read from the user's executable at run time.
- **Exact:** `motion_data` compares 300,428 answers of about 30 functions of the original (34 kinds of question; every clip, every record, both mirror states, playback speeds), 54,810 cells, 24,899 dribble records
  and 95 blend sets: no difference. The recording was made in the emulator from a match image. One edited table in an archive mounted last changes the clip.
- Two original peculiarities are kept: the last record of `Slidedribble` belongs to no group, and the number 4389 ("no clip") counts as one record of each kind.
- Not read by the port at that time: Kickinfo, Idletable and Movetable (types of kick; the last two came with B6), Freemove, HoldData, pivots, camera and foot tables, and the clips that replace others for single
  players (0x1406B3560, by player) or motion styles (0x1406B3780). Those two tables only hold corner, free kick, penalty, standing and celebration styles, nothing about running.
  They are added when a ported rule needs them.

### B2 body: done (2026-12-25)

`player_body` turns clips into place and direction: start of a clip, start in step with the old one, crossfades with clips that go on fading, mixed runs, repeating clips, turns
spread over frames, and the way to a place that replaces a player's own steps (0x141EB39A0, 0x141EB3900). **Behavioural:** own mixing, not the original's animation engine.

- Chained over 120 frames from three recorded moments (4,322 steps): 100 %, 99.1 % and 99.4 % of the steps within 0.1 mm, every heading within 0.05 degrees.
- Some rules read where his feet and head are and where his trunk points. All four come from posing the bones of the clip on the game's own skeleton
  (`body_anim_skel.ask`, loaded through the virtual file system). The feet lie within 1 mm of the original's, the trunk within 0.015 degrees. **Behavioural** in three places:
  the head is 2 to 8 cm off (extra gestures and looks); during a touch the original pulls the foot to the ball, up to 20 cm, which is not modelled; and crossfades.
- **Trunk:** the clips alone left up to 18 degrees open. Two layers of the engine cause it, his lean and his look; both came with B9 (`animation.md`, "What turns the trunk").
- **Known differences:** a third clip that starts while two others still overlap (0.5 % of the steps, below 15 mm in all); gestures of the upper body in a double crossfade (1 to 2 mm a frame).
- **Not modelled:** players within 1 m of each other (slice C), the height of the body (a+1176), eased turns, body modes 2 and 3. (Slide and limit, 0x141EB38F0 and 0x141EB3AC0, came with B6.)

### B3 movement rules: done (2026-12-25)

All 24 movement states and the frame around them (0x1406B8340): **exact**. 10,200 made-up situations on five recorded moments equal, random numbers included. State 11 does nothing in the original
either. Left out: a goalkeeper's own way of moving (0x140708750), the estimate of the way to a stop (only decisions of the computer read it), gestures.

"Speed" in the rules has two meanings: his last real step, or the mean of the last **ten** steps (0x141EB50B0 with any number from 2 to 19).

**In play (2026-12-27, `src/tools/me/move_live.py`, criterion B-8):** the port decides beside the original for every outfield player who moves, frame by frame, on seven match images. It starts each step from the
original's state; nothing is written back. The first run found one real fault: when a run changes its label within a frame, the number of played frames has to follow the new clip, otherwise the next sprint begins with the
wrong foot. After the correction all compared steps are equal (table in B9).

### B4 commands: done (2026-12-25)

Buttons and sticks, message, action request, movement rules, body. The controller is plain values, and decisions of the computer can later enter as commands or as requests.

- 8,640 made-up frames of the original's own units (0x1408AC500, 0x1408B7160) give the same messages; 110 requests of the running game are equal to the bit: **exact** for moving and dribbling.
- Speed asked of a steered player (0x1409F4580): style 7 with class 4 gives 1.0, otherwise the class gives 0, 0.3, 0.3, 0.6 or 1.0 (table 0x1434A2E10).
- Demonstration: `pes_host --control docs/me/control-example.txt`.

### B5 dribbling

The rules of action 4 (0x1425E2440: begin 0x1407BB320, choose 0x1407B37D0, end 0x1407B3650, own kick 0x1407A5650, may leave 0x1407B9280), the foot that meets the ball
(0x1406EDCE0) and the change between moving and dribbling (0x1406EEA90). Demonstration: `pes_host --control docs/me/dribble-example.txt`.

- **Rules and touch, exact:** made-up situations on a recorded moment with seeds that were never used while porting: 2,000 cases, **1,757 equal, 7 different, 236 not compared** because the case enters
  something that is not ported. The 7 differ in the last digit of a place or a pace. (Seeds 31 to 34 of `src/tools/me/dribble_check.py`, steps 0 to 9, 11, 13, 22, 23.) The same comparison inside three running
  dribbles of 270 frames: 662 frames compared, **all 662 equal**; 52 frames enter something not ported (50 of them shielding) and in 96 the original's computer moves the player, because no
  command was given (`src/tools/me/dribble_live.py`).
- **Followed player (B-9):** the port starts from one frame of the real game, gets the same commands and moves player and ball by itself (`src/tools/me/player_follow.py`). Seven recordings on one match image,
  four with the ball. From the first frame on:

  | recording | frames | frames with the same clips | distance after 1 s | after 2.5 s | why it parts |
  |---|---|---|---|---|---|
  | dribble a | 269 | 143 | 0.0 cm | 0.1 cm | 2 mm in the body change a bounce of the ball, and that grows |
  | dribble b | 230 commanded | 230 | 0.0 cm | 0.1 cm | then no command: the original's computer takes over |
  | dribble c | 269 | 194 | 0.1 cm | 0.2 cm | the original goes over to action 93 (a stop with a trick) for one frame |
  | dribble d | 108, then he loses the ball | 64 | 0.0 cm | not reached | an opponent touches him (slice C) |
  | run a | 224 commanded | 224 | 0.0 cm | 0.0 cm | then no command |
  | run b | 219 commanded | 151 | 0.0 cm | 0.0 cm | asked to turn by 180.07 degrees; the clip for the other side is taken |
  | run c | 269 | 269 | 0.0 cm | 6.1 cm | does not part |

  These were the numbers when B5 closed; the final ones are in B9. Started at every new step instead, the median number of frames with the same clips is 63, 83, 77.5 and 30 for the dribbles and 101.5, 42 and 139 for the runs. **The proposed limit of B-9 (5 seconds, 99 percent the
  same clips, 10 cm) is met by run c only; a dribble reaches 2.5 seconds.** The differences that were looked into came from
  things listed as not ported, with two exceptions: in dribble a 2 mm of the body grow through a bounce of the ball, and in run b the asked direction (180.07 degrees behind him) lies on the boundary between two
  clips, 43 and 55, and the port takes the other one.
- **For B8:** a stop with a trick leaves the dribble for action 93 for one frame (0x1407C44A0, allowed by 0x1406B4580), and in the next frame the held stick begins a new dribble. It needs the wish for a trick in
  the request, or a turn of at least 150 degrees at 18.4 km/h or more. The port stays in the dribble instead.
- **Two findings about the start of a run** (0x1407BEC50): it cancels a turn asked for a moment before in the same frame, so the body keeps its direction; and the pace is only changed (0x141AF5100) while a run
  is already playing.
- The foot meets the ball if the foot joint is within 0.4 m of it (0.62 m in a changed step) and the ball is lower than 0.5 m. The touch is dated one frame later.
- A dribble ends by itself and hands over to movement; movement hands over to a dribble only for the owner of the ball. The port takes the last toucher as the owner.
- **Not ported, reported through `DribbleResult::missing`:** shielding (task 5, 0x1407B2D60), duels, high balls, skill moves, crossing steps 14 to 17, steps 12, 20, 21, 24 and turning
  stops 10 and 18. Not reported: the idle clips 914 to 919, which are left out. Two flags of
  `dribble.o` (memory offsets +0xa and +0xb) are fixed to the values of the shipped file: a mod that changes them has no effect.
- **Correction:** the message of commit 5f23d673 says "1,562 of 1,569 cases equal, 3 of the other 7 in the last digit, seeds not used while porting". Right is: 1,563 equal, 6 different,
  431 not compared, and those seeds had been used to find the last errors.

### B6 kick by command

One player dribbles, turns, shoots and scores by buttons, on portable code only: `pes_host --control docs/me/shoot-example.txt`. The way is buttons, message, waiting order, aim, movement, touch, ball.

**From the buttons to the order** (`kick_buttons.cpp`, `kick_order.cpp`)

- The original's manager (0x1408B1CF0) asks one unit per button. While no button has the word, or while the steady button is held, it asks short pass, long pass, clearance, shot and through pass, in that order; otherwise only the
  button that has the word. A fresh press of through pass takes over from a long pass or a shot that is still asked for (0x1408B20D0).
- The gauge fills in 0.30 s for passes, 0.25 s for a shot and 0.12 s for a cross (`pes15Test.o`, read from the game's files). A clearance always carries full power, however short the press (0x1408B1490). Long pass becomes a cross near
  the opponents' goal line (0x1408BA240). In the own half the shot button clears the ball.
- **An order waits** (0x140933450, 0x1409307C0): if he cannot follow a command to kick yet, it is kept, its aim is taken anew in each frame, and the kick begins by itself when he can (19 frames later in one scene). Until then he goes on the way of his present step (rule in B9). When it
  ends: slice-c.md, "Shots at a ball that comes". Through pass and cross are given again in every frame until the touch, so their aim follows the runner, and each time one random number is drawn.
- Lengths without a receiver, with p the power: short pass 8 + 22 x ramp(p from 0.2 to 0.9) m, long pass 15 + 30 p m, cross 15 + 32 x ramp(0.2 to 1) m, through pass 5 + 20 p m from his own place and pulled inside the pitch.
- **Exact:** 4,703 made-up frames of the original's own units, four seeds, 0 different (`command_check.py kicks`); 2,957 orders, 0 different within 0.1 mm (`command_check.py aims`). Passes and clearances are equal to the bit; the
  aim of a shot differs in the last digit in about one of seven orders (at most 0.015 mm).

**The movement of the kick** (`player_kick.cpp`, `player_frame_kick.cpp`; the original's class `match::anime::action::Kick`, 0x1425E2358)

- It looks for a movement that meets the ball, runs up, follows a changed command while it still can, is drawn to the place where the foot meets the ball, and goes on or steps into the next way.
- Decisions within a kick read the kick's memory as it is at that moment, not as it was at the start of the frame. While the kick is under way and the ball not yet touched, a wish to dribble counts as a wish to move.
- When he leaves a kick to move, the kick's movement goes on for one more frame; the movement state begins in the next one.
- **Exact:** the action's step gives the recorded result in all 1,987 stored calls of live kicks (`match_port_test`, `kick_action`).

**The same buttons in the original and in the port**, both started from one frame of the real game (`player_follow.py`, image s5):

| recording | frames with the same clips | player off at the end | ball |
|---|---|---|---|
| clearance | 73 of 73 | 0.0 cm | 0.0 cm |
| long pass, manual | 83 of 83 | 0.1 cm | equal |
| through pass, manual | 74 of 74 | 7.2 cm | leaves with the same speed, rise and spin |
| short pass, manual | 26 of 26 until the kick is over | 0.4 cm | 43.7 instead of 43.9 km/h |
| short pass with help | not comparable: the original picks a receiver (slice D) | | |

The short pass touches in the same frame (15) but takes nine random numbers instead of eight: the run-up is moved by its own rule in the original (0x141EB3910), which the port replaces by the ordinary one (**behavioural**, at most
1.4 cm in four frames). After the kick the original's computer moves him, because no stick is held. The seven older recordings of runs and dribbles give the same results as in B5.

**Which movement he kicks with**

`choose_kick` (`src/game/match/kick_search*.cpp`, 0x1408364D0) goes through the types of kick in the original's order; `kick_clips.cpp` tests each type (0x140829E80): clip,
row and column, height of the ball, reach, run-up. The picture of the situation comes from `kick_situation.cpp` (0x140833CD0). All clips and tables are read from the game's files at run time.

| comparison with the original, made-up situations on a recorded moment | equal | different | not compared |
|---|---|---|---|
| picture of the situation (`kick_check.py`, seeds 1 and 7) | 800 | 0 | 0 |
| one type of kick fits (`kick_fit_check.py`, seed 21) | 960 tries | 0 | 0 |
| whole search with random numbers (`kick_choice_check.py`, seeds 2, 3, 4) | 2,100 | 0 | 0; these seeds were used to find the last errors |
| the same, seeds 5, 33 and 41, not used for that | 2,600 | 0 | 0 |

One image, one player; about a quarter of the situations end with a movement, and 55 of the 151 types were chosen at least once. A type that never came up is ported from the reading only.

- **Balls in the air and the rescue on the goal line are included** (0x1408272A0, 0x140831EA0); the list above expected them to be missing.
- **Personal movements** (0x1406B3560, 0x1406B3780): some players, and all players by their chosen free kick style, have other clips for a lofted kick. The table is `common/anime/playerID/bin/Derivationdatatable.bin`:
  six lists of 8, 35, 23, 15, 16 and 9 records of 8 bytes. Kicks in open play ask the fourth by the player's number and then the second by the style. A changed file takes effect; the lengths of the lists are fixed as in the original.
- **Replaced in both during the comparison, so not verified:** an opponent in the way (0x14082C5D0, 0x140824CE0: nobody; slice C), the second try for headers 11 and 13 (0x14082D2D0), the side on which he goes round an
  opponent (0x1406D9A90, given; ported since 31 December, slice C), the player with his own tap-in (0x140A641D0, given).
- **Kept as the original has it:** with the weaker foot a ground pass compares the ball's place without turning it to his side; the ability test for low passes in 0x140823010 has no effect; type 137 is tried at every shot speed under
  high pressure (0x140830380).
- **A flag of the match at +4927**, beside a player's number at +4928, turns off flicks and the rescue. Its meaning is not established (`KickView::singled_out`).
- **For the tools:** worker processes must each open their own emulator. Forked workers share the memory of the emulated game and disturb each other; the two rare differences reported on 2026-12-26 for the fit test came from that.

- One more run of 5,000 situations (seed 60): 4,999 equal; in the other one only the number of random draws differs (case 3519, **open**).

**Not ported, and what it means**

- **Opponents** (slice C): one who breaks the kick off (0x140718950) or stands in its way (0x14082C5D0, 0x140824CE0), and the strength of the nearest challenger within 2 m at the touch (0x1406EA340).
- **Receivers** (slice D): with help on, the original looks for a team mate. The port gives the lengths above.
- **Trap after a kick** (B7): a steered player who is still near the ball after his kick is asked for action 72. A kick at a ball that has yet to arrive is ported since 2026-12-29 (slice-c.md).
- **Super cancel** (0x1408B66B0) lies in the protected area and is not on the approved list. It is reached by a plain press of sprint, so the comparison of the buttons leaves sprint out.
- Manual shot and manual through pass as user settings; the pause of 0.1 and 0.2 s before kick buttons open after a change; the body's height in jumps; movements with two touches.
- **Behavioural:** the speed of the foot at the touch is 20 m/s instead of the joint's own (0x1406E6D10). It only counts for a moving ball while the foot is slower than 20 km/h against the body.

**Planted faults** in the search for a movement (every sixth number changed, 900 situations): noticed 92 of 326. Most of the others are limits of types that the situations never reach.
The same with every number of the other kick files: kick buttons 34 of 65 noticed, kick order 57 of 104, the kick's movement (every fifth number) 16 of 79. The checks of the buttons and the movement are the weak ones.

**Random kicks in running play** (`kick_live.py`, `then=<seed>:<kicks>`): five seeds with nine kicks each, results under B9.

### B7 receiving and trapping

Any ball that comes to the player: a pass, a rebound, his own kick. He decides whether and how to take it, moves to it, touches it and goes on.

**The decision** (`trap.cpp`, `trap_choice.cpp`, `trap_clips.cpp`, `trap_fit.cpp`, `trap_search.cpp`; the original's 0x14079A470, class `match::anime::action::Trap`, table 0x1425E1ED0)

- He works out what he knows of the ball that comes (0x14084DB00): from where, how fast, how high, how long since the last touch, who is near. From this and the asked way a table gives the rows of movements that suit (`trap_tables.cpp`).
- For each candidate the rules ask whether he may use the movement, whether it turns him too far, whether the ball comes from the right side, and whether he and the ball meet: place, step, height of the ball at the touch (0x14085A580).
- When nothing fits he wants less: another pace afterwards, a neighbouring direction, a movement that only stops the ball (0x14085CC60), and at last a movement for a hard ball (0x140799C30).
- All clips, their touches and the 1,008 bytes of tuning (`trap.o`) are read from the game's files at run time. The tables of rows are part of the original's code and are kept as typed tables.

| comparison with the original (`trap_check.py`), made-up situations on a recorded moment | equal | different |
|---|---|---|
| what he knows of the ball | 400 | 0 |
| the movement a choice stands for | 800 | 0 |
| whether he and the ball meet | 818 | 0 |
| search over rows, feet and heights | 300 | 0 |
| what he wants instead | 258 | 0 |
| hard ball | 300 | 0 |
| the whole decision | 1,056 | 0 |

One image, one player. In 144 of 1,200 situations of the last row he comes out of a stagger, which is not ported; they are left out. 117 of the 1,056 end with a movement. Earlier versions of the port passed more situations of the single
rules (fit 2,351, clip 4,000, fill 1,500). A longer run of the whole decision found four faults that the shorter ones had not: a whole number read as a fraction, the case of a ball about to leave the pitch, and two in the checker.

**Whether a steered player may take a loose ball, and how he wants to go on** (`trap_order.cpp`, 0x1409F8220): 2,100 made-up situations equal. A kick on its way is finished first, his own last touch and a pass that has just left him do not count,
and after a deflection he needs a moment, less with good ball winning. "Go on" follows the pace of the way he is on, not his own speed.

**The movement in play** (`player_trap.cpp`, 0x140797CD0): he is drawn to the place of the touch, may look once more for a better movement before it, turns with the ball, and leaves for a dribble or a run as soon as the movement lets him.

**The touch** (`trap_touch.cpp`, 0x14079BD10): where he means to send the ball, the speed and spin that bring it there, and his mistake, by ball control, foot, pace and height of the ball. 396 made-up touches equal, random numbers included. After it the foot for his next
touch is drawn anew, as after every touch (0x1406E47A0).

**In running frames** (`trap_live.py`: two moments in which a pass arrives, 24 made-up ways of holding the sticks): 687 calls compared, 686 equal; the other one was a reading fault of the checker.

- **Behavioural in slice B, exact since slice C (1 January):** whether the ball is reached. It was judged from the place where the clip has it; now the posed body is asked, as in the original (slice-c.md, "When a touch happens").
- **Not ported:** kinds of traps other than the usual one (`missing`), being pushed while he waits for the ball, and leaving the trap with a long touch at a sprint (`missing`).
- **Input until the other players decide for themselves:** the original asks how soon each opponent could be at the ball (`TrapView::Other::frames_to_ball`, 0x14092ED30). The estimate is ported (slice-c.md, "Where players meet the ball").

### B8 skill moves

A user's gestures become a skill move in five steps: gesture, command, waiting order, movement, touches.

**Which gesture asks for which move** (`skill_gestures.cpp`; the original's think unit `Feint`, 0x1408B5400)

- The gestures are data of the game: the section `feintCommand.o` of `constant_match` names them in clear text (`FEINT_KIND_ROULETTE`, `COMMAND_STICK_R`, `COMMAND_PAD_PUSH_PULL`, ...). 35 rows, 25 of them switched on. A changed
  file changes the controls without a new build. The form the running game makes of the table was found in a memory image; all 25 agree with what the port reads (kinds, frames, ways, strengths).
- A row has up to six steps: a button or a stick held, moved out, let go, moved out and back, at rest, or turned in a circle, each with a time and a way counted from where the player faces. The search goes from the last step to the first through what the
  user held in the last 100 frames; the first row that fits counts. For a left-footed player the ways are mirrored; some moves exist for both sides.
- A user can choose simple commands in the settings. Then only a few rows count. The name of this setting is probable.
- Step overs and moves without a touch need a ball that is his, lies still or rolls on ahead of him. The slide with a rabona needs a player who stands.

**What the command does** (`skill_order.cpp`)

- The command goes out as message 0x5C with way, strength, number and side, before the kick buttons are asked. A kick button pressed in the same frame loses its word.
- An order he cannot follow at once waits, like one to kick. A user's order has no limit of time: it ends when a new order to kick comes, when another player has the ball, when the last touch of the ball was his own trap, and in some falls (0x1409323D0). The
  limit of 10 match frames (54 during a trap) that the first reading gave is for orders of the computer.
- **While an order waits he goes on the way of his present step**, whatever the stick says, and changes no step before the touch (0x1409F72C0; request number 7; how fast: B9). He stays where he is instead when a high ball is at his feet, when the ball
  rolls towards him, when he slows down facing elsewhere, and in a skill move (corrected 2026-12-29: the stick does not count then either; seen running for kicks, read for skill moves). This holds for orders to kick (B6), too; no recording had shown it, because every kick in them began at once.
- An order that waits is not changed by another one, with three exceptions: a through pass takes over from a long pass, a cross and a shot, a kick feint from any kick, and a kick from any skill move.
- Number 14 is no movement of its own but a manner of dribbling: steps on the ball at sprinting pace, the way the stick points, until his next touch or until the stick is let go. Numbers 15 and 16 become the same when no opponent is there to be passed.
- **Feinting a kick:** short pass, pressed anew while another kick has the word, sends message 0x5B (`ThinkUnitKickFeint`). The order is skill move 12, with the power of the kick as its strength; the kick's order ends. A fresh press of any kick button may take
  over from it. The flags of the kick (steady, lifted, manual, ...) go with it; after a clearance there are none.
- An order to kick keeps its word while the touch of a skill move is still ahead (0x1408B35A0).

**Which movement answers** (`skill_choice.cpp`, `player_skill*.cpp`, `skill_fit.cpp`; 0x1407DD700, 0x1407DDD10)

- A command and a side give a trick, from a table in the original's code. The short commands (0 to 7) draw one at random by the way that is asked for, and the draw is remembered, so that the same gesture gives the same trick again. Player skills and the
  weaker foot exchange tricks.
- The trick and how he moves (stands, runs, sprints, turned) give the row of the clip table. The way is brought into what the trick can do. The movement must meet the ball; parts of its beginning may be left out for that.

**How it is played** (`player_frame_skill.cpp`; 0x1407D2630)

- A touch before the last one plays the ball to where the next one meets it. The last one plays it to the next step of the dribble, with a length by trick, ball control and chance.
- Step overs can be repeated and may be left before the touch. In the frame he leaves a trick the next action has begun.
- While the ball is his the stick does not end a movement with several touches; it runs to its own end or until he can begin to dribble. Without the ball the stick takes him away at each later way out.
- When somebody else touched the ball less than 20/60 s ago, a movement with one touch only passes the ball: his foot goes there, the ball rolls on.
- A trick straight at a ball that somebody else touched (numbers 12, 49, 50, 67, 68, 71, 72, 93, 94, 103, 104, 107 to 114) is met less well the faster the ball comes; ball control and the skill for steps on the ball help. If it is much too
  fast the touch counts as a bad one (0x1407D6DA0).
- **Every touch of a player** draws his next foot anew, with two random numbers (0x1406E47A0). The port did this for the dribble only; it now holds for traps and skill moves, too (`keep_ball`).

| comparison with the original, image s5, one player | equal | different |
|---|---|---|
| gestures to commands (`command_check.py gestures`), four seeds, frames | 5,693 | 0 |
| commands to orders (`command_check.py skills`), within 0.00003 degrees | 1,500 | 0 |
| kick buttons with feints and kicks during a skill move (`command_check.py kicks`), three seeds, frames | 4,800 | 0 |
| which movement answers (`skill_check.py`) | 7,400 | 0 |
| frames of the movement with its touches (`skill_play_check.py`), four seeds | 5,915 | 0 |
| one whole skill move in play, from the same message (`player_follow.py`, recordings msg_1 and msg_2) | 80 of 80 frames the same clip, 0.1 cm, touches in the same frames | |

In the made-up frames the move begins from a recorded moment with a real clip, but the surroundings are made up; in about two of a hundred cases the dribble that follows hands on to an action that is not ported, and those frames are not
compared. What the second record of the touch log stands for (0x1806FC, asked by the rule for a ball that somebody else touched) is not established: it equalled the last touch wherever it was looked at (**probable**).

**Not ported, and what it means**

- One of the actions a skill order can lead to: a slide with the ball (5, `SlideDribble`), out of the parries (commands 36 to 40). The port says so (`missing`) and he goes on dribbling. The movements from the data-driven table (93, `AnimeDataDriven`) came with slice C.
- Switches of `command.o` for the steps on the ball (off in the game's own file).
- Opponents: tricks that go past one never find one here (slice C).

### B9 integration (2026-12-27)

The parts work together in one frame of one `MatchState`, are followed in the real game, and what the comparison showed was repaired in the rules. Commits 5c0a223b to 63e42474.

**Rules that the followed players led to**

- **A kick or a skill move that waits** (0x140933450, 0x1409F72C0, 0x140993CD0): he goes on in the direction of his present step to a point ahead of him. He sprints there if the step before was a sprint, otherwise he runs. A pressed kick button also sets the wish for the ball,
  which holds until the order ends; then both are cleared together. The way he goes on is kept as one number for all three rules that read it.
- **Trunk:** lean and look (`player_look.cpp`, `anim/rotation.h`; `animation.md`, "What turns the trunk"). What he looks at and what his steps keep in view are decisions of slice D; until then it is the ball (**placeholder**).
- **A step and a turn in the same frame:** a turn that is asked for in the frame of a new step starts from the direction the step asks for. The error of the direction at such a step fell from 0.05 degrees to 0.
- **Past the goals, not into them** (0x140516740, `kept_out_of_goals`): a steered player is led round a circle of 5 m radius behind each goal and no further than 1.5 m beyond the lines. **Exact:** 3,000 made-up places, 0 different (`command_check.py borders`).
- **How he stands without the ball** (0x1409F3930, `style_at`): within 5 m of a ball that his team has he does not side-step. In 620 frames of the live game the original never used the most upright style near the ball. Not included: a defender in front of his own goal, a kick on its
  way, a ball he is about to win (slices C and D).
- **An order to move never ends a kick** (0x140782660: movement begins only out of movement). The kick ends by itself (0x14071CAC0), after a hard shot not before the end of its clip. Until 2026-12-27, evening, the port had a rule of its own that let him go at the clip's last way out, up to 20 frames too early.
- **What an action leaves behind** (0x1406EEBB0, 0x1406EB440): the foot that is next and the frames since the present action began. The rules of running read both, and his balance and Physical Contact; until 2026-12-27, evening, the live game gave them zeros. In 27,000 frames of the followed recordings the first two
  now equal the original's memory in all but 12, and in those the original was in action 93 or a stagger, which are not ported here (`player_follow.py`, last line).
- **A boundary, not a fault:** one group of live starts parts at a step whose reach falls short by 1.5004 km/h against a limit of 1.501. A twentieth of a millimetre decides it.

**In play, beside the original** (B-8, `move_live.py`, seven match images): **6,017 steps in nine runs, 0 different.** 18 of the 24 states of movement occur in them. Dribbling beside the original (`dribble_live.py`, 65 frames): 41 equal, 0 different, in 23 the original chooses no clip, in 1 he leaves the ball before the choice. Traps (`trap_live.py`): 877 frames in
24 traps, 0 different. Kicks (`kick_live.py`, five seeds, 45 random kicks): 2,455 frames equal, 12 different, and two where an opponent stands in the way. After the correction in point 1 below the two kicks that held 11 of the 12 were repeated: 71 of 71 frames equal in both. One frame stays open (seed 1, kick 7; register ME-B12).

**Followed offline** (B-9; image s5, from the first frame, at most 270 frames = 5 s, the look known):

| Recording | Frames with the same clips | Distance | Why it parts |
|---|---|---|---|
| dribble a | 143 | 0.1 cm after 2.5 s | 2 mm of the body grow through a bounce of the ball |
| dribble b | 231, then no command | 0.0 cm after 2.5 s | the original's computer takes over |
| dribble c | 194 | 0.0 cm after 2.5 s | action 93, not ported |
| dribble d | 64 | 0.0 cm after 1 s | an opponent touches him (slice C) |
| run a | 262 of 269 | 0.1 cm at the end | |
| run b | 151 | 0.0 cm after 2.5 s | asked to turn by 180.07 degrees: the boundary between two clips |
| run c | 269 of 269 | 0.0 cm while he is commanded (1.7 s), 12.4 cm at the end | afterwards nobody commands him |
| clearance, long pass, through pass (manual) | 74 of 74, 84 of 84, 75 of 75 | 0.0, 0.1 and 7.2 cm | the 7.2 cm: movement after the kick |
| short pass (manual) | 27, until the kick is over | 0.4 cm | then the original's computer moves him |
| skill moves 1 and 2 | 80 of 80 each | 0.1 cm | |
| short pass with help | not comparable | | the original picks a receiver (slice D) |

**Followed in the running game** (B-12, B-9, B-9b; Free Training on the VM, a scripted player, 13,629 frames in 16 stretches, never used before B9). The port starts at every new step, gets the same commands and moves player and ball alone.

| What he does at the start | Starts | Same clips, median | The same to the end (270 frames, or the end of the stretch) | Below 1 cm after 1 s | Below 1 cm after 2.5 s |
|---|---|---|---|---|---|
| has the ball | 148 | 116 frames (2.1 s); a quarter of them 200 or more | 20 | 103 of 139 | 60 of 132 (median 4.2 cm) |
| runs without it | 36 | 34 frames | 9 | 12 of 32 | |
| is led onto a pass by the game | 99 | 0 | | | |
| is in a trap, a kick, a stagger or another action | 32 | 0 | | | |

- **Led onto a pass:** a steered player who is to receive a pass is moved by the game itself towards the ball (request kind 5, 0x140514500 from 0x14094E0E0, seven strategies in 0x140945EC0). 130 functions with 18,079 instructions; about 8,150 ran in eight positions of the
  stick. It is part of the decisions and not ported (**named gap**, register ME-B7). Eighty of the 99 starts part at once.
- **In the middle of an action** the port cannot start exactly: the recording does not hold all of the action's memory. Offline the same happens. It is a limit of the comparison, not of the rules.
- **Longer stretches, 1,000 frames = 18.5 s:** of the starts with the ball 46 have this length; 4 of them, all in one stretch, keep the same clips and stay within 0.1 cm all the way. The rest parts at a step that a small difference decides, and then goes another way: this is a
  matter of chains of decisions, not of a slow drift.
- **B-9 is therefore met in part only.** Five seconds with 99 percent the same clips and 10 cm are reached by few live starts with the ball: 20 of 148 keep the same clips to the end, 36 end within 10 cm. While the same clips run the place stays within millimetres. What stands in the way is known by kind: the look of the player, which the
  recording does not show; the ball's bounces; being led onto a pass; other players.
- Kick feints were played in the game by keys and followed. Skill moves of the right stick were not: no key reaches them (register ME-B5).

**Open after B9:** one start in the goal mouth turns one frame later than the original; one frame of random kicks with seed 1 (the original begins the next kick in the same frame); the first-time kick of a ball that is not his yet, whose order the port drops; what the
second record of the touch log means; the aim that is noted at the first of two touches in a trap (register ME-B13).

**Found by the last comparison.** (1) The rules of the kick did not ask whether the ball is out of play. The original then lets him finish the movement and does not let him step on early (0x14071B350, 0x14071CAC0). The mark is part of the port's state and was used by the movement rules already; the kick rules read it now.
(2) Step-overs and skill moves that carry the ball were measured for the player's own size; the original measures their way for a body of 180 cm (0x1407DA3C0, 0x1407D8A70, 0x1407DBA00). One of 300 choices differed for that reason; repaired, equal. The made-up cases had never varied the
height of the player. They do now, from 155 to 203 cm (`move_check.py`, used by all of them), and every rule was tried again: 1,000 movements, 200 kick choices and 900 skill
choices, commands and tricks without a difference; 1,667 situations of traps equal, 1 with the known note of the aim (5); 318 of 319 skill moves equal, the other different in the last digit. The dribble showed two more faults: (3) a player who has just taken the ball with him begins his next step at frame 6 of the clip when the ball
rolls faster than 22 km/h **and** lies more than 2.5 m ahead in the direction he runs (0x1407AD7CA to 0x1407AD8F5); the port did so for every fast ball. Seen in 1 of 300 made-up steps, repaired. And when
the rule for a ball close by runs twice in one frame, the original counts the short step it has just ordered as under way (0x141EB3AE0) and leaves it; the port ordered it anew, 2 mm beside it. Seen in 1 of 500, repaired. Then 800 cases: 700 equal, 3 different in the last digit, 97 enter something not ported. (4) In 1 of 1,500 made-up skill orders the point in front of him is 0.00003 degrees off, just above the limit of the comparison. (5) A trap whose movement has two touches had come up only as made-up case; 1 of 96 touches differs, in the note of the aim, not in the ball's speed.

**Switched-off functions, tried again** (B-11b). The original ran four scenes from match images offline, a steered player in the first three, untouched and with functions returning at once: movement with a pass that a computer player takes, dribbling, a skill move (60 frames each) and a trap (45 frames).
Every function was called in every scene. Largest differences of place:

| Switched off | Dribbling, skill move, trap | Movement with a pass |
|---|---|---|
| 0x1406FBE30, 0x14092F390, 0x14092BBB0, 0x1406F8060, 0x1408C48C0 | 0 | 0 |
| 0x1408C42B0 or 0x1406FF2E0, the same result for either: while a ball is being taken a limb is brought to it (**probable**, one reading) | 0 | from frame 39; ball 3.4 cm, the player who takes it 1.7 cm; then a computer player (10) chooses another action and is up to 40 cm off |
| 0x1406F19F0, foot planting | ball 0; outfield players up to 5.2 cm; the goalkeeper 87 cm | ball 3.1 cm; outfield players up to 1.37 m (6) and 13 cm (0); other actions of 6 and 10 |
| 0x1406FD740, its part for a kick | 0 | ball 3.1 cm, players up to 1.2 cm |

So five functions stay left out. The other two mechanisms are **not** without effect, as this document said before: they move the point where a limb meets the ball by about 3 cm when a pass is taken or kicked, and the computer's players answer to that. The port judges that point from the clip (behavioural);
it stays a limit of slice B (ME-B6) and belongs to the contacts of the limbs in slice C. The push between bodies (0x1408C48C0) changed nothing here because nobody met; it is ported in slice C.

**Planted faults** (B-11), the 20 files of B5, B7 and B8. One number at a time is changed in the port, and the stored recordings of the original are compared again. The unchanged code passes all of them.

| Package | Numbers tried | Noticed after a small change (+2 % or 1) | Noticed after a gross change (x 1.5 or +3) |
|---|---|---|---|
| Dribble (5 files) | 137 | 29 | 34 |
| Skill moves (6 files) | 224 | 120 | 129 |
| Traps (9 files) | 197 | 61 | 86 |
| Together | 558 | 210 | 249 |

So fewer than half of the changed numbers are noticed, even when the change is gross. The equal comparisons above show that the rules agree in the situations tried; they do not show that every limit in the code is right. Most of the lines do run (87 to 100 % in most files; the lowest are
`player_dribble_touch` 65 %, `skill_order` 69 %, `player_trap` 75 %, `player_dribble_clips` 79 %), but few situations lie close enough to a limit to turn out differently.

What stands behind the unnoticed numbers instead: 2,642 decimal numbers and 1,480 whole numbers from 100 up in these files were looked for among the constants of about 1,000 functions of the original. All but 60 were found there. The 107 rows of skill moves and the first two paces of all sets of dribble clips equal the tables of the
executable. The rest was found by a search or is noticed by a recording, with three exceptions that nothing backs: 3.456 in `player_skill_touch.cpp` (rows 1119 and 1120, reached by no recording) and the clips 3665 and 3666 in `trap_touch.cpp`. A number that occurs in the original is evidence for the reading, not proof that it stands in the right place.

**Thin evidence:** the second touch of a trap (`trap_again.cpp`): 0 of 9 changes noticed in the first sample, 5 of 32 in a denser one; only the frames of running play reach it.

**More made-up dribbles.** 1,500 new situations (seed 41) with the final code: 2 real differences and 2 in the last digit, besides those that enter something not ported. In case 87 the original begins a new step (step 6, clip 558) where the port goes on with the present one; in case 702 it draws one random number more or less. Both are open (ME-B14).

### Early question: 0x1406F19F0

It is **foot planting**: it follows both feet (joints 3 and 6), pins the one that stands to a point on the ground (height 0.12 x body size) and draws the legs there by inverse
kinematics; a second part (0x1406FD740) does the same for the standing foot beside the ball, of dribbles, traps, kicks and skill moves (ported in slice C, `foot_lead.h`). **Confirmed** by reading. Switched off for 60 frames in three match images: no player chose another action and the ball stayed equal. Differences: one outfield player
up to 1.7 cm and the goalkeeper up to 0.9 cm in two images; in the third the goalkeeper up to 95 cm and one more player below 1 cm. All others stayed equal to the last bit (`src/tools/me/drift.py`). The part for the
standing foot of a kick alone (0x1406FD740) changed nothing in 60 frames. Longer scenes (B-11b, above) show more: outfield players up to 5 cm off beside a dribble or skill move, and 1.37 m in one case after the ball had met a foot 3 cm elsewhere. It stays out of slice B as a known limit (ME-B6); goalkeepers and the contacts of the limbs will need it.
