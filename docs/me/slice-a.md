# Slice A: ball contacts (M1) and kicks (M2)

Approved by the user on 2026-12-24 (decision 31 in `README.md`), in parallel with S1d. Track C. Goal: a shot or free kick with the original's flight, error and bounce on an empty pitch, computed by portable code only.
Accepted by the user on 2026-12-25 within its scope and limits, merged into master the same day. Criteria against the final evidence: `slice-a-report.md`.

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
| Contacts with goals, boards, flags, bodies | `ball_contacts` | 1,300 frames, 1,000 more with a holder set before the call | 47 of 47 |
| Set pieces: launch, spin, error | `set_piece`, `match_random` | 5,450 | 50 of 50 |
| Rise limits of a movement | `kick_motion` | 3,800 recorded, 1,400 more | numbers: 136 of 155 |
| Zone of a kick | `kick_motion` | 2,400 | with the line above |
| Speed limits of a kick | `kick_speed` | 3,800 recorded, 5,900 more | numbers: 311 of 337 |
| Spin of a kick | `kick_spin` | 3,800 recorded, 2,600 more | numbers: 285 of 328 |
| Shot in open play | `shot` | 3,300 recorded, 6,000 more | numbers: 197 of 221 |
| Ability of a kick, pressure on it | `kick_ability` | 1,200 and 2,400 recorded; 10,400 and 7,800 compared in all | numbers: 76 of 84 |
| Size of the error | `kick_error_size` | 2,400 recorded; 6,500 in all | numbers: 791 of 860 |
| Error of a kick, limits after it, last touch of a movement | `kick_error` | 2,400 of each recorded; the limits 4,100 in all | numbers: 203 of 255 |
| Contact of foot and ball, limit of the offset | `foot_contact` | 1,200 and 2,400 recorded; 2,400 and 7,900 in all | numbers: 115 of 123 |
| What stands in the way of a pass (four rules) | `passing_lanes` | 13,200 of each recorded | numbers: 78 of 108 |
| Pass along the ground, its rise, the speed at the receiver | `ground_pass` | 3,300, 3,600 and 3,600 recorded | numbers: 254 of 309 |
| Lofted pass, cross | `lofted_pass` | 3,300 of each recorded | numbers: 123 of 140 |
| Through pass, clearance, short push | `through_pass` | 3,300 of each recorded | numbers: 101 of 113 |
| Chip shot | `shot` | 3,300 recorded | with the shot: 219 of 245 |
| Penalty, throw-in, kick-off, goal kick, ball at rest, free kick at a height | `restart_kicks` | 3,300 of each recorded | numbers: 86 of 95 |
| Set-up of a restart: error of the target, stick to lift and curl | `restart_aim` | 5,000 recorded | 17 of 17 faults noticed; numbers: 83 of 85 |
| **The whole step at the ball**: choice, own next touch, solver, error | `kick_choice` | 1,800 choices and 1,800 kicks recorded, all 24 actions that kick; 2 kicks of running matches (a clearance and a throw-in) | 27 of 28 faults noticed; numbers in the choice: 10 of 19 |
| The net | `goal_net` | 6,200 | 13 of 13 faults noticed; numbers: 787 of 1,259 (the face tables; rarely hit faces go unnoticed) |
| Goal line: pitch, in the goal or beside it, and the net after it | `ball_frame` | 3,800 | with the line below |
| **End of the ball's frame**: who holds the ball, touches, scenes, new path, report | `ball_frame` | 960 whole ends of a frame, 1,900 reports | 21 of 21 faults noticed; numbers: 23 of 51, the rest are starting values and limits at 0 |
| **The whole frame of the ball**: published path, one step, obstacles, contacts, goal line, holder, touches, new path, report | `match_frame` | 208 frames of seven images, see "Whole frames"; 1,232,990 recorded frames, see "The ball of recorded matches" | see "The ball of recorded matches" |

"Numbers" is a stricter check: every number in the source is changed on its own (2 percent, or 1 for a whole number) and the replay must notice it. The changes that go unnoticed were read one by one. Most cannot matter: starting values that are
always overwritten, limits at exactly 0, labels of kick types whose table rows are equal, integer rounding that hides the change. These real cases were not reached by any made-up call: the movement 2617 in zone 15, a lofted pass by a player who stands within 6 cm of the
3 m limit of a cross, and a ball between 24.5 and 25 km/h in the speed class rule.

For the kick error the unnoticed changes are of the same kinds. In the rules about the way of a pass they are thresholds that a change of 2 percent seldom crosses (4 percent and 64 percent of the way, 13 m, 0.7 of a speed).

### Which kick an action leads to

At the moment of contact the original does six things for the player (0x1406EDCE0): it sets up the command of a restart (0x1406E3210), asks the running state for a kick of its own, chooses a kick by the kind of action (`AnimePlayer_FillKickRecord`, 0x1406E47A0; kind at +2744,
method at 40) and the kind of aim (byte +9305), notes both, solves the kick, and lets the running state spoil it (`Kick_SolveAndApplyError`, 0x1406E2EA0). The ball then takes the result as a given velocity and spin. Confirmed by reading; the ported kicks also by comparison.

| Action | Aim | Kick | State |
|---|---|---|---|
| 9, 31, 37, 41, 51, 64 | any but 24 and 28 | pass along the ground 0x140819200, record kind 1 | ported |
| the same | 24 | through pass 0x14081B950, kind 2 | ported |
| the same | 28 | a short push 0x14081B7B0 | ported |
| 8, 42 | any but 19, 21 and 97 | lofted pass 0x140814640, kind 3 | ported |
| the same | 19, 97 | cross 0x14080FA80, kind 3 | ported |
| the same | 21 | clearance 0x140810010, kind 4 | ported |
| 10, 43 | any but 93, command +330 is 2 | chip shot 0x140817AF0, kind 5 | ported |
| the same | any other but 93 | shot 0x1408183C0, kind 5 | ported |
| 32, 38, 50 with power; 33, 39; 10 and 43 with aim 93 | | set piece 0x140816DB0 | ported |
| 32, 38, 50 without power | | as 8 and 42 | ported |
| 33, 39 when no user steers one of the two takers and the aim has a height | | the same, solved for speed and height 0x140810510 | ported |
| 63 | | goal kick 0x140810840; without power the distance decides (0x1408101D0) | ported |
| 54 | | penalty 0x140815BE0, chipped 0x140815960 | ported |
| 27, 28 | | throw-in 0x14081C640 | ported |
| 25 | | first touch of 6 to 10 km/h 0x1408145B0, the kick-off | ported |
| 40 | | the ball stays where it is 0x140816C80, kind 17 | ported |
| 11 | | slide tackle 0x14081B360 | not ported, with the tackles (slice C) |
| 56 to 61, 65, 66, 68 | | goalkeeper: catch 0x140813010, punch 0x140815E00, deflect, scoop, block 0x1408108C0, snap under 0x140813330, punt 0x140816590, throw 0x140813C10, drop 0x140810650 | not ported, with the goalkeeper |
| 18 | | dribbling: the state makes its own record (0x1407D74A0), kinds 6 and 7 | not ported, slice B |

The number of the action is also the number of the state. The program holds the class name of every state (**confirmed**), so the meaning of the actions is known: 1 ResetIdle, 2 Move, 3 StepMove, 4 Dribble, 5 SlideDribble, 6 DribbleStepMove, 7 Trap,
8 to 10 Kick (air pass, ground pass, shot), 11 and 12 Sliding, 13 Tackle, 14 Block, 15 Dive, 16 Stagger, 17 FallDown, 18 Feint, 19 and 20 Reaction, 21 Dodge, 22 to 25 Kickoff (KickerLoop, Receiver, Other, Kicker), 26 to 28 Throwin (Loop, Normal, Long),
29 SeamlessThrowin, 30 FreeKickLoop, 31 to 33 and 37 to 39 FreeKick, 34 to 36 FreeKick2nd (Loop, Cede, PassToKicker), 40 QuickRestartReady, 41 to 43 QuickRestartKick, 44 to 48 Wall (Loop, Jump, NotJump, RunOut, NotRunOut), 49 CornerKickLoop,
50 and 51 CornerKick, 52 PostManLoop, 53 PenaltyKickLoop, 54 PenaltyKick, 56 to 61 goalkeeper (Catch, Punch, Deflect, SnapUnder, ScoopOut, Block), 62 GoalKickStandby, 63 GoalKickLongPass, 64 GoalKickShortPass, 65 to 71 goalkeeper (PuntKick, Throw, SeeOff,
DropBall, PickupBall, BodyFeint, PreSaving), 72 Jostle, 73 GoalMove, 74 to 76 Demo, 79 OutofPlay, 80 to 83 InplayDemo, 84 to 86 GoalEvent, 87 Injury, 88 ComeBack, 89 PKDemo, 90 and 91 Linesman, 92 Judge, 93 AnimeDataDriven.
The order in each group of three free or quick kicks is pass, high ball, shot (by the kick they lead to).

The original also has a shot at a team mate (0x140818F40). It can never happen: it asks for a receiver in the player's record, and the match empties every record at the start of the frame (0x14058F0F0; seen for all 22 players in three frames). It is
not part of the port.

**Two findings about the whole step.** Every kick draws one number from the player's generator to decide a foot for later (byte +14140): the weak foot with up to about 25 in 100 by its usage. And four words of the ball's note, open until now, say how far
the kick went from its plan: degrees of direction, degrees of rise, metres per frame, and where the foot met the ball.

**The set-up of a restart** scatters the target of penalties, and of free kicks, corners and quick kicks without power, by place kicking, finishing (penalties only), distance, a level of the team and two skills; with power the stick gives lift and curl.
The rules are in `findings.md` ("The error of a penalty", "High free kicks of the computer"). The level is a number of the team data (+41620, in hundredths, 5 and 2 in the exhibition images); what sets it is open.

Which state spoils its kicks how (read from the 94 state objects of a running match):

| State | Record of its own | Error |
|---|---|---|
| 8, 9, 10 | 0x1407198E0: a movement with several touches plays the ball to its own next touch first (kind 7) | the foot's, 0x140717C50 (ported) |
| 22 to 55 and 62 | none (36: 0x14073DD60) | the set piece's, 0x140731D80 (ported) |
| 18 | 0x1407D74A0 | its own, 0x1407D6DA0 |
| 65 | 0x14074A2A0 | its own, 0x14074A250 |
| 4, 5, 7, 11 to 13, 56 to 61, 72, 89, 93 | one each | none |
| all others | none | none |

Earlier labels were wrong and are corrected: record kind 2 is the through pass (not a clearance), kind 4 the clearance (not a header). Headers have no kind of their own: every kind can be played with the head, the kick type decides.
The third value of the loft (byte +329 of the command) is the high kick in passes, crosses and set pieces alike; the set piece port called it low.

### Order of a frame for the ball

Watched in a running match (confirmed): publish the path of the last frame (0x1404335B0); empty the kick records (0x14058F0F0); advance the ball one step along the path (0x140424BC0 with 0x140870E90); hand its place to the physics engine and let that find contacts (0x1408724A0,
0x141B985A0); the players' kicks, which still read the published path (0x1406EDCE0); contacts (0x14086D6F0); the end of the step (0x140424D70), which looks at goal line and net (0x140425E20) and then decides whether touches, holder, scenes, new path and report (0x140425A90) follow; picture and sound (0x1404258A0).

Whether they follow depends on the step of the match (match information +4528, **confirmed** by the machine code and by recordings of every kind of restart): 20 to 22 is play, 22 in the running game; 3 puts the ball on its new place; 1 lets the last part of play run out:
there the original forgets where the ball will land and goes on only when a scene moves the ball or the match is stopped. In all other steps, the way to a restart, the end runs only for a scene that moves the ball. So during a restart nobody can touch the ball, and it keeps the
path it had. The contacts end with "nobody has the ball" in every frame (0x14086F870 and 0x14086F88D write 0 to the ball's +668); the end of the frame then says who has it. In the steps between two parts of play the 0 stays.

### Whole frames

`match_frame.h` joins the parts in the order above on one `MatchState`: `begin_frame`, then the kicks of the players, then `finish_ball_frame`. The check (`port_check.py frames`) gives the port the ball and its path as they were at the start of a frame of a running
match, and what the players and the match give to the ball in that frame. At the start of the next frame ball and path must be equal to the original's in every byte. Because the next frame starts from the same bytes, equal frames in a row mean that the port carries
the ball by itself (A-9); only the players come from the original. Left out by name: how worn the ball looks and how long it was played with (0x140873BA0), which only the picture uses.

Contacts are given by the original here; the search for them has its own section below.

The next frame must start with equal bytes. Result: 0 differences in 208 frames.

| Match | Frames as they were | Frames with a forced step |
|---|---|---|
| header (k21) | 31 | |
| volley (k22) | 24 | 18 |
| throw-in (k99) | 23 | 27 |
| corner (k18) | 19 | |
| goal kick (k98) | 19 | 18 |
| free kick (k25) | | 18 |
| ball at rest in the hands (s5) | | 11 |

"Forced" means that the check puts the match into another step for the ball's part of each frame: last part of play runs out, ball on its new place, on the way to a restart, play, and the match stopped in two of them. The images themselves are all in play, so without this the rules of a restart would be untested here.

Two rules of the original showed only in the forced steps, both confirmed in the running original and ported:

- Right after its step the ball learns whether a player still had it in his hands at the end of the last frame (0x1408724A0 writes +659). A ball at rest there gets a path of 250 equal points; otherwise the path is computed. The place in the hands therefore belongs to the match state (`HeldBall`).
- The rotation of the ball is rounded to length 1 while the ball is drawn (0x14086D570), and the next frame goes on from the rounded value. So the picture changes the last digits of the simulation: no rounding when the end of the frame does not run, when the ball is put on its new place
  (step 3), or when the ball is hidden (match information +6015, or the byte +10536 of the published path).

### The port inside the original (A-8)

`port_check.py swap` runs the frames of a running match in the emulator and lets the port take the place of the original functions: start of the ball's frame, its step, contacts, goal line, end of the frame, set-up of a restart and choice of the kick. The kick
itself also needs values that the original works out on the way, so it is compared and not replaced. Afterwards the match is compared with the recording of the unchanged game.

| Match | Frames with the port | Calls replaced | Against the original offline | Against the recording of the game |
|---|---|---|---|---|
| throw-in (k99) | 24 | 123 | 25 frames, no difference | 22 frames, no difference |
| volley (k22) | 76 | 383 | 77 frames, no difference | 53 frames, no difference |
| goal kick (k98) | 84 | 423 | 85 frames, no difference | 77 frames, no difference |
| corner, then a shot in open play (k18) | 195 | 981 | 141 frames, no difference | 195 frames; 4 differ in one frame only: the frame of the image, and 2200, 2259 and 2335, which the recorder read in the middle of a step |
| header (k21) | 35 | 178 | 36 frames, no difference | 36 frames, no difference |
| free kick (k25) | 100 | 503 | 101 frames, no difference | 101 frames, no difference |

285 areas of memory are compared in each frame: ball, path, players, their movements and generators, match information. The kick lies inside each stretch. So the port can carry the ball of a running match, with players, animations and rules of the original around it,
and nothing in the match notices. A replaced call is not compared by itself; the frames are the evidence. **Correction of 2026-12-25:** the tool printed "0 with a difference" for every replaced call, and earlier versions of this table and an earlier report quoted that as a result. It was empty,
because nothing had been compared. The tool now says so, and only the frame columns count.
The comparison can fail: with one number of the air resistance changed in its seventh digit, the same header run (k21, 35 frames) differs from frame 1153 on, the frame in which the headed ball gets its new path, and one frame later in all players. Without a new path nothing uses that number, so shorter
runs of k99 and k22 did not show it.

### The ball of recorded matches (A-9)

`ball_follow.py` gives the port the kick records that the game wrote for its 22 players, frame by frame, and lets it carry the ball by itself: flight, bounces, rolling, goals, net, boards, two players at the ball, the new path. After every frame the port's ball is
compared with the recorded one in every byte that both have (25 groups of fields). None of the eight matches recorded at night (`night1`) was used while developing.

38 recordings, from a thousand frames to complete matches, two of them in the rain. Some repeat the same match on purpose (the experiments with equal start numbers), and a ball that lies still gives the same bytes again. So the numbers below are frames, not independent
cases: 846,625 different states of the ball in 1,334,559 recorded frames, 13,970 different ones of 18,616 with a kick or touch, 29 recordings with a match of their own.

| Frames | Result |
|---|---|
| 1,073,330 | free flight, bouncing, rolling or at rest: equal |
| 14,998 | with a kick or touch: equal; in 105 frames of the recordings two or more players were at the ball |
| 1,739 | goal frame, net or boards touched: equal |
| 27,713 | in the hands of a player: equal, with the place of the hands as input |
| 115,210 | placed by a scene or restart: equal, with the place as input |
| **1,232,990** | **equal in all** |
| 0 | different without a known reason |

Counted apart, and never as equal:

| Frames | Reason |
|---|---|
| 3,034 | contact with a body or a corner flag: recordings do not hold these contacts; the port takes the recorded ball and goes on |
| 319 | goal, net, boards or stands met: 255 within 1 mm, 13 farther off (one by 20 cm, the others up to 22 mm), 51 met by one side only. 50 of the 51 are in the stands, where the ball rolls uphill and place and speed stay equal. The search for obstacles is behavioural, see below |
| 3,689 | the recorder read the memory too late, in the middle of a frame, or left a frame out |
| 95,342 | after one of these: the port waits until the game makes a new path, because a recording holds only the end of the current one |

The longest stretch in which the port needed no help is 2,628 frames, 49 seconds. In about one frame in fourteen the recorded rotation was read before or after its rounding, so its last digit is compared with a tolerance; nothing else has one.

This check found two gaps in the port that the made-up calls had not shown, both now ported: the end of the frame that waits during a restart, and the contacts that clear the holder of the ball. The made-up contacts had started after the original had
cleared it.

Test: `ball_follow` (one match with goals, 5 seconds). It can fail: 12 of 14 deliberate faults in the frame of the ball are noticed there. The other two (landings kept in step 1, end of the frame waiting in step 3)
are noticed by the whole frames with forced steps, which in turn cannot see two of the others; together 19 of 20 with five more faults. The twentieth, two obstacles met in one frame taken in the other order, needs all 38 recordings: with the wrong order two frames fewer are equal, and none more.

The recordings of the 100 penalties (`pen1_01`) hold no frames and are not part of this.

### One state (A-10)

`MatchState` is plain values without pointers or padding. The test `match_state` plays 240 frames with kicks, bounces and boards from one snapshot: the same checksum in every frame, also with another match running in between and after the snapshot is put back in the middle.
A counter or a place kept outside the state makes it fail (both tried).

### Search for obstacles

The original leaves the search to the fox engine's physics (`fox::ph`, `fox::geo`). The ball's body moves on a straight line from its last place to the ball's new place, and what it touches on the way is reported in the same frame. The shapes are data files of the game
(`.geom`): two goals of faces with four corners, the boards, the stands. `ball_collision` does the same in portable code and `formats/geom` reads the files.

How the original chooses (read, then settled with recorded calls of the original: 300 movements of the ball around post, bar, their joint, rear frame, boards and wall, with every inner step):

1. A face counts when the ball is in front of it and reaches it within the frame. For this first look the ball is 1 cm larger than it is.
2. The faces are sorted by the way until the ball touches them. A face that is touched at the start comes first, by depth. Equal faces keep the order of the file. The nearest 32 of one body stay.
3. Four faces in that order form a group. For each face a Gilbert-Johnson-Keerthi search with a ball of 0.9 times the radius finds whether it is met at all and halves the way eight times; a walk in steps of 2/256 of the way with the full ball
   makes the time exact.
4. At the earliest time of the group (or at the start, when no face is met) the first face in order that the full ball touches is reported. Each group gives at most one contact, so a round post gives two or three.

Criterion, written before the comparison: the contacts of a movement are the same in number, order, face and place (0.1 mm). Below 100 percent the module keeps the label *behavioural*.

| Movements | equal to 0.1 mm | same faces in the same order |
|---|---|---|
| 300 | 272 | 297 |

The rules alone reproduce the recorded sort keys (1,685 of 1,685 calls at the post) and, from the same inputs, the answers of the inner search (4,122 of 4,130). Test: `ball_collision`, which fails when one of the two numbers in the table gets smaller; it notices 18 of 18 deliberate faults (`faults.py search`).

Limits: the ball that the physics engine moves turns, which changes the last bits of the inner search; now and then one halving goes the other way, and the contact is found some steps of 1/256 earlier or later (up to 8 cm along a post in a frame of 66 cm). After a
contact the physics engine lets its own ball bounce until the match steers it back; the port starts the next search from the ball's own place. Which boards and stands belong to a stadium is not studied; the file names used here come from one running match. Contacts with
players and corner flags are inputs until the players are ported.

### One kick from a text file (A-12)

`pes_host --data <the game's Data folder> --kick docs/me/kick-example.txt` plays one kick with portable code only: tuning values and goals from the user's own game files, one player, the empty pitch, one line of output for each frame. The example is a shot from 18 m that goes in
at 80 km/h and falls down the net. Shots, passes, high balls, free kicks, penalties and throw-ins were tried. A kind of kick that is not ported ends with an error.

### Limits and findings of goal line, net and the end of the frame

- The ball feels a net of its own, not the cloth on the screen: 48 faces inside and 32 outside, given in percent of the goal's size (`match::GoalnetFilm`, tables 0x1434465F0 and 0x1434472D0). Mesh, cords and the rope on the ground answer differently. Two faces of the original push to the wrong side; the port keeps them.
- Whether the ball is in the goal is judged once, at the place where its way crosses the line, and stays until the ball is back on the pitch.
- The ball is out only when the whole ball has crossed the line.
- For a ball that hits the net from outside, the original compares the ball's place with its speed to name the part of the net. The name is often wrong; it changes nothing but the label.
- The first player whose kick record says so holds the ball. A player attaches the ball to his hands for a throw-in; the ball then follows the place given by the player.
- Not ported: which scene or restart places the ball, and what moves the match from one step to the next. They belong to the match state and the scenes of later slices and are inputs here.
- Not studied: an outside force on the ball (`BallExternalForceRef`), who sets the ball's motion by message 20.

### Limits and findings of the passes

- The names of the tuning values are the game's own, from the sections `grounderpass.o`, `flypass.o` and `centering.o`. The code that loads `centering.o` lies in a part of the program that may not be run; the port reads the section from the file, and the crosses come out equal with it.
- A user's lofted pass goes ahead of the receiver: up to two seconds of his run, not faster than 22 km/h after half a second, not past the line of the goal area, and behind the opponents' last line when it would come down just in front of it.
- The skill of the low lofted pass works from 32 m on, when no opponent and no team mate stands in the way.
- A ground pass into the own goal mouth ends 3 m short.
- A through pass along the ground is made for a flight time that follows from the asked speed; one through the air uses the solver of the lofted pass with a rise of 22 to 42 degrees.
- The upper limit of the height of a ground pass (0.43 m) cannot be reached: a receiver on the pitch replaces the height by his own, without a receiver the power decides.
- Not part of the port: who gets the ball, the aim, the power and the loft. They are inputs.

### Limits and findings of the shot

- The game's own word for the chip shot is "loop". It leaves with 28 degrees and 40 to 80 km/h and is mixed (80 to 20) with a lob that comes down at half the goal's height, whatever the user aims at.

- The tuning values of the shot come from the section `shoot.o` of `constant_player.bin`: how far the power gauge reaches by distance to the goal (six steps of 5 m), for controlled and for normal shots. The field names are the game's own.
- Kick type 150 is the end mark of the type table. The original reads past its limit tables for it. The port carries the two values that the original finds there.
- The original has a defect for the movements 2474, 2477 and 2617 in zone 15: it takes the arc cosine of a number slightly above 1 and gets a spin that is not a number. The port keeps it. Later code of the original does not catch it: with such a spin written into a real shot the ball was at no place at all one frame later (2026-12-29). Whether play ever leads there is not known: these movements in that zone came only from made-up calls.
- Not part of the port: who decides to shoot, the target, the power and the asked bend. They are inputs.
- The facts that the shot asks other systems for (nearest pressing opponent, position of the kicking limb, part of a movement) are inputs too. The comparison takes them from the original's own functions.

### Limits and findings of the kick error

- The error falls on the last touch of a movement only. A movement can touch the ball up to five times (byte 1 of its description); the touches before go exactly as planned.
- There are three ways to hit a ball badly (it was too fast, across the run, behind the body). Each of them also cancels a planned flight without spin (knuckle ball).
- A bad contact can cost the player his balance: he then goes on with another movement. The animation side chooses it; for the port it is an input. The recorded calls hold 28 such cases.
- Not ported because nothing in the kick depends on it: the rumble of the controller and the note of the intended path (0x1436F2720; who reads it is open).
- Two defects of the original are kept: a movement without any touch counts on (an unsigned comparison), and for a header across the run the lowest share of the error is not scaled by ability.
