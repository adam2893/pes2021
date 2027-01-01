# Slice C: an opponent and a goalkeeper (contacts of M3, M6, tackles of M8)

Draft of 2026-12-27, written while the last checks of slice B ran. Track C. Goal: one player against one defender, and a goalkeeper in goal, in portable code. Ported so far, on branch `worktree-me-slice-c`: the overlap of two trunks and the push, who staggers or falls and how, and what follows until he is on his feet again ("What is ported of C1"). Sizes and hours: `roadmap.md`, "Slices C to E in steps, with hours".

## What slice B taught for the order of work

Most of the last differences of slice B were decisions of the computer that act on a steered player, too. They are therefore read first, not last:

1. **Being led onto a pass** (request kind 5; 0x140514500 from 0x14094E0E0, seven strategies in 0x140945EC0; 18,079 instructions in the count, about 8,150 ran). It affects a third of all starts followed in the running game.
2. **What a player looks at and what his steps keep in view** (0x1409F4D40 with 0x140A01BE0, 22 kinds; 0x140515610). It turns the trunk, and the trunk decides about turns with the ball.
3. **How a defender stands** (rest of 0x1409F3930: styles 4 to 6).

## How two bodies meet (read on 2026-12-27; seen in five frames)

Scene: image s5, player 5 dribbles, opponent 21 comes from the side.

- **Order of a frame:** the records of the last frame are copied; everybody is judged by them; everybody acts and is posed; the physics finds the overlaps of the new poses; everybody is pushed; places are published.
- **The push** is 0x1408C48C0, after all players' own movement and before their places are published. Its parts: fixed things such as goals, nets and boards (0x1408C2760), other players (0x1408C31C0), contacts of his limbs (0x1408C3D10). **Confirmed** by reading.
- The physics engine only finds overlaps. **The trunk of each player is one capsule** at one joint. A push follows when two trunks overlap by more than a limit; limbs against a trunk set marks and do not push. **Confirmed** for the frames seen: overlap 0.29 m gave no push, 0.355 m gave 2.9 cm to each of the two.
- **Who gives way** (0x140A6D670): a table of seven by seven states; where it has no answer, a share is computed from both players' Physical Contact, their speeds between 5 and 13.5 km/h, and marks of their actions. (A further rule, for one player close behind the other, has two conditions that exclude each other; it never counts.) When one of the two owns the ball, the
  share is the other's strength divided by the sum of both strengths. **Confirmed**: the port gives the same bits in 3,000 made-up pairs.
- The direction of a push between opponents turns when it comes from the front half. With the ball's owner in it, a little to one side: at most 22.5 degrees, for a push that comes 45 degrees off. In the first five seconds of play, or in one phase of the match without a
  name yet, straight against the player's own run, or along with the other's. **Confirmed**: room, turning, share and the mean over up to three contacts give the same bits in 1,649 made-up situations (`contact_check.py pushes`).
- A push of one frame is at most the depth of the overlap minus 0.46 m, but never less than 10 km/h allow.
- In the scene the opponent begins a tackle (action 13) at 0.95 m, the first push comes at 0.55 m between the two places, and the player on the ball staggers (action 16) one frame later.
- The record of the contact (whom, which part, how deep, when) is kept for this frame and the one before and published with the player. The rules for staggering, falling, tackles and duels read it there.

- **How firmly a player stands and how much room he takes** (0x1406F6CE0) follow from his action: 0.25 m when he moves, 0.3 m when his task is one of four, 0.225 m with the ball, 0.175 m when he shields it, 0.405 m in a scene or a goalkeeper's action. Room is given up at once
  and comes back by 0.48 m a second. The seven kinds of standing are: usual, immovable, goalkeeper behind his line, official, plays the ball, tackles, shields. **Confirmed** (`contact_check.py stances`): 2,403 of 2,419 rows in seven scenes gave the same bits; the other 16 were one number
  written a hair too large, corrected since and repeated in the two scenes that had them (691 rows, 0 different).

**The overlap is recomputed.** The trunk is a capsule of 0.405 m radius around a line of 0.6 m, fixed to the belly's joint (offset 11.2, -0.5 and 0 cm, own rotation; the table is in the program). The overlap of two players is twice the radius minus the distance between the two lines. In five frames
of the scene all ten records of the two trunks agree within 0.1 mm (`ov.py`). **Confirmed** for this scene; place and direction of the capsules were taken from the original there. The port now places the capsule itself, from the clips (`trunk_at`): 194 rows of 40 frames, eight players. The joint is within 0.2 mm in 82 of 111 rows while one clip plays, at most 2.9 mm; during a change of clip up to
10 mm to the side or ahead, never in height. The cause of that shift is not known (probably one of the engine's layers for the lower body). Where he turns to see something the direction is off by up to 4.9 degrees, as slice B measured. This is **behavioural**; C-1 is not met yet in changes of clip. The arms and legs are capsules of the same kind (radius 4.75 to 9.5 cm).

**What this means for the port:** the general physics engine is not needed for contacts between players, only this small calculation and the place of the belly's joint.

## What is ported of C1

| Part | Original | Port | Fidelity | Made-up cases compared, 0 different |
|---|---|---|---|---|
| who gives way, how far | 0x140A6D670, 0x1408C31C0, 0x1408C48C0 | `body_push` | exact | 3,000 and 1,649 |
| how firmly he stands, how much room he takes | 0x1406F6CE0 | `body_push` (`footing_of`, `room_of`) | exact | 2,419 rows of seven scenes |
| does he notice a collision; nothing, stagger or fall: by the depth, the closing speed and nine rules that cancel it | 0x1408440F0, 0x140842D20 | `contact_judge` | exact | 46,500, of them 17,500 for "does he notice" |
| a hand, hold or leg of the nearest opponent without a collision | 0x140844CB0 | `contact_reach` | exact | 15,000 |
| what running shoulder to shoulder takes from his balance | 0x1406F9B70 | `contact_reach` | exact | 8,000 |
| which movement he staggers or falls with, how fast, where he turns to | 0x14072F3B0 | `stagger_start` | exact | 11,000 |
| whether what he does can be interrupted by it | 0x14072E840 with the kick's and slide's own rules | `player_move`, `player_kick` | exact | 15,000 |
| when he has recovered; leaving for a kick or a trap | 0x14072DD90, 0x14072DBD0, 0x14072E450 | `stagger_end` | exact | 15,000 |
| getting up, going on in prepared steps | 0x1406DE380, 0x1406DEED0, 0x14072C5C0 | `player_step_on`, `player_frame_stagger` | read only; the steps are shared with the kick, which was compared | not compared by itself |
| an opponent's hand in front of the belly slows the dribble; a runner close behind makes him stumble | 0x1407A5CC0, 0x1407B05F0, 0x1406F4E60 | `player_dribble_run` (`held_back`) | read only | not compared yet |
| does a ball that hits him throw him off balance; which part it met; does it leave from his hips | 0x140843E60, 0x1408440F0 | `contact_judge` (`staggers_from_ball`), `stagger_start`, `ball_contacts` (`at_hips`) | exact | 600 and 600 |
| what a touch counts as when the ball only met something | 0x140A17B30, 0x140A18690 | `match_frame` (`kind_of_contact`) | exact | all 3,800 combinations of part, action and limb |
| who keeps the ball after that | 0x140A19290 (second half), 0x140A6CE10 | `possession` (`loses_by_hit`) | exact | 1,000, more than half of them with such a touch |
| who runs into somebody is set back (below) | 0x1406E3D80, 0x1406E3CB0 | `body_push` (`set_back`) | exact but for one case (below) | 1,500 |
| the frame: everybody is judged by the last contact, acts, is pushed | 0x140933AD0, 0x1408C48C0 | `player_contacts` | behavioural (below) | two players followed, below |

**Set back by a contact (found on 29 December).** Beside the push there is a second rule. Whoever moves 0.1 m a frame or more (19.4 km/h) and meets somebody is set back by half of the way his pelvis has come in this frame, 10 km/h at most.
While the contact lasts his share of the push decides how much, and nothing of it applies to a dribble, a trap or a movement whose touch is still to come. Nobody sees him there: only his next step begins at that place, so he is slower for one frame, and a
duel that begins in it goes on from the slower step. Before, the port ran 5.1 cm too far in the first frame of such a contact. Not known to the port: a limb that was touched in the frame before without counting as a contact makes the rule apply at a lower speed, too.

**A ball that hits a player (29 December).** A shot of about 55 km/h or more that meets a trunk, a head or a thigh throws the man off his balance in the frame after it; a softer one only bounces off. Three made-up shots were given to the running original and followed
by the port (`l_sh_a` 90 km/h at a chest, `l_sh_b` 76 km/h at a thigh from the side, `l_sh_c` 47 km/h). In the first and the third everything about the man is equal: frame, clip, side, place, random draws. The ball leaves him about 3 cm per frame differently: the physics engine's own
bounce. In the second the port's man does **not** stagger, because the ball misses the edge of his hips by 1 mm: his hips were 9 mm too high, for want of the running form (below; ported since).

Every such touch is now noted, as in the original: kind 13 for a body that was only in the way, 10 to 12 for a leg that blocks, slides or tackles, 14 for the goal. Frame, kind and owner equal the original's in every frame of the three shots and of one slide (`l_sl_a`) in which the ball was the port's own.
The owner of the ball is judged by it at the start of the next frame. A leg that was meant to win the ball ends his ownership; a mere body does so too, unless the ball has hardly changed its speed or comes back to him.
Seen in the running original: in `l_cg_a` a dribbler's ball (32 km/h) meets the shin of the opponent in front of him; the bounce, the touch, the loss and the frame in which the dribbler begins to run without the ball are the same in both. So two players who run at each other head on
only push each other: the ball is nobody's before the bodies meet. In the next frame the original's dribbler shows a **reaction** (action 20, clip 2820): see "Surprised".
And a tackler whose body meets the ball in his first four frames runs on instead (0x14078CE90 asks who touched it last, not how).

Behavioural or left out:

- How far the joints of a player who is hit are carried off counts as the push itself. In the original the physics adds up to half of it in the frames after the first.
- Arms and hands that touch another body (0x1408C3D10), the referee and the goal frame: not ported.
- **Arms.** The original lays a second clip over the arms when an opponent is near (`layer_jostle_*`, chosen by 0x140809070, about 4,500 instructions): he reaches for him, holds him off. The rule that begins, chooses and ends that clip is ported (`arm_reach.h`; 0x14080D210) and equals the original in all 23,308 frames compared of 24,000 made up ones (`arm_check.py`, seeds 1 and 2): clip, side, seconds, end and random draws; after the package of 28 December another 1,940 of 2,000 did. The others are goalkeepers and cases the rule does not cover: a goalkeeper's own clips, gestures a decision asks for and the call after a long ball are not ported. 
  Since 28 December the rule runs in every player's frame and its clip moves the body: the belly by three tenths, chest, neck, head and arms entirely, as the mask `UBody` of the rig file says (`UBodyLArm`, `UBodyRArm` for one arm). In two recorded shoves
  (`du_a`, `an_a`) the arm begins in the same frame with the same clip as in the original. Mean distance from the original's joints, in 596 frames of six recordings in which the player's place is right (416 without and 180 with such a clip):

  | Joint | without, before | without, now | with, before | with, now |
  |---|---|---|---|---|
  | chest | 2.4 cm | 1.4 cm | 2.1 cm | 1.4 cm |
  | head | 10.0 cm | 4.0 cm | 8.6 cm | 4.7 cm |
  | hands | 10.6 and 11.2 cm | 5.0 and 5.4 cm | 10.8 and 12.3 cm | 4.7 and 4.8 cm |

  Known causes of the rest: the looks of neck and head are not ported (the share of the pelvis is, since 29 December), and the running form was not when this was measured (next point). The layer is laid over bone by bone, as in the original (29 December; see animation.md, rule 5).
- **Running form and wide stance (31 December; `running_form.h`, `anim::stand_wide`).** Every player has a form of his own to run and to dribble, one of five for the trunk and of ten for the arms (`RunningStyle`, live figures 56 to 59), and one
  player (number 840) has tables made for him alone. The original lays whole degrees in front of the clip: trunk, neck and head, both arms and both hands (layer `AnimModifyPlugin`). 0x1406F52C0 decides from the clip whether his own form shows, or how he
  runs on after a start or a turn, or one of two crouches while he watches an opponent; `PersonalizedData.bin` says it for all clips that the program does not name. 0x1406F6450 (trunk), 0x1406F0660 (left arm) and 0x1406F4E80 (right arm)
  then move the angles by 0.5 to 2.7 degrees a frame. The same function lowers the hips by up to 15 cm and sets the feet up to 15 cm further apart (`HumanModifyLowerIk`).
  **Exact** beside the original's function: `running_form_check.py`, 8,000 made-up cases, 0 different (angles within 0.0002 degrees, which is the way from radians and back). **Visible in play, and it decides duels:** in a recorded duel of 49 frames
  with the original's ragdoll switched off (`l_pr_norag`), both players now stay within 0.1 cm of the original up to the frame before the last (4.5 cm before), with the same clips and the same random draws in all but one frame.
  That the four figures come from the player's edit data is **probable**: the field was not followed.
- **Bones of his own (31 December).** Pelvis as the file has it, legs by the model's leg length (`Runner::body`), all above the pelvis by his height: that is exact for neck and collars of all 22 players of the match image. Chest, head, shoulders and upper
  arms differ from player to player by up to 9 percent (`Proportions`): his build in the edit data, **probable**. The rule from the edit data to these lengths is **not read**; the port takes the lengths as given and has the usual ones without them, which puts
  chest and hands up to about 2 cm off. With the 22 players' own lengths (`contact_follow.py bones`) belly, chest and hands of both players of `l_pr_norag` are where the original has them to the centimetre in nearly all frames.
  The head stays 2 to 3 cm off: the looks of neck and head are not ported.
- **Lean of the whole body (31 December).** In a curve the original leans pelvis and legs as well as the belly (`HumanSlantIk`, 0x141B29550); until now the port leaned only the belly. `anim::lean` turns the pelvis, holds the outer
  leg back by 19 percent, lowers the hips a little and keeps that foot out of the ground. **Confirmed** by reading and by a recording (`l_pr_near`, player 21 in a curve, frames 20 to 24): his feet were 3 to 5 cm off and are now 0.1 cm off.
- **An arm clip shows one frame late** when it begins while two clips still fade into each other: the original lays it on before it moves him, the port after. Place 2 mm off in that frame and up to 5 mm later (**confirmed**: without that clip the original's place is the port's). Open, small.
- The dodge, tackling and the duel (action 72): see their own parts.
- **A duel in a player's frame (28 December).** Compared with a recorded shove (`du_a`, two duels of player 21, started from the original's state in the frame before each): the duel begins in the same frame with the same step and ends in the same frame, both times.
  The first has another number of the same leaning clip (3841 for 3843; the draw differs). In the second his first step was 5.1 cm longer than the original's: he is set back by the contact (above; found on 29 December). What the comparison corrected:
  - what a rule calls his *work* is the number of the task his decision gives him, not the number of his action. The original's published value equals the first number of the order for all 22 players in four frames. For a steered player both numbers lead to the same rules, so slice B is not affected;
  - the direction kept with a player at +1600 is the way his last contact pushed him, and the mark at +1633 says that he was in contact in the last frame. The rules compared by `duel_check.py` were right, their names were not;
  - the ball use (+60) of a player who dribbles is 13, as of one without the ball, in every recorded frame.
- **Missing beside it:** the dribbler of that shove staggers in the original in the same frame, pulled by the opponent's arm (cause 5). The arm is there now, but the pull does not come: from hand to chest it may be 0.39 m, the original has 0.36 and the port 0.43.
  The running form above was the known part of that difference (ported since). The stumble before it comes one frame late (frame 13 for 12).
- **Breaking away with the ball (28 December).** A player who shields the ball and has the way free plays it past the opponent (step 15, clips 753, 775 and 796: ahead, half and square to the side). Ported from 0x140780560 and 0x140776000 (a relocated ordinary body
  on the approved list): he goes to where the clip meets the ball and turns as he then stands; the ball leaves at 10 km/h that way, bent by up to 10 degrees towards the place he wants to go to. **Confirmed**: way, turn, last step and ball equal the original in
  4,500 made-up cases (`duel_check.py away`, seeds 1 to 3; the ball compared to 0.02 mm a frame, no difference). In 360 made-up meetings 82 breakaways begin and 70 reach the ball, which has to be within 0.3 m of the foot (0x1406DEB20). Not compared: a breakaway
  in a running match of the original; none is recorded. The port measures from where the clip has the foot, the original from the foot itself.
- The touch of a tackle now draws the player's next foot anew, as every touch does (0x1406E47A0).
- **Two inputs corrected (28 December).** What the rule for a contact without a collision called "time with the ball" are the frames since his last stagger; it was never filled, so no pull could happen. And the hand before the belly is measured over the ground
  (0x140A8F860), not in space.
- **Longer runs beside recordings (28 December).** Of 408 starts in 31 recordings of a steered player, 73 match the original's run to its end (44 at the end of slice B). 37 last longer than with slice B, 4 shorter (`scene_34592`, starts 65, 66, 112 and 113;
  they were already shorter before the arms).

**The duel's rules alone** (`src/tools/me/duel_check.py`, made-up pairs inside a frame of a match, after the last correction; in each row the last seeds):

| Mode | What | Compared | Different |
|---|---|---|---|
| `start` | may a duel begin | 1,200 | 0 |
| `may` | out of which action a duel may begin (0x14077C310) | 600 | 0 |
| `lets` | whether a kick lets go of him for a duel (0x140724820) | 1,500 | 0 |
| `begin` | with which step and movement | 1,698 (seeds 81 and 82) | 0 |
| `move` | the movement of a step | 700 | 0 |
| `run` | a frame of a running duel | 1,500 (31 December: 6,000 with the reaction time) | 0 |
| `hands` | where his hands go on the opponent he leans on (0x1406FBE30) | 1,500, of 2,762 hands 556 stay on him | 0 |

`begin` compares only the pairs in which somebody begins a duel: 40,000 tries gave those 1,698. The messages of the commits cf345523 and 2b4bbed3 name 3,000 and 1,200, which are tries; compared were 128 and 60.
The larger number found one fault: a ball that falls straight down. For the present frame the original measures the ball's speed in space, for later frames over the ground (0x140A57650).

**The hands (31 December, `duel_hands.h`).** Who leans on an opponent lays each hand on the nearest of seven places on his trunk that it can reach from the collar bone (0.6 m) and that lies in front of him on that side; it moves there at 3 km/h at most and is let go within 0.3 s. It is seen,
and it counts: an opponent's hands are among the points by which a leaning player decides whether he goes on. **Who leans on the owner of the ball** for more than two to four seconds, by the strength of both, brings him out of balance far more easily (the counter 0x140781440; the judge had the rule, the counter was missing).

**Out of which action (29 December).** Standing, running and looking at the ball: always. Out of a dribble or a trap: when the movement lets go of him, unless he comes from a duel or takes a ball that comes from behind and his touch is still to come; or with a ball that
lies still at his feet while he shields it. Out of a tackle, a kick or a trap: when it lets go of him and an opponent leans on him. Everybody else only out of the two clips that push an opponent aside. The port let a dodge lead into a duel and a tackle or kick never;
both were wrong. A kick in the air does not let go (`is_in_the_air`, "A kick that somebody spoils" below; the flag was first read as "shields the ball", which was wrong).

Placeholders in this part (register, section 10): the opponent has no mind of his own; "who of his team goes for the ball" is the nearest one; nobody is the player whom the team's plan names to cover (its entry 58), who gives way less.

**How often it matters.** 308 minutes of recorded open play hold 1,255 staggers and 145 falls, about 4.5 a minute. In at least a quarter of the staggers the nearest opponent staggers in the same moment.

**Two players followed at once** (`src/tools/me/contact_follow.py`; image s5, state s5_c60): the original gets a second user, so both players can be steered at each other; the port starts from its memory and gets the same requests.

| Scene | Dribbler | Opponent | Why it ends |
|---|---|---|---|
| c60 | 0.0 cm over 28 frames | 0.0 cm | the original begins a duel (not ported when this was measured) |
| b | 0.0 cm over 85 frames, 2.1 cm at 91 | 0.1 to 0.2 cm over 91 frames, through a contact of 12 frames whose depth agrees within 8 mm | end of the recording |
| a | at most 0.9 cm for 30 frames | 0.1 cm over 72 frames | the original stops with a trick (action 93, gap of slice B) |

A stagger that comes from the trunks alone has not been seen in a recorded scene yet; the scene test has them (300 random meetings: 170 touch, 1.7 seconds off the feet in the mean).

## From a defending button to an action (read, probable; for C2)

- The buttons become messages through one class each: slide 1, tackle 2, press 4 (with the sprint button as a mark), call a team mate to press 6 and 7, get in the way 17 to 19. Common condition: the ball is at most 1 m high and within 15 m.
- **Tackle** (0x140971990): request kind 49, action 13. He aims at the place the ball will have after as many frames as the chosen movement needs. If its owner touches it before that, he aims at the touch and on the way the owner will play it.
  **Which movement** (0x140791870, ported as `tackle_choice.h`): the state of the two decides which of eight kinds may be tried (holding on, shoulder, short shoulder, stepping in, from
  behind, usual, close by), each has its rows of the clip table for standing, walking and running, and the first movement that brings him to the ball in time is taken. None that does: the
  one that came closest is played and misses. Limits from the game's `tackle.o` section. 30,000 made-up pairs equal the original (`tackle_check.py`; places to 0.02 mm). Not covered: the
  variant without a request of the player (0x14078A640 with its last flag off).
- **Slide** (0x140973570, ported as `slide_aim.h` and `slide_choice.h`): action 11 or 12. Against a shot, pass or cross he aims at the point where the ball's line and his own meet, if it is 1 to 3 m away.
- A tackle that would come from behind is refused by the angle to the owner's front: 95 degrees and less the nearer he is, 135 or 157.5 with the matching skill or team instruction (0x1407902C0).
- After it he leaves by the clip's own first cancel; the ball's new speed follows from the clip's step and his own speed (0x14078B860).

## What is ported of C2: the standing tackle by button

| Part | Where | Checked against the original |
|---|---|---|
| The choice of a movement | `tackle_choice.h` | 36,000 made-up pairs with a ball that stays level, 0 different within 0.02 mm (about 0.3 percent in the last digit). With balls that rise and fall about 10 percent differed: the speed of the ball counts over the ground only. Corrected on 28 December; 6,000 such pairs, 0 different |
| What the foot gives the ball | `tackle_touch.h` | 12,000 made-up touches, 0 different |
| The movement itself: way to the ball, touch or miss, how he comes out of it | `player_frame_tackle.h` | beside the original in running frames, one missed tackle of 58 frames: same clip, same steps, the miss in the same frame, at most 0.5 cm and 0.0 degrees apart |
| The button: pressed twice within 12 frames | `player_frame.cpp` | read only |

- A tackle by button always begins at once, even when no movement brings him to the ball; then he misses. Nothing he asks for ends it, only a stagger or a fall does. While the
  buttons are pressed again a new tackle begins one frame after the last one.
- `practice_test` plays 32 tackles (four sides, four distances, against a standing and a running player). 4 win the ball, the rest miss or end in a collision; every scene goes on
  bit for bit after it was put back in the middle of the tackle. (Until 28 December it was 7: the port did not ask whether the foot is at the ball, the original does, 0x140787C00.
  The three were movements that hold on to the opponent with a hand.)
- Who has the ball after a tackle that met it: nobody, except after a short shoulder charge (kind 3), which gives it to the tackler (0x140A18810).
- **Unverified:** a tackle that meets the ball, beside the original in running frames.
- **Known differences, marked `shortcut:` in the code:** with a loose ball the opponent is the nearest one, the original keeps a list of its own; "won" does not look at the last
  three touches; the axis for the ball's spin goes from his place to the ball instead of from the shin.
- Tackles that nobody orders: see "A tackle that nobody orders". The ball that meets a limb: see "The ball meets bodies".

## What is ported of C2: the slide by button

| Part | Where | Checked against the original |
|---|---|---|
| Which slide: kind, movement, turn, place | `slide_choice.h` | 5,600 made-up pairs, 0 different within 0.02 mm |
| Where to, whether an opponent is at the ball, whether he means to keep it | `slide_aim.h` | 4,500 made-up situations, 0 different within 0.03 mm |
| What the foot gives the ball | `slide_touch.h` | 2,100 made-up touches, 0 different |
| The slide itself: way, touch or miss, getting up, straight on into steps | `player_frame_slide.h` | beside the original in running frames, four slides, 247 frames: see below |
| The button (17): one press, ball at most 1 m high and within 15 m | `player_frame.cpp` | read only |

- A slide by button always begins, as a tackle does. Action 12 instead of 11 means that he slides towards his own goal with no opponent at the ball and wants to keep it. The ball is
  nobody's after either (0x140A18810).
- The touch counts when the foot is within 22 cm of the ball. For that the port takes the point halfway between the foot and the clip's place of the ball, because half of the clip's
  offset is what the original adds to the joint; the offset's turn with the joint is missing (`shortcut:` in `player_body.cpp`).
- He gets up at the first point where the movement can be left if he is sent on, into the same prepared steps as after a kick; otherwise at the last one. One movement (4014) lasts 3.5 s.
- **Beside the original** (`contact_follow.py`, player 21 slides at player 5, who has the ball). The recorder starts the slide with the game's own setter of actions and the aim the
  game's own rule gives. The rule whether he may begin (0x140788070) ends in a relocated body that is not on the list of ordinary ones (`indirect_jmp`), so it is neither read nor run.
  The port uses the tackle's rule there: **probable**.

  | Scene | Slide | Result |
  |---|---|---|
  | a | 3206, 20 frames | same clip, at most 0.8 cm, 0.0 degrees |
  | b | 3206, up into 2997, 74 frames | same clips and steps in the same frames, at most 1.4 cm, 0.1 degrees; the victim falls a frame early, into the same clip (3965 mirrored) |
  | c | 3206, up into 2998, 74 frames | the same, at most 1.3 cm |
  | d | 3208, up into 2996, 60 frames | the victim falls a frame early (24 instead of 25), into the same clip; 118 of 120 player frames the same movement |

- In 600 random scenes with a runner 423 slides began, 90 met the ball, 290 brought the runner down and every one of them ended. All values stayed finite.
- **Unverified:** a slide that meets the ball, beside the original in running frames; slides that nobody asked for with a button (0x1407876C0's other callers), goalkeepers, a second slide
  straight after the first, wet pitches.

## What is ported of C2: pressing, the button held (29 December)

| Part | Original | Where | Made-up cases compared, 0 different |
|---|---|---|---|
| whom he presses, where he runs to meet him, how fast, when he only keeps his eyes on the ball | request 0x142634948 with 0x140962440, 0x140962AF0, 0x1409636D0, 0x140962250 | `press.h` | 1,600 |
| where the ball is played next | 0x1404626A0 | `next_play.h` | with the cases above, for a ball that somebody has |
| the step others expect of a player: one who stands or slows down is counted with the small step of standing | 0x140A6C6D0 | `pitch_math.h` (`expected_step`), `gait.h` | with `move`, `possession` and the cases above |

- **What the user gets:** he holds the button and the player comes at the man with the ball by himself, from the side that closes the way to the goal, faster with the sprint button, and goes into the duel when he is there. Before a man who stands with the ball he waits at
  0.6 m. A tackle still needs the button twice.
- **Beside the original** in three recorded scenes with the button held (`l_pr_far`, `l_pr_fast`, `l_pr_near` in `private-reference/me/port-c/`; the ball is the port's own):

  | Scene | Orders alike | The one who presses, mean and largest distance | The man with the ball |
  |---|---|---|---|
  | from afar, 65 frames | 64 | 1.4 and 1.7 cm, all of it from the first two frames (a step that settles from before the recording) | 0.0 and 0.7 cm |
  | sprinting, 65 frames, into a duel | 59 | 0.1 and 1.1 cm | 0.2 and 5.1 cm |
  | near, 49 frames, into a duel | 44 | 3.1 and 27.0 cm: from frame 32 another of six equal movements is drawn, because he meets the other one a frame earlier (2 to 4 mm) | 1.3 and 15.0 cm |

- **Placeholders and shortcuts** (register, section 10): whom the tactics name as the first at the ball (slice D, see "Where players meet the ball"); the slower steps of a tired player; a distance above 5 m of the setting `near`; the computer's own ways
  of closing in.
- `practice_test` presses from three sides, running and sprinting; every scene goes on bit for bit after it was put back in the middle of the duel.

### A tackle that nobody orders (31 December)

Who presses, runs at an opponent with the stick, or waits with an order to kick tackles by himself as soon as the ball is within reach and the moment is good. In the original this rule runs in every frame for every player, a user's as well as the computer's (0x14096F870).

| Part | Original | Where | Made-up cases compared, 0 different |
|---|---|---|---|
| whether he tackles, or waits, stays beside a man who runs to the ball, or rather takes the ball | 0x14096F870, 0x140970E40, 0x14096FDA0, 0x14096F9A0, 0x140971450, 0x1409F9600 | `self_tackle.h` | 12,000 |
| which movements such an order allows | 0x140791870 with the mark for pressing | `tackle_choice.h` (`tackle_check.py pressed`) | 1,500 |
| where he meets the ball, and whether an opponent is at it | 0x1405BEBD0, 0x140A50E00 | `slide_aim.h` | with the cases above |

- **Beside the original in running frames:** in three recorded scenes (`cx_a`, `pt_a`, `pt_b`) a player who presses tackles by himself. The port's begins in the same frame each time (95, 18 and 51 of the recordings) with the same movement, and is not more than 0.5 cm from the recorded place until the end of
  the scene. In a fourth scene (`pt_c`, two players side by side after the ball) neither tackles; both are equal in all 98 frames, random numbers included.
- **The dribbler who has lost the ball** then needs a moment: see "Surprised".
- **What a player knows of himself is one frame old,** as for everybody else: work, target and pace that these rules ask for are those of the last frame. Tackle, block, duel and the way of moving now do the same; no recorded scene changed by it.
- **Not there:** the slide that nobody orders (0x140971BA0; the computer's players, slice D); the hardest pressing of a team, which makes a destroyer bolder still (slice D); a player with a booking, who is never bold (slice E).

**Players beside the original in all recorded scenes** (29 December; both start from the original's memory once and then follow the buttons for the whole scene, the ball is the port's own; within 1 cm of the original's place):

| Scene | Frames | First player | Second player | What parts them |
|---|---|---|---|---|
| tackles `tk_a`, `tk_b` | 59, 99 | all | all | - |
| slides `sl_c`, `sl_d` | 89, 89 | 89, 77 | 68, 60 | in `sl_d` who is first at the ball (share of the push) |
| slides at a dribbler `sl_a`, `sl_b` | 23, 77 | 13, 13 | 23, 56 | the dribbler's step when he is slid at |
| shoves `cx_a`, `cx_b` | 99, 114 | 99 (since 30 December), 66 | 99, 114 | a run clip |
| duel `du_a` | 89 | 39 | 49 | the stumble one frame late |
| traps `trap_a`, `trap_b` | 49, 49 | 49, 49 | 0, 16 | the second player's start (3.8 cm in the first frames); his own orders |

## What is ported of C3: the goalkeeper's save (in work: he saves when he is told to, nobody tells him yet)

| Part | Original | Where | Made-up cases compared, 0 different |
|---|---|---|---|
| which movement fits a place of the ball, and how far his hands then stay from it | 0x14081FF70, table 0x14348DAC0 (448 rows) | `save_clips.h`, `save_table.cpp` | 36,000, 428 different movements |
| what he does before the dive: a step, a hop, a turn or nothing; how long and how far | 0x140745050, 0x14075E300, table 0x14348CB00 (48 rows) | `save_step.h` | 24,000, 41 different steps |
| 37 facts about the situation that the search asks for: how the ball comes, whether he has time, an opponent near him, a run to break off | 0x14074D000, 0x140753030 | `save_flags.cpp` | 19,500, 819 different sets of facts in 1,500 |
| where he turns to for the save, and by how much | 0x140752220, 0x140751C70 | `save_flags.cpp` | the same cases |
| how far to the side, how high and how far ahead the ball is, in the steps of the table | 0x1407515C0, 0x140752A40, 0x140771700 and its five sisters, 0x140751000 | `save_rules.cpp` | 11,000 |
| which side he dives to; whether he holds the ball, parries it or only touches it | 0x1407518C0 and four sisters; 0x140750B50, 0x140772350 | `save_rules.cpp` | the same cases |
| the whole search: looks once where he stands and once more after the step, tries the movements of his kind of save in the original's order, sets target, side and turn | 0x140769640, 0x140769FE0 | `save_search.cpp`, `save_choice.h` | 35,000, about 280 different movements in each 5,000; 60 in 100 cases end without one, in both; 99 lines in 100 of the search reached |
| how the chosen movement begins: play speed so that hands and ball meet, how far he turns in it, where that brings him, how far his hands are led up or down, whether he gets there and if not why; his skill for this kind of save | 0x1407601D0, 0x140759DC0, 0x140752C10, 0x140751FF0, 0x140752980 | `save_start.cpp`, `ball_reach.cpp` | 16,040 starts in seven seeds, 0 different; every line reached; about 45 in 100 reach the ball, in both |
| the save as an action, frame by frame: begin, step before the dive, movement, after the touch, getting up with the ball or without it, end | 0x14076ECB0, 0x14074AD00, 0x140755C50, 0x140757FB0, 0x14074DD30, 0x1407706A0, 0x140763560, 0x140761890, 0x14081FC20 | `player_frame_save.h` and its three files | not module by module: ten recorded shots, below |
| how hands are drawn to the ball in the last tenth of a second and let go of it | 0x140763D40, 0x14074E290; the bend itself 0x141B25970 | `save_hands.h`, `limb_lead.h`, `formats/anim/limb.h` | 2,800, distances equal to 0.02 mm; the misjudged height (from 0x14076ECB0) is read only |
| when and with which parts he plays the ball: from the beginning, near the touch of his movement, after it | 0x14076ECB0, 0x14075FC60, 0x1406EC430, 0x1406EE3D0 | `save_touch.h`, `ball_parts.h` | 11,000 (timing and nearness), 2,700 (what lets the ball through after a touch) |
| what of him the ball really meets, or how near it has to be; whether he holds it | 0x1406EDCE0, 0x1407536F0, 0x1406EF340 | `body_parts.h`, `player_frame_save.cpp` | the nearness: the same cases; the rest: ten recorded shots, below |
| where a ball goes that he parries, punches, scoops out, snaps up or blocks | 0x140813010, 0x140815E00, 0x1408108C0, 0x140813330 | `save_kick.h`, `save_kick_table.cpp` | 1,700; 98.8 lines in 100 reached |
| how the ball knocks an arm or the trunk back, an arm that is drawn in or stretched before the touch | 0x1407606F0, 0x140763FE0, 0x14074FE90, 0x140750020; the bend itself 0x141B17960 | `save_recoil.h`, `formats/anim/bends.h` | the bend compared with skeletons before and after the original; when it happens: the ten shots, below. Since 31 December also how he looks round after a shot that beat him |
| the whole of him goes up or down in flight so that his hands come to a ball higher or lower than the movement has them; the same for blocks and kicks in a jump | 0x141EB3830, 0x141EB3AF0, 0x141EB2450, 0x141EB3360 | `body_lift.h` | 8,000 frames of the running original |
| what takes him out of the movement after the touch or on the ground: a loose ball near him, an opponent who comes at him or runs into him, the post beside him | 0x140764AF0, 0x14075C320, 0x140764FA0, part of 0x140757FB0 | `save_rise.h` | 16,000; the way round the post by reading only |
| what he changes in a save that runs: aims anew at a ball that comes otherwise than he thought, scoops up a ball that slips, throws himself at the rebound (a second save out of the first), pulls out of a high ball when an opponent is about to run into him | 0x1407682E0, 0x140766190, 0x140766520, 0x140753180 with 0x140761060, 0x14074DAC0 | `save_change.h` | aims 30,900, second save 20,000, scoops 8,000, pulls out 15,000 (six of them a runner before the jump: rarely exercised) |
| which movement lets go of him for a save: another save, a fall, a stagger, a slide, bending down for the ball | 0x1407556C0, 0x140753AD0, 0x1407550E0 | `player_frame_save.cpp`, `save_trial.h` | 20,000 decisions, among them 1,100 with a ball that goes elsewhere than the save he is in |

- The names of the six ways to save (`SaveKind`) and of some flags (`SaveFlag`) are **probable**: read from how the rules use them.
- Left out, marked in the code: one switch of the constants (section 78, +48) that is 0 in the game's data and would leave out two groups of dives.
- **The whole save against the running original (29 December).** Ten made-up shots at the goalkeeper of `s5_c60` and its neighbours were recorded in the emulator from the shot to the frame in which he is on his feet again
  (`gs_*` in `port-c/scenes`): straight at him, low, far, near, high, hard, slow, wide, a lob and a cross. The port gets the original's state one frame before the save begins and then runs by itself on the original's ball.
  **Confirmed:** in all 557 frames of the ten saves his action, its step and his movement are the original's, so are play speed and the clip's time. His place differs by at most 3.4 cm (four shots stay below 1 cm, `far` and `cross` below 1 mm),
  his facing by at most 2.4 degrees. Joints, mean and greatest difference in centimetres:

  | | before the dive (68 frames) | in flight (189) | after the touch (300) |
  |---|---|---|---|
  | belly, chest | 1.6 / 9, 2.6 / 12 | 0.4 / 10, 0.5 / 10 | 0.0 / 0, 0.1 / 1 |
  | hands | 8.9 / 44 | 1.3 / 14 | 0.5 / 2 |
  | head | 6.3 / 26 | 1.9 / 10 | 2.4 / 8 |
  | feet | 6.0 / 22 | 3.3 / 18 | 0.4 / 7 |

  Before hands and recoil were ported the hands were 5.2 / 28 off in flight and 1.3 / 35 after the touch. Three causes are left: the port knows only the clips he plays when the save begins, not the look and the led feet he brings along (the
  first frames, all joints); the head does not follow the ball; and the ways a goalkeeper's feet are planted are
  missing (ME-B2; the 3 cm of his place come from there too). How he goes on after the save: next section but one.
- **The ball in the same ten shots, moved by the port itself (29 December).** The port gets one frame of the original and then moves goalkeeper and ball alone. In all ten the touch is in the original's frame, of its kind (caught or parried) and leaves the ball
  with the original's owner; the parts of him that play the ball or let it through are the original's in every frame of every save. How far the ball is off ten frames after a parry: `far` 0.0 cm, `hard` 0.2, `near` 2, `wide` 4, `high` up to 9;
  in the hands (`low`, `mid`) at most 2 cm. The rest comes from the hands' place at the touch: feet, look and planting, the three causes above.
- **Two mistakes that this comparison found.** The chest, the upper arms and a goalkeeper's forearms were 1, 0.8 and 3 cm away from the original's (they had been measured, now they are taken from the original's own table, which is the same for
  every player); and an arm that is led out of its reach stayed bent by 15 degrees, where the original stretches it straight. The legs do keep such a bend, in both. After that the parried ball of `far` went from 11.8 cm to 0.0. All parts of the coarse body are now within
  0.3 cm and 1 degree of the original's while he saves, except the head and feet that are being led.
- **After the save** he walks with the ball in his hands as the original does (`lob`, 77 frames; next section but one). How he sends it away: "The ball out of his hands" below. How he picks up a ball he has parried: "Coming out, running out, picking the ball up" below.
- **Where the ball sits in a hand** is a table of its own, `HoldData`: for a few movements the way from the wrist to the ball, zero for most. The first version of the port took the offset of the touch (`HitData`) instead and was 10 cm off.
- **What the comparison found that the checks of single modules could not** (they set the inputs themselves): "the way he goes" in the search is the direction of his trunk (+40), not of his next step; the "mean step" (0x141EB50B0) is the last step,
  the mean of the last ten (asked for 2 to 9) or of the last twenty (asked for 10 to 19), never of two; the last step of the glide before a dive is always half (the original tests the reach of the save *before* this one, which is empty; its own bug, kept); a speed that a rule sets holds for both clips of
  a crossfade; the turn to his target comes on top of the clip's own turn in the same frame; after the glide of getting up he passes into the clip's own steps in 6 sixtieths of a second.
- **He gives up a ball in his hands** (31 December, read only): more than a metre outside his penalty area, three metres behind the goal line, or ten seconds on his feet with it (0x1406EE3D0, 0x1406E5FC0).
- **Bending down for the ball counts as a save** where the original asks whether he may go for another one (group 0x200 of the actions, 69 as well as 56 to 61). A first reading of the port made an exception of it; 26 of 5,000 made-up decisions showed the mistake.
- **Two rare mistakes in the choice of a save** (31 December): the mark "his steps come first" is cleared once for all saves he tries in a frame, not before each of them, and a turn is taken from the angle brought into the full circle first, not after. Both showed
  only in a few of thousands of made-up situations. Since then 2,000 whole choices, 1,000 judgements of a shot, 2,000 searches for a way to save it and 743 frames before a shot are without a difference.
- **Changes in flight, the second save, the ground and the lift** (`save_change.h`, `save_rise.h`, `body_lift.h`) are compared rule by rule: 9,000 frames of what he changes in flight, 14,000 on the ground, 4,000 of the lift, 0 different. **Not covered:** none of the ten recorded saves changes in
  flight, so how these parts join in a running save is only tested in the port itself; and no scene has a kick at a ball in the air for the lift.
- **Not there yet:** a foot led to the ball (0x1407615E0) and the hips let down by 10 to 15 cm around the touch (0x140759C90, seen in all recorded saves), both without influence on the action, its frame and the owner of the ball in the ten recorded saves, where his place is up to 3.4 cm and a parried ball up to 9 cm off the original's (how much of that comes from these two is not measured on its own); a save out of his own kick, trap,
  dribble or tackle (slice D: he then plays as an outfield player); playing for time (needs the score, slice E), the penalty shoot-out (slice E). Who is first at the ball goes by the times of arrival since 30 December.
- **His hips against the movement** (31 December, `SaveCrouch` in `save_hands.h`): since then ported. They go down by 10 or 15 cm until the end of the step before the movement and come up again in the same time; not for a ball below the shins or straight at him.
  2,000 made-up frames, 0 different. In the one recorded save that uses it his belly is 1 to 4 cm from the original's place in the frames before the ball is met, before 9 to 15; the choice, frames and hands of the 17 recorded saves stay as they were.
  It shares the layer of the wide stance ("Running form and wide stance"): whichever of the two began it ends it. The running form's own bends are gone when the save is over, as in the original (0x14074D9E0).

## What is ported of C3: the goalkeeper's own way of moving (30 December)

A goalkeeper keeps his front to the play and goes in any direction: small steps, side steps, a run aside, a run backwards. He has clips of his own for it and a table of how they lead into each other;
the first rule below says in which frames he moves like everybody else instead. In the match he moves like this now, before a save and after it, with the ball in his hands too.

| Part | Original | Where |
|---|---|---|
| when he moves like this at all, and when he ends an ordinary step first | 0x140708750 | `keeper_move.cpp` |
| the way and the gait he goes in next, and the clip for them | 0x14070C6F0 | `keeper_move_next.cpp` |
| goes on, joins another gait, sets off, turns back, turns on the spot, stops | 0x14070AB60 | `keeper_move_start.cpp` |
| the clip that joins two ways and gaits, out of 678 links | 0x140708FA0, table 0x143484B90 | `keeper_move_link.cpp`, `keeper_move_tables.cpp` |
| whether his feet allow the change, from which moment on, how fast it fades in, how long it is kept | 0x14070F990, tables 0x14345C550 and 0x143484110 | `keeper_move_change.cpp`, `keeper_move_feet.cpp` |
| the frame as a whole: pace, turn, step | 0x140714AD0 | `keeper_move.cpp` |
| what he sees of the match, and what he keeps from frame to frame | 0x1406B8340 | `player_frame_keeper.cpp` |

- **Confirmed, rules alone:** 42,000 made-up frames in six states of the match, 0 different (`keeper_move_check.py`; everything he keeps, random numbers included, and what the frame asks of his body); 253 to 266 different clips in each 6,000.
- **Confirmed, in the running match:** the port gets one frame of the original and then moves him by itself, with the original's requests and ball. Compared are all frames in which he only moves:

  | Scene | Frames | Same movement and clip | Place at most |
  |---|---|---|---|
  | `gs_cross` before the cross | 96 | 96 | 0.4 cm |
  | `gs_lob` before the save and after it, ball in his hands | 77 | 77 | 0.6 cm |
  | `gs_slow` before, between and after | 59 | 59 | 0.8 cm |
  | seven more shots | 26 | 26 | 0.4 cm |
  | `gk_fk`, a real free kick of a recorded match, from its kick on | 15 | 15 | 0.0 cm; 2.7 cm in the dive that follows |
  | `gk_fk` from the first frame, during the wait for the kick | 126 | 66 | another clip of standing in two stretches |

- **Why the last row differs:** during a restart the port does not know yet who plays the ball next and where (slice E), and a goalkeeper chooses his way of standing by that.
- **A mistake of the port that this comparison found.** When a player gets up with the ball, he turns by an amount that follows from his mean speed. The original asks for the mean of "10" frames and gets twenty (0x141EB50B0 rounds up to tens after adding one
  ten), the port took ten. Seventeen of seventeen frames give twenty. The same request stands in the block of a kick at five places (where he will be soon, how far a dive carries him): there the rules had been compared with the right
  number, but the running match handed them the wrong one. Both are corrected; `PlayerBody` keeps twenty steps.
- **Not there yet,** marked `shortcut:` in `player_frame_keeper.cpp`: when an opponent will reach the ball (slice D), a planned way of more than one point, who takes a restart (slice E). Without a mark in the code, because it belongs to other parts: how his feet are planted while he moves
  (0x1407132D0 and the ways 12 and 17 of 0x1406CBB40, with ME-B2), gestures of the upper body.

## What is ported of C4: which saves are possible, and which one he chooses (30 December)

Before a goalkeeper decides, the original tries every kind of save against every point of the ball's flight, once per frame: would he get there, with which movement, is somebody else there first, and is it better to wait.
The movements themselves are those of C3; new are the try without doing it, and the judge that runs the tries.

| Part | Original | Where |
|---|---|---|
| one save tried at one point of the flight: possible or not and why, frames to spare, where the ball would go | 0x140753FC0 | `save_trial.cpp` |
| the look along the flight: catch, parry or scoop out, punch | 0x140582E10 with 0x140581D40, 0x140583EB0, 0x140584480, 0x140587100 | `save_judge.cpp` |
| which points are not worth a try | 0x1405912D0 | the same |
| whether somebody else is in the way or at the ball first: in a given frame, or anywhere on the ball's way to him | 0x140508600 | the same |
| where the ball is, seen from him, and what forbids the hands there | 0x1406F9350 | the same |
| which of the ways he takes, or whether he clears, blocks, tackles, picks up or sees off | 0x142112A50, 0x142113390 (somebody has the ball), 0x1421139A0 (nobody has it) | `save_decision.cpp` |
| the single questions: a catch planned for a little later, tackling the ball, a fast ball, holding on to it, which kind of taking it suits, snapping under it, scooping up a loose ball, letting it run out | 0x14058BD90, 0x140587F40, 0x14058F220, 0x14058F430, 0x140586A10, 0x14058EC10, 0x140587A60, 0x140506BA0 | `save_ways.cpp`, the first two in `save_judge.cpp` |
| what a decision asks of the body, frame by frame: he begins with it, looks again while he waits, gives up | 0x1409D58B0 (catch), 0x1409D69F0 (punch), 0x1440ECF40 (parry), 0x1409D8BD0 (tackle), 0x1440F68E0 (scoops out), 0x1409D98F0 (snaps under) | `save_request.cpp` |
| the frame decision: a save, a run for a save, coming out, getting ready for a shot | 0x142104C90 with 0x140509E10, 0x140590AE0, 0x140509D30 | `keeper_mind.cpp` |
| in which frames he thinks, and what he goes on with | 0x140928710, 0x14092A340 with 0x14092C9F0, 0x1409F5260, 0x140509E50 | `keeper_work.cpp` |
| how long he needs to answer to a touch of the ball (a rule for everybody) | 0x140502190 with 0x1404FDD20, 0x140502A3D, 0x140503430 | `reaction_time.cpp` |
| whether the laws let him use his hands | 0x1404AEB60 with 0x1404C0930, 0x1404C0A40, 0x1404C8D70 | `hands_law.cpp` |

- **Confirmed, rules alone** (`save_check.py trial`, `save_judge_check.py`): 9,000 made-up tries, 0 different; 12,000 made-up looks along a flight (each about 60 to 200 tries), 1 different. He could catch in 1,900 of the looks, parry in 1,000, punch in 220, and somebody else was there first in 5,200.
- **Confirmed, the choice alone** (`save_decision_check.py`): 18,000 made-up situations with made-up answers to the questions that he asks, 0 different. Every one of the 14 outcomes comes up, the rarest (picks the ball up) 22 times.
- **Confirmed, the single questions** (`save_ways_check.py`): 14,000 made-up situations, 0 different. How often the answer was yes: holds on to it 10,000, a catch later 1,700, scoops up 250, a fast ball 200, snaps under it 90, tackles 60, lets it run out 40.
  The last three are rare although some of the made-up scenes aim at them, so rules that only matter close to a yes are covered less there.
- **Confirmed, the requests** (`save_request_check.py`): 25,500 made-up frames, 0 different. A catch is looked at again while he waits for it, a parry only if it is more than a fifteenth of a second away, a punch only counted down.
  Not read: what the behaviours do when a user steers him, beside the common rule that a user may ask for them.
- **Confirmed, the frame decision** (`keeper_mind_check.py`): 39,000 made-up frames, 0 different, with made-up answers for the choice of a save, the plan of the saving run, coming out and a penalty. He gets ready for a shot in 1 of 50 of them: that needs a shooter
  before the goal whose foot meets the ball between a sixth and about half a second later, and the goalkeeper on the line between ball and goal.
- **Confirmed, when he thinks** (`keeper_work_check.py`): 20,000 made-up frames, 0 different. After a shot he thinks in every frame, in quiet play in every tenth. While his reaction time runs he only waits; what he does at once anyway (blocks, sees the ball off) he may begin.
  The check first gave the port the exact angle from the ball to him, but the game's own arctangent is up to 0.06 degrees off; one frame in 1,500 fell on the other side of a limit because of it. It now asks the game for the angle.
- **Confirmed, his reaction time** (`reaction_time_check.py`, all eleven of a side at once): 33,000 made-up player frames, 0 different. A shot costs a goalkeeper 12 to 16 sixtieths of a second by one of his abilities (number 22 of the list; which it is is not established), two more when it dips before him. A pass or a
  deflection more than 8 m away costs half of that; a pass more than 20 m away nothing as a rule. An opponent's dribbling costs him time only within 5 to 7 m, and most when the ball changes its direction. Low levels of the computer add up to a fifth of a second.
- **Confirmed, his hands** (`hands_law_check.py`): 10,000 made-up situations, 0 different. Seen from the last eight touches: deflections off feet and legs do not count, one off another part of a team-mate gives him his hands back.
- **A kind of touch had the wrong name:** 5 is a shot, not a deflection. It is the number of the shot's kick record too. No rule changed.
- **Kept from the original although it looks unintended:** a trick with the ball sets the time anew once for every team-mate who presses, which matters only while he waits already.
- **What the port called a penalty is not one.** The order's mark for the number 72 belongs to the class `KeeperBlockLate`: a ball from so near that he throws himself at it (name from the original's class, meaning probable). It is now `late_block` everywhere;
  a real penalty is known by the restart that came before (6). No rule changed.
- **Where a save begins is not always where he is.** A catch that he plans for later is tried from the place he will have reached by then. The original takes some things from there (the way to the ball, the distance to the post) and others from where he is now (what he sees, where his head is,
  how near the ball is to him). The port had one place for both; it was found because 2 of 1,400 made-up situations came out different. `SaveSituation::begins` is the second place, and `save_check.py` now moves it away from him in every third case (search 4,000, tries 7,000, beginnings 6,500: 0 different).
- **A catch planned for later asks for more:** the movement has to meet the ball at nearly the pace it was recorded with (`SaveOrder::at_pace`). An earlier note called that mark unused.
- **The one that differs:** the ball is exactly straight ahead of him after his step. Which fist-side the original plays it to hangs on the last bit of a rounding; the port has the other side, 24 degrees off.
- **A mistake that better made-up cases found.** Punches hardly ever came about in the first cases (3 in 5,000), so the agreement said nothing about them. With crosses that fly through a point above his head they do, and the port was wrong: a punch is refused when the ball
  lands before it, and only landings after the ball has been one metre high count (`BallPath::drops`), not all landings.
- **Kept from the original although it looks unintended:** the mark that a movement is awkward is never taken back within one look, so an awkward catch lets a later parry count as awkward, too.
- **Left out, because the shipped game cannot get there:** the rule for four movements that only a debugging component turns on, and a rule behind a flag that nothing sets.
- **Confirmed, the late block** (`save_late_block.cpp`, 0x140588CA0; `save_late_block_check.py`): a ball from so near that none of the ordinary saves comes in time. He tries one point of the flight after the other, from an eighth to six tenths of a second ahead, keeps the least bad
  attempt and throws himself into it. 23,800 made-up shots, 0 different; in about 1,200 of them he throws himself. Six of those are his very last chance, at the post. One rule never came up: a shot straight from a free kick.
- **Read wrong before, found with it:** three marks of a recorded request (bytes 1902 to 1904) were given to the port in the wrong order. They only steer which movements a save may use; the ten recorded saves were equal before and are now.
- **Confirmed, the early block** (`save_block.cpp`, 0x14058F600 and 0x14058CF90; `save_block_check.py`): somebody is about to play the ball near him, and he goes down in front of it before it is struck. He does so against a shot or pass that is
  being played, a trap or a step with the ball that comes at him, some skill moves, and a loose ball that rolls at him while somebody else would get there first. A better one is taken in less often by a kick that is broken off: the frame counter of the match serves as chance there.
  34,000 made-up scenes, 0 different, in 949 of them he goes down; 6,000 of them also with the request to his body (0x1409D8000). **Not yet seen in a running original:** none of the ten recorded shots has an opponent with the ball before him.
- **Corrected with it:** whether somebody else gets to the ball first is kept from frame to frame as his last *look* left it. The port had taken the note of his last *decision* instead, which only the wait for a slow ball writes. The ten recorded shots are decided as before.
- **Confirmed, whether he clears it with his foot** (`save_clear.cpp`, 0x140585020 and 0x1405863D0; `save_clear_check.py`): outside his penalty area, inside it when he may not use his hands or has no time to, and on his goal line. When an opponent is almost there he only pokes
  the ball away. 27,000 made-up scenes, 0 different, among the last 17,000 of them 1,383 clearances and 302 makeshift kicks.
- **Confirmed, where to he clears it** (`clearance_way.cpp`, 0x140979AC0 and 0x142108630; `clearance_way_check.py`): to a team mate at least 25 m ahead whose way is free, the furthest forward first; else to one of the two corners; else straight on or as near to it as nobody stands;
  a ball in the air away from his own goal. 30,000 made-up scenes with goalkeepers and field players, 0 different; the last 10,000 reach every line and every branch. The team's plan can prescribe a direction or narrow the search; that comes with slice D.
- **How an order to kick waits** (0x1409F4DB0, 0x1409323D0, 0x140933450, 0x1409F72C0; read, and seen in two running scenes of the original): when no movement fits yet, the order stays, he goes for the ball meanwhile, and every frame looks again. It ends when he decides on a save, when somebody
  else has the ball, or when the ball is deflected more than 2 m from him. `keeper_play.cpp` does the same. **Placeholder:** where the original lets him run to meet the ball (`PassGet`, slice D) he goes for it as for a ball that an opponent has.
- **Corrected with it, for steered players too:** a waiting order to kick ended when the ball was more than 4 m from him after a deflection. The original's limit is 2 m, and from the place of the deflection. And after somebody else's touch a kick may be looked for from the 8th frame, not from the 9th.
- **Not there yet:** the second save out of a save (`shortcut:` in `save_trial.cpp`).

## The goalkeeper decides by himself (30 December)

The parts above are joined in `keeper_play.cpp`: once a frame, whether he may use his hands, how long he still has to wait, whether he thinks, what he decides, which work that gives and what it asks of his body. What he keeps from frame to frame is part of the
match's state (`MatchState::keepers`), so a snapshot in the middle of a save goes on bit for bit. `match_board.cpp` gives him the state of play. In the practice (`pes_host --practice`, or `docs/me/save-example.txt` without a window) a goalkeeper now stands before
the player, gets ready when he is about to shoot, waits out his reaction time and saves.

**The original's ten made-up shots, decided by the port** (`contact_follow.py compare ... press=save`; where he moves between his saves stays as recorded). Begun in the frame in which the original decides:

| Shot | Original | Port |
|---|---|---|
| low, medium high | catch | the same, for the same number of frames |
| slow, cross | catch after a wait | the same, begun in the same frame |
| far | scoops it out | the same |
| hard, high | snaps under it for 22 and 25 frames | the same; after the high one both catch the ball for 12 frames |
| wide | snaps under it for 28 frames | the same |
| lob | runs, then catches for 20 frames | the same, run and catch begun in the same frames |
| near | late block | the same, for the same number of frames |

After the hard and the wide shot both come out and pick the loose ball up. **Five of the ten shots (`hard`, `high`, `lob`, `near`, medium high) are the same decision by decision, work and action, in every recorded frame from the first to the last.** What is left in the others:
in `slow` he sets out two frames early and in `cross` two frames of the end differ, because the recordings do not hold when the others get to the ball; in `far`, `low` and `cross` some frames ask for another
way of looking (action 2 or 3) with the same work, and after the wide shot for two frames.

- **Everything is in the original's frame now, from the first row on.** Until 30 December every decision came one frame early. The cause was the port's order of a frame, not a rule; the order below is measured in the running original.
- **What he does goes by his memory of the frame before.** At the start of a frame the original hands out what everybody knows of everybody: places, works, where each means to meet the ball, what each has in mind. What a player works out in the frame, nobody uses before the next one, the
  player himself included: a goalkeeper runs to the place that he planned one frame ago. Only the decision itself (which work, which save) counts at once. `KeeperPlay` keeps the old memory for that (`before_`, `decided_before_` in `keeper_play.cpp`), and all plans are renewed together (`renew_plans`).
- **Three things come a frame later than the port had them** (found 30 December by following the recorded shots to their end, then seen in the running original): his side counts his reaction time down after everybody has decided (0x1404F6D58), draws its conclusion from a ball in his hands
  in the frame after the catch, and in the frame after a save has ended he decides nothing new (byte 325 of his action, whose meaning is thereby known).
- **Two names were wrong** and are corrected: what was called the kind of the last shot is the way he stands (4 bent low, 5 and 6 upright), and what was called his waiting is for how many frames his work has been the same. No rule changed.
- **Where he stands and goes, how he gets ready and what he does after a catch** is ported now, see the next sections. The level of the computer in the practice is 500, as that of the recorded match's first side, and his abilities there are given by hand.
- **Shortcuts,** marked in the code: whom a pass is meant for, the marks of a shot (one that dips is taken for a plain one) and the kinds of restart are not in the state; the ball's way during a skill move is not published before its touch.

## The run for a save (30 December)

A ball that will come over his line, but not to where he stands: he runs to the place where he can meet it, and his save begins on the way (`KeeperSavingMove` in the original).

| Part | Original | Where | Beside the original, made-up cases |
|---|---|---|---|
| the plan: where he meets the ball, with which save, when that has to begin, whether he has time or must hurry; again and again while a shot dips | 0x14210AAD0, 0x14210BE70, 0x14210B890 | `keeper_run.cpp` (`plan_saving_run`) | 16,000, 0 different |
| the run: target, pace, action, what he looks at, when he eases off, when he lets the ball go past and stays at his line | 0x1409E77E0, 0x1409E80F0, 0x1409E75E0, 0x1409E7EF0 | `keeper_run.cpp` (`saving_run`) | in the same cases |
| how he holds himself on it: backwards, sideways, forwards | 0x1409F3930 | `keeper_place.cpp` (`keeper_bearing`) | 6,600 frames, 907 of them with the rule for running backwards, 0 different |
| the later catch, parry and punch that the plan asks for | 0x14058BD90, 0x14058C910 | `save_judge.cpp` | 4,000, 0 different |

- **The recorded lob:** he begins the run in the original's frame, with the same action and pace in all 42 frames, his place is the original's to 1 cm, and the catch after it begins in the same frame and lasts as long.
- **What is still different there:** his target is up to 40 cm too far out for nine frames, and for eight frames he runs upright instead of bent low. The first comes from the placeholder for the first man of a side: with the two men whom the original names, target and
  original agree in all but four frames, and those are 20 cm off. The second hangs on when others get to the ball, which the recordings do not hold.
- **Two mistakes that the made-up cases found,** 61 of 16,000: a question for the ball's way at a frame before the first one is answered by its last point, as in the original; the other was in the check, which had left an old flight direction in place.


## Before a shot, out of his goal and after a catch (31 December)

| Part | Original | Where | Beside the original, made-up cases |
|---|---|---|---|
| when a shot is near enough to get ready for, and how long he has | 0x1409E6870, 0x140513BF0 | `keeper_ready.cpp` (`keeper_ready_check.py`) | 20,776 frames, 0 different |
| the hop into his stance, the slide to his side, the first step towards the ball, how he goes over into the save | 0x140745780, 0x1407476C0, 0x1407457E0, 0x1407556C0, 0x140747210 | `player_frame_ready.cpp` | none: compared with a recorded shot, see below |
| where he walks with the ball in his hands and how fast | 0x1409E8880, 0x1409E8DE0, 0x1409E86C0 | `keeper_after_catch.cpp` (`keeper_after_catch_check.py`) | 4,000, 0 different |
| whether he claims the ball, so that his own side leaves it to him | 0x1404FC4D0 (team data +1767) | `keeper_claim.cpp` (`keeper_claim_check.py`) | 12,000, 0 different |

- **Confirmed with a recorded shot of an opponent** (`gs_rdy`: a player set down 11 m before the goal beside a slow ball, who shoots by himself). The original's goalkeeper keeps his place, gets ready 11 frames before the ball is struck, waits out his reaction time of 18 frames and throws
  himself down late. Begun at the frame in which he gets ready, the port does the same in the same frames, and in the 21 frames of getting ready his body is 0.0 cm and 0.1 degrees off. Begun 12 frames earlier it asks for the same work and action in all of the first 32 frames and goes down
  one frame early: on the way he stood 2 mm elsewhere, which put the turn that he was asked for at 99.9 instead of a little over 100 degrees, the limit at which the original brakes, and he hopped 5 cm further.
- **Corrected with it, a real fault:** the goalkeeper's look at a shot did not know his reaction time, so he answered shots sooner than the original could. The ten recorded shots had not shown it, because nobody kicks in them.
- **Corrected with it:** whether he goes out for a ball depends on whether he may *handle* it, not on whether he may pick it up. The two differ after a team mate's pass.
- **A clearance in a running original** (`gs_clo`, a slow ball that he meets outside his area): the port clears it in the same frame with the same clip, foot and speed (25.8 m/s). Where to he clears it comes from the rule above. **Corrected with it, for steered players too:** the ways of a kick are
  compared from the place where the ball is played next, not from the ball.
- **After a catch** the port asks for the original's work, action, pace and target in 188 of the 200 recorded frames; the others differ by the frame in which he looks anew.
- **Coming out while his side leaves him the ball:** with the claim ported he presses in five more of the recorded frames in which the original does (`gs_cle`: 98 of 103 frames with the original's order, 95 before). **Shortcut:** that the side's tactics name him the first man at the ball ends no claim here;
  in the recorded scenes they never name him. It comes with the first men (slice D).
- **Not there yet:** to whom he throws or kicks the ball, or a team mate whom the plan names (slice D).

## A penalty, taker and goalkeeper (31 December)

A user can take a penalty and a goalkeeper of his own mind tries to save it (`docs/me/penalty-example.txt`, also by hand in the practice window). What comes before and after belongs to the restarts of slice E: the walk to the mark, the places of the others, the shoot-out.

| Part | Original | Where | Beside the original, made-up cases |
|---|---|---|---|
| where the user aims, the button and its power | 0x1408ABC30, 0x1408B74C0, 0x1408B7510, 0x140A66580 | `penalty_kick.cpp` (`penalty_kick_check.py aim`) | 7,300, 0 different |
| where the taker stands, and how he waits | 0x140782930, 0x140782770 | `penalty_kick.cpp` (`... stand`) | 7,400, 0 different |
| the strike: movement, place and frame of the touch | 0x140783700, 0x140782E00 | `penalty_kick.cpp`, `player_frame_penalty.cpp` (`... strike`) | 4,500, 0 different |
| the goalkeeper guesses a side or stays, 14 forty-eighths of a second before the touch | 0x142114940 | `keeper_penalty.cpp` (`keeper_penalty_check.py`) | 5,500, 0 different |
| where he dives to, whether he comes to the ball on the way, when he plays it away | 0x14058EEE0, 0x140590C90, 0x1405887E0 | `save_dive.cpp` (`save_ways_check.py`) | 1,800, 0 different |
| the order that follows: hops on, walks a little to his side, dives; a ball that he would catch in open play and cannot here | 0x1440ECF40, 0x1409D58B0, 0x1409D5860 | `save_request.cpp` (`penalty_dive_check.py`) | 9,500, 0 different |

- **Confirmed with a recorded penalty** (`night1_05`, frames 7,059 to 7,258; taker 1.90 m, run-up style 4): with the same aim and power the port's taker waits, runs up and strikes in the same three movements, touches the ball in the same frame (171 after the run-up began), and is never more than 1.0 mm
  and 0.01 degrees from the recorded place. The goalkeeper hops 14 frames before the touch in both. The recorded one then goes to his side with the clips 1916 and 1684; the port's does the same with one of the six seeds tried, and with other dives of the same kind or a late one from the
  middle with the others. His guess is a draw, so the recorded one can only be met by chance. A test in `practice_test.cpp` keeps all this.
- **Found by the checks, both were faults of the port:** a taker whose facing had passed 360 degrees was set down up to 0.9 m beside the ball at the touch; and a goalkeeper who had guessed a side changed between diving and watching in every frame, because the place to dive to was missing.
- **How a penalty is told from other shots:** by the restart that the last touch of the ball was (6), as in the original. With it the rules that were left out of the save are in: he does not play the ball away with the parts that others let through, does not change in flight, lies until his movement
  ends, and gets up after a ball that rolls out instead of lying there and watching it (0x14074CD60). **Two rules hold in open play as well:** he does not stay down either while a ball that he has turned aside goes out beside or over his goal, and he gives up a block when the ball leaves the
  pitch near the goal by itself. The 17 recorded saves are unchanged.
- **Confidence of these last rules: probable.** They are read from one decompiler and no recorded scene reaches them; the made-up cases cover only the ones about the flight.
- **Not there:** the aim in steps, a setting of the user (0x1408ABF50); the dive that a user orders for his goalkeeper (0x1409E4BD0, action 83); a gesture after the kick (action 81); a goalkeeper whom a setting of his side lets not guess (0x140A55D40, taken as off); what he does once the referee has
  given a goal or a corner (slice E).

## The ball out of his hands (31 December)

A goalkeeper who holds the ball punts it, throws it, throws it into space or puts it down at his feet. The movements, the choice among them, the arms that lead the ball and the ball's way are there, and a user can order all of it: "A user and his goalkeeper" below.

| Part | Original | Where | Beside the original, made-up cases |
|---|---|---|---|
| which punt, throw or drop, and how it plays | 0x1407A5650 and 0x1407B37D0 with the parts of actions 65, 66 and 68 | `keeper_kicks.cpp`, `kick_solver.cpp`, `kick_choice.cpp` (`port_check.py`: choose_kick, play_kick) | 3,000 of each over all kinds and 2,000 for each of the three actions, 0 different |
| the frames of the movement: begin, turning, when it goes on or breaks off, the hands that lead the ball, the touch | 0x1409CEF10, 0x1409D0950, 0x1409D1350, 0x1406FA930, 0x1406F02F0, 0x1407558C0 | `player_frame_release.cpp`, `ball_in_hands.cpp`, `player_body.cpp` | none: compared with recordings, see below |
| where to, with a user's direction and power: how far, how high, which style; when he has to walk or stop first | 0x1409CE630, 0x1409D04A0, 0x1409D0E80, 0x1409D1520, 0x1409F5260 | `keeper_sends.cpp` (`keeper_sends_check.py`) | 8,000, 0 different |
| where a user's stick leads him while he holds the ball | 0x1409E8F50 | `keeper_after_catch.cpp` (`way_by_stick`) | 4,000, 0 different |

- **Beside the running original:** a punt (227 frames), a throw (207) and a drop (167) out of its own state. No frame with another action or movement, none with another owner of the ball. The hands are within 3 mm. The head is up to 4.5 cm off, because the look of neck and head is not
  ported. The ball is at most 1.8 cm off in the throw and the drop; the flight of the punt differs only by the random error of the kick.
- **One frame accepted:** in the drop the port lets the ball through his legs one frame earlier; nothing follows from it.
- **How arms and body are mixed** had to be established for this (`docs/me/animation.md`, "Layers and fades").
- **Metres** come from the game's own files: a throw goes 5 to 30 m by the power, 40 m with the skill for long throws (section `gk.o`); a punt 25 m and up to 35 m more (section `goalKick.o`), never more than 50 m, 60 m when aimed by hand.
- **Not there yet:** the team mate who gets it, the computer's choice of when and to whom, and the free spot beside an opponent for a short throw (slice D); throws after a restart (slice E); the original's two last reasons not to begin (0x140749010).

### A user and his goalkeeper (31 December)

Read in the original and joined to the match:

| What the user does | What the goalkeeper does | Original | Where |
|---|---|---|---|
| moves the stick | walks with the ball, runs with the sprint button; he goes no nearer than 2 m to the edges of his penalty area and to his goal line | 0x1409E8F50, 0x142103A20 with 0x142101BD0 | `keeper_after_catch.cpp` |
| nothing | stands | 0x14092C9F0 | `keeper_play.cpp` |
| button for a long pass | punts, when the button is let go or the power is full | 0x1408AC500 with 0x140A53F90 | `kick_buttons.cpp`, `keeper_sends.cpp` |
| button for a short pass, for a through pass | throws, throws into space | the same | the same |
| short pass once more before he has done it | pretends | 0x1408B08A0 | `kick_buttons.cpp` |
| button for a shot | nothing: it is shut while he holds the ball | 0x1408B08A0 | the same |
| sprint button twice, the second press 2 to 13 frames after the first | puts the ball down at his feet | table 0x14260F0A8, 0x1408B8640 | the same |
| no kick for more than six seconds after the catch | punts by himself: straight ahead, without power | table 0x14260F1D8, 0x1408B8570 | the same |
| any kick button during a stretched save | nothing: shut until the save is over; after a catch close to his body it counts at once | flag 0x10 of the action, 0x1407702BE | `save_clips.h`, `player_frame.cpp` |

- **Confirmed, buttons:** made-up buttons, sticks, saves and times since the catch, frame by frame beside the original's own units: 96,000 frames with the last rules, 0 different (`command_check.py hands`); the kick buttons of a player with the ball at his feet once more over 20,000 frames, 0 different.
- **Confirmed, orders:** eight recordings of the running original that got these orders in the state just after a catch; the port follows them by itself. The orders (work, action, pace, style) are equal in all frames of the walk, of the punt and the drops, and where he heard nothing (371 of 371 in six recordings);
  in two throws they are equal until the port's throw ends, a few frames earlier: the original throws to a team mate, which the port does not know yet (slice D). His place is at most 14 cm off, in the throws 39 and 73 cm after the ball has gone.
- **He thinks in every frame** while a user steers him (0x140928710); by himself only in some.
- **In the practice** (`pes_host --practice`, one controller): after a catch the controller has the goalkeeper. The test `practice` plays all five ways with a snapshot put back in the middle: replays are equal bit for bit. Punt, throw, throw into space, drop, and the punt by himself 327 frames after the catch.
- **A cross ordered with the ball in his hands** (long pass with the button for the other kind of kick held) does not come out in the original: he walks on slowly and keeps the ball. Not ported; the port says "missing".
- **Not there yet:** picking up a ball at his feet with the sprint button (0x14260F010), calling him out, his own tackle and block buttons.

## Where a goalkeeper stands (30 December)

While nothing asks him for a save he keeps a place between the ball and his goal, and changes it with the play (`KeeperBasePosition` in the original). Joined in `keeper_play.cpp`, so the goalkeeper of the practice now moves along with the ball.

| Part | Original | Where | Beside the original, made-up cases |
|---|---|---|---|
| the place itself, when he leaves his line for a high ball, how fast he goes and with which steps, what he looks at | 0x1409E2A80, 0x1409E4230, 0x1409E1500 with 0x1409E1760 and 0x1409E2370, 0x1409DA6C0 | `keeper_place.cpp` | 10,200 frames, 0 different; earlier ones differed only when somebody stood exactly on the ball |
| the way there: corners, the present leg, when it is made anew, whether he watches the ball on it (all players) | 0x142106110, 0x140A76440, 0x140A75C40, 0x140A76920 | `way_plan.cpp` | 98,000 frames, 0 different |
| he slows to a jog and a walk near his place, sooner when the play is far from him (all players) | 0x1405BE2E0 | `ease_off.cpp` | 6,400, 0 different |
| which side counts as having the ball | 0x1404FE9C0, 0x1404F4BE0 | `possession.cpp` | 28,000, 0 different |
| who is expected to have the ball next, and where it is played next | 0x140461420, 0x140461C10, 0x1404626A0 | `next_play.cpp` | 18,000, 0 different |
| how long a player needs to a place: the rest of what he does now, the turn, the start, the way, the stop (all players, slice D needs it as well) | 0x1406B9270, 0x140707EE0 and what they call | `reach_time.cpp` | 30,000, 0 different, in 576 combinations of action and state of movement |

- **Beside the running original.** Five recorded shots, both goalkeepers, each frame's rules given what the original knew in it (place, pace and action compared): 249 of 251 frames equal. One of the two others is the second frame after the ball was put
  somewhere (he runs instead of keeping his eyes on the ball); in the other he has caught the ball in that very frame, and the place that he would go to is 18 cm off. Neither is explained.
- **With everything of his own** the port needs to know where the ball is played next. After a wide, a hard and a high shot his place is the original's within a few centimetres as long as he keeps it. After the low and the medium high shot it is up to 5 m off: the original expects a
  field player's touch there, whose decision the port does not make yet (slice D). His pace and action differ in those frames, too.
- **He picks up what he has parried.** Since the port knows how long he needs to a place, the goalkeeper of the practice gets up after a hard shot, goes to the ball and takes it, about two seconds after the parry. The recorded originals do the same after the wide and the hard shot.
- **Turns of more than a full circle:** 32 of 30,000 cases of the estimate were different at first, all of them skill moves that spin more than once. The original takes only the rest of the turn.
- **A number the decompiler had lost:** the first man at the ball counts within a lane 1.0 m wide, all others within 0.7 m. The made-up cases found it (25 of 12,000 different).
- **Kept from the original although it looks unintended:** when he runs past the place on the way to a stop, metres are compared with a square of metres. The estimate also keeps the time to full speed of one question for the next one in the same frame, even if only one of them keeps his eyes on the
  ball; that one is **not** ported and named in `reach_time.h`.
- **Not there:** gestures; the restarts but for the penalty, among them corner and free kick (slice E); how he plays with a lead of four goals; one player with rules of his own, whom the original names by his number (33185); the tactics' defence line (slice D; now the place of the last man); a tired player's
  slower pace (0x140512CD0, 0x1405BE1B0); going round other players and closed areas on the way (`AvoidPlayer`, `AvoidArea`); the turn before he sets off (0x140514E10).

## Coming out, running out, picking the ball up (30 December)

A ball that nobody has yet, or that an opponent runs with: does he leave his goal for it, how does he run at it, and how does he take one that lies there.

| Part | Original | Where | Beside the original, made-up cases |
|---|---|---|---|
| whether he comes out: for a loose ball, a high one, a man with the ball; against the times of the others, his own men included | 0x142115100 with 0x1421162C0, 0x142115620, 0x1421153C0 | `keeper_out.cpp`, `high_ball.cpp` | 48,100 frames, 0 different |
| the run (work 62, `KeeperPress`): where to, how fast, when he lets the opponent come, stands beside him, or waits for the ball | 0x1409D2010, 0x1409D36B0, 0x1409D45E0, 0x1409D42D0, 0x1409D4300, 0x1409D1860 | `keeper_press.cpp` | 22,700 frames, 0 different |
| the movement he bends down with (action 69, `PickupBall`), five clips, and when it is out of the question | 0x140744850 | `ball_pick_up.cpp` | 19,000, 0 different |
| the frames of it: glide, turn, hands, when he may still change his mind | 0x1407447F0, 0x140744270, 0x140744680 | `player_frame_pick_up.cpp` | in the recordings |

- **In the running original,** which was given a hard shot and a cross: whether he comes out, 36 frames of the first equal; how he runs, 14 and 75 frames, all equal. A mark that nothing in the port reads (`KeeperDecision::weighed`) differs in 19 frames of the cross and in 22 of a slow ball; not explained.
- **In the recorded shots, by himself:** against the cross he sets out in the original's frame and runs as long (81 frames); after the hard and the wide shot he sets out, stands for a frame and bends down in the original's frames. The movement for picking up equals the original in all 43 recorded frames of
  it (clip, state, place within 1.0 cm, facing within 0.1 degrees); he has the ball in the original's frame.
- **An order that he is already carrying out is put aside.** While he bends down he would order the same again; the original keeps such orders apart (0x1409F4DB0) and lets him press meanwhile. `shortcut:` the port does that for this action only.
- **In the practice** he does the same; the test `practice` has a scene for it, with a snapshot put back while he bends down.
- **Not there:** the commands of a user who plays the goalkeeper without the ball in his hands.

## What players do most, and the order of the rest of C2

Counted in the recorded matches, for each minute of open play: dribbles 32.7, traps 16.5, kicks 15.9, clips of holding off and shoving 20.7, staggers 4.1, headers 3.9 (headed clips 5.7), blocks 1.9, tackles 1.0, falls 0.5, dodges 0.4; of the goalkeeper steps 43 and
the hop before a shot 2.0. Therefore: blocks next, then the ball that hits a player hard enough to make him stagger (0x140843E60), then the goalkeeper (C3, C4).

## Legs that meet

The slider's leg brings the man with the ball down; so does a tackler's, and runners stumble over each other's feet. Without this only trunks met.

| Part | Where | Checked against the original |
|---|---|---|
| Which of the contacts of a frame counts, how deep, which part of whom | `contact_record.h` | 12,000 made-up lists of trunk and leg contacts of plain and finer bodies, with contacts among them that must not count: 0 different |
| Where shins and feet are, how deep they overlap | `player_contacts.cpp`, `clip.cpp` | the geometry on the original's own poses: all 11 contacts of legs in scenes b and d, no missed and no extra one, depth within 3 mm |

- Three players at a time who have somebody within 1.7 m get a finer body from the original (0x1404644D0): the 16 capsules of a ragdoll. Its legs are shins (radius 6.35 cm, from 3 to 98 percent of the way from
  knee to ankle) and feet (radius 6.35 cm, 16.8 cm long, 1.8 cm under the ankle). Nothing of a physics simulation is needed for the contacts: they are the plain overlap of the capsules.
- The finer legs hold the pose of the frame before. They meet the other's legs in that same pose and his trunk in the new one.
- **Everybody else has the plain body: a trunk and two shins, no feet** (0x1437F2190: radius 7.5 cm, 32.5 cm long, in the new pose). Which of the other man's parts count follows from the body he has: of a
  finer one shins and feet, of a plain one only his shins, the trunk always (0x1408C3FA0, 0x1408C31C0). Two plain bodies must be 10 cm in each other before a leg counts, else 1 cm. Until 1 January the port gave
  everybody near the finer legs. Found in a live scene (11131): the feet of both men lay exactly where the original has them, and the port still saw a leg in a trunk, 9 cm too deep. With the rule it is 1 mm.
- A leg on a leg counts 0.46 m deeper than it is, a leg on a trunk 0.23 m. The last contact asked nearly always stays, however deep: the original compares with the bare depth of the one before
  (kept as it is). The order is that of its lists: pairs of legs first, right ones before left ones, feet before shins, then the other trunks (seen in 14 frames of a duel for the man with the higher number;
  **probable** for the other one and for more than two players).
- For trunks the record keeps the push after it was turned aside, as the original does; the port kept the unturned way until now.
- **Why the victim fell a frame early:** his running legs were 7 to 25 cm away from the original's from the first frame of a dribble step on, until his foot had touched the ball. The original
  leads his feet there; the port does so now, see "Feet that are led". In scene d he now falls in the
  original's frame and plays its clips in all 89 frames.
- **Legs do not push each other away.** In the original a leg that meets another is held off by the ragdoll: the left foot of a man brought down stays 12 to 13 cm from the shin of the slider for
  20 frames, which is twice the radius of the two capsules, while the port's follows the clip and is up to 35 cm lower. **Confirmed** by measurement in scene d. It shows, and it can change the depth
  of a later contact of the same leg; the first contact is not touched by it. Not ported (register, ME-C4).
- **Nor do arms.** The same ragdoll holds an arm off the man it meets. **Confirmed** by an experiment in the emulator (31 December): in a recorded duel the owner's right hand leaves its clip by
  17 cm in one frame, and with the ragdoll's pass over the pose (0x141B2EEA0) switched off it does not. The man who leans on him lets go when the owner's hands
  or feet are out of his reach, so a duel can end earlier than in the original: by 7 frames in that recording. With the ragdoll off the original lets go in the same frame as the port. A physics solver for rigid bodies would be needed. How much it matters is measured in "How deep the bodies overlap" below; it stays open (register, ME-C4).
- **Not there:** chests and shoulders of two finer
  bodies; that the radius might follow the size of the body (both players of the scenes are of normal size).

## The ball meets bodies

Until now the ball went through every player and only the touches of a movement changed its way. Now the bodies are solid for it, as in the original (`ball_collision.h`, `body_parts.h`, `ball_parts.h`).

- **Shape.** Most players near the ball have a coarse body of capsules; up to three within 1.7 m have a finer one. A part is met with the speed it has in this frame, so a swinging leg hits harder than a standing one.
- **Which parts count.** Every one of the 19 parts of a player is solid, lets the ball through, or plays it. The rules follow his action: the leg that is about to play the ball does not knock it away first, a
  tackler's leg is solid from the frame the original makes it solid, a player who has just touched the ball lets it through for a moment.
- **First frame.** A player who has not been shown yet has no earlier pose, so his parts have not moved. Without this rule they flew in from the origin and hit the ball in frame 0.
- **Checked, contacts:** 480 throws at four recorded bodies, two of them with the finer shape: 473 give the same contacts as the original, gaps within 0.1 mm except one of 4 mm. The 7 others differ by a graze of 1 to
  4 mm beside a stronger contact, all with the finer shape (`ball_on_bodies`, which fails when an eighth appears).
- **Checked, rules:** the states of all 19 parts are equal in every frame of the scenes used (runs, traps, kicks, dribbles, slides).
- **Checked, together:** the port moves both players and the ball by itself beside the running original from one common start (`contact_follow.py … ball=own`). Frames in which the ball is within 3 cm:

  | Scene | Frames followed | Within 3 cm |
  |---|---|---|
  | two slides (sl_c, sl_d) | 74, 60 | all |
  | a trap with an opponent near (trap_b) | 49 | all |
  | a duel (du_a) | 89 | 86 |
  | a tackle (tk_a) | 59 | 58 |
  | crossing ways with the ball (cx_a) | 99 | first 60: then the known difference in the dribbler's step |
  | crossing ways, pushed (cx_b) | - | first 41 |
  | a slide at a dribbler (sl_a, sl_b) | - | first 10 to 16: the dribbler's step when he is slid at is not ported |
  | a tackle at a dribbler (tk_b) | 99 | all, since he dodges (see below) |

  In a second trap (trap_a) the ball stays within 30 cm in all frames.
- **Random numbers** are now counted beside the original, too, for each player and frame. They are equal in every frame of trap_a, tk_a, tk_b, sl_c and sl_d. The other differences come from the
  step differences above, or from one action that is not ported (83).
- **After his own touch** (29 December) a player lets the ball through the parts that his action means, and only those (0x1406EE3D0): a dribbler legs and arms, a trap everything, a plain kick everything, one with a turned foot only the legs. The stored scenes stay as they were.
- **When a touch happens** (1 January, 0x1406EDCE0; one rule for every action, `ball_touch` in `body_parts.h`). First the bodies are posed and the limbs follow the ball, then it is asked who touches it. A part that plays the ball and really meets it is a touch, whatever
  the movement had planned: a kick can come up to two frames early or three late. If nothing meets it, the touch the movement has planned for this frame still counts when the place on the foot is near enough; the ball is then only **drawn** to him. How near is a matter of the
  action: 0.3 m for most (penalties too), 0.4 m for skill moves, half the foot's width and 0.4 m level for a dribble (0.62 m at one step), about 0.22 m for tackles and slides, 0.16 or 0.22 m for kicks. Nobody touches a ball that another player has in his hands.
- **Drawn or met decides who gets it.** Where several touch the ball in one frame, one who has really met it beats those to whom it was only drawn. A drawn touch does nothing when the ball has just met another man's body.
- **The first touch** (0x140797CD0) works the same way: what a chest or a thigh does is asked in the frame before or in the frame of the clip's touch, the ball's record and the mistake come before the body moves, and the count of touches goes on only if the ball took the touch.
- **What a first touch leaves behind** (1 January, 0x14079C2D0). Some values exist once for a player, whatever he does: the way he was asked for, his direction before the present movement, the class of the turn, the way the step was meant for, the place of the touch. The port
  kept them with the dribble and did not write them when a first touch or a kick began. So a dodge, a skill move, an arm and a second look at the ball right after it worked with old ones. Now each movement of a first touch writes them as the original does: equal in all 284
  frames of ten live first touches (`trap_live.py`). The place of the touch is where he stands, where the ball is when he stops it, and where the clip has the ball in a movement with more than one touch: 2,270 of 2,271 made-up touches equal.
- **Seen in the practice scenes:** in 13 of 32 tackles and 25 of 32 slides the opponent's leg meets the ball (the count of 29 December, since every such touch is noted; before, only the touch that belongs to the movement was counted: 4 and 3 of 32). A slide's leg now sometimes knocks the ball a few frames
  before that touch. The original's leg is solid in those frames, but this has **not** been seen in a running original yet.
- **Not there:** the finer shape for legs that meet legs; the wet ball. Open: the grazes above; leg bones 0.1 percent longer and a chest 1 to 1.8 cm nearer than in the original
  (probable cause: proportions of a player's own from his appearance data; the chest's part was also 1 cm out of place in the port's table, put right on 29 December and not measured again here). The second one causes the one place where a planted foot differs by more than a few millimetres: player 21, frames 13 to 26, up to 17 cm.

**Snapshot.** The order to kick had one byte of padding, so two equal states could give two checksums once a kick had begun. Closed on 29 December, with an assertion on its layout; what the
players did was never affected.

## Getting out of the way: the dodge

A player who is tackled, slid at or run into may hop over the leg, swerve, or squeeze past, by himself: nobody presses a button for it (action 21; `dodge_choice.h`, `player_frame_dodge.h`).

- **When.** In every frame he looks at the nearest opponent, then at the nearest team mate, each only within 3 m. A hit that makes him stagger comes before the dodge, a duel after it, his own orders last. Whether he
  evades a standing tackle is a draw: a player with better balance fails less often.
- **What it looks like.** 24 movements for swerving to either side, jumping over a slide or a man on the ground, and passing an opponent who runs with the ball. At the start he turns and glides so that the clip leads him
  past. Afterwards he goes on dribbling or running as soon as the clip lets go of him.
- **Checked, choice:** 48,000 made-up situations beside the original's function (0x140735E10): row, side, style and random numbers equal in all. Those did not vary who keeps goal: a mark that the port took for "nearest to the
  ball" says that the other one is the goalkeeper. Corrected on 29 December, 4,000 further situations with it equal.
- **Checked, together:** tk_b beside the running original from one start, both players and the ball moved by the port: two dodges, each followed by a dribble. Place, facing, clip, ball, random numbers and the solid
  parts are equal in all 99 frames (places within 1 cm). In tk_a the same for 59 frames.
- **Four faults that this comparison found and no comparison of a single function could see:** a tackle that misses aims at where the ball will be, not at where it was (10 cm off, and with it another movement of the
  dodge); every change of action ends the glide and the turn of the body that were going on (up to 20 cm off); his facing is held in every frame after the turn at the start; in the frame in which he
  goes back to the dribble his arms already let the ball through.
- **Seen in the practice scenes:** one dodge in 64 tackles and slides against a player who stands or runs; the slides come at the ball, not at his legs. The scene list in `practice_test` counts them.
- **Not there:** that a player with an arm on his opponent does not dodge.

### Out of the way of the ball, of a net and of a post (31 December)

The same action has three more occasions, for which he looks before he looks at the men around him (`dodge_aside.h`; the original numbers them 1, 2 and 3):

| Occasion | When | What he does | Original |
|---|---|---|---|
| the ball of his own side comes at him | it is not meant for him, or he runs away from it; it flies low enough, at 22 km/h or more, and is a third of a second away; or a mate next to him is about to shoot and he stands before the goal. A user's player does it only after a shot, or when he has taken a penalty | jumps, ducks or turns his back; the ball then flies through his arms and legs | 0x140A070E0, 0x14073BD80, 0x14073CD80 |
| the net of a goal is in front of him | he runs at it from outside, or from inside at its back or its sides, faster than 5 km/h | puts his hands into it, waits until that movement ends, pushes himself off and turns to where it goes on | 0x140A07DD0, 0x14073C5D0, 0x14073D7D0 |
| a goal post is in his way | within a metre of the goal line and of the post, on the way to it; not with the ball, and not when he is the one to get a ball that lies there | goes round it, and turns to the ball in some of the movements | 0x140A08340, 0x14073C9C0, 0x14073DA40 |

- **Checked:** 14,700 made-up situations beside the original's three rules and the beginning of the movement: whether, row and column of the clip table, side, clip, turn, where he glides to with first and last step, and where he turns: equal in all.
  Whether his present action lets him was given in these cases.
- **A goalkeeper has other things to do** (0x140A06FD0): while the other side has the ball and he may pick it up, he does none of this but stop at a net; neither does he tackle, block, evade a man or struggle by himself. After a penalty nothing at all happens without an order, not even a
  stagger. Read, and with it corrected: the port had let him do all of it, except the tackle after a penalty.
- **Shown to the others:** somebody who leans in the net does not count as a man in the ball's way. The port had taken this mark for a player who lies on the ground.
- **Not there:** the last shooter of a shoot-out, who counts like the taker of a penalty (slice E).

## Surprised (31 December)

**Everybody has a reaction time.** After each touch of the ball the original gives every player a number of frames in which he does not answer yet, by what happened, how near he is, whether it was his own side, his ability, and for the computer's players and a user's team mates by their level.
The port had this for goalkeepers only; now it is one rule for all 22 (`reaction_time.h`). It is worked out in one frame and read in the next. In three recorded matches of 78 frames it equals the game's memory for all players; no touch falls into those frames, so only the counting down was seen there.

**What it does to a player who is near:** while the time runs and he is taken by surprise he stumbles on, turns after the ball, or stands and looks (action 20; `surprise_choice.h`, `player_frame_surprise.h`).

| Kind | When | Original |
|---|---|---|
| 1, has just lost the ball | he had it until now, somebody else's touch has really changed its way (the ball's velocity before and after the touch decides: more than 6 km/h), and he did not give it away himself | 0x140784DF0 |
| 2, lobbed | an opponent lifts the ball over him | 0x140A0B5B0 with the choice of the movement |
| 3, through his legs | an opponent within reach plays it between his feet | the same |

- **When not:** while he makes for a dodge, more than 10 m from the ball, or while his own side has it, unless he is the one who lost it. It comes after the block and before the duel.
- **How it ends:** when the movement is over; earlier when a mate has kicked the ball, or when the reaction time has run out and the movement can be left. Meanwhile he takes more room (30 cm around the axis of the body instead of 25), so an opponent who runs into him pushes him further.
- **Checked, rules and movement:** 10,000 made-up situations beside the original's functions: kind, row, column, clip, side and random numbers equal, but for one where the check itself had rounded an angle (corrected in the check). All rows and kinds came up.
- **Checked, together:** three recordings of a player who presses a dribbler (`contact_follow.py`, two players each). One has the same movements throughout; one until frame 83, with both players within 1 cm of the original; one until frame 104, when the ball is
  29 cm away because it left the tackler 0.05 cm differently and bounced a frame later. The replay starts in the middle of the tackler's stride, 1.5 cm off, and that is where this comes from.
- **Faults that these recordings showed in older parts.** A player who leaves a tackle, a duel or a dodge takes the class of his speed with him into his next steps; the port used the wrong rule for the tackle and an old value for duel and dodge, and so the tackler began his run with another movement.
  And a player's room in a contact did not know what he is about: going for the ball, being surprised, or being pushed by somebody who is, all give 30 cm. The depth of a contact was up to 17 cm off because of it, now it is within 0.5 cm in these scenes.
  Who notices a contact is decided by the upward part of the push, and how fast two players close in on each other by the steps they are about to make; the check had only had players who stood. A player close to others, whose body the match follows in more detail, takes more room (37.5 cm, 27.5 when he covers
  somebody) and measures the depth of a hit by his joints; the check had left out just those players. All of it is now compared with moving players too: judge and reach 0 of 5,000 different, room 0 of 176.
- **Not there:** the ways this action ends for a player whom a scene leads (slice E).

**The ball rolls into his own goal.** A player who has the ball kicks it away without being asked when it will cross his own goal line between the posts within 0.6 s: not in the frame of a touch, not right after a pass of his own side, not while his goalkeeper claims it or his reaction time runs
(0x14097A330; `saves_own_goal` in `clearance_way.h`). Where to is the goalkeeper's rule for clearing. Checked with 3,000 made-up situations beside the original: 0 different, 172 of them kicked off the line.

**The rest of the list of what a player does without being asked** (0x14263EC60) was read for its conditions: entries 12, 15 and 16 need a restart, 13 and 14 an order of the team's plan with action 44 before. They belong to slice E.

**Three older rules read the reaction time too** and got a fixed 0 before: a player who waits for the ball gets out of the way of a slow opponent who is about to run into him before he has taken in what happened to the ball (0x140737710; 6,000 cases, 0 different); who leans on an opponent in a duel stays with him while the time runs, touched
or not (0x14077B1F0; 6,000 cases, 0 different); and who has thrown himself into the way of a kick and missed does not begin his next movement before (0x14072A210; read, not compared on its own).

## Into the way of a kick: the block

A defender near a kick throws a leg, his body or, stretched out, himself into its way, by himself: nobody presses a button for it, and a player whom a user steers does it, too (action 14;
`block_choice.h`, `player_frame_block.h`). Blocks occur 1.9 times a minute of open play in the recorded matches.

- **When.** In every frame he looks at the ball, or at the three opponents nearest to it if one of them is about to kick. He goes for a kick that has been struck only after a time that his reaction decides (up to 0.3 s) and
  only if a movement brings him to the ball. After a dodge, before a duel; only out of running, standing and watching.
- **What it looks like.** The movement comes from the rows of the clip table for blocks, by where the ball passes him and how he moves. He turns and glides so that the limb is where the ball will be. The two dives slide on
  after the touch by a share of their way that depends on his speed. Some movements pass into prepared steps, faster for a better ball winner. The ball flies through his arms meanwhile.
- **Checked, choice and movement:** 4,500 made-up kicks beside the original's functions (0x140A08EA0, 0x14072C200): whether, place, clip, side, turn, frames left out, frame of the touch and random numbers equal in all.
- **Checked, together:** a pass at a defender (bk_pass, the passer as recorded): the port begins in the same frame with the same clip; place, facing, all followed joints, random numbers and solid parts equal in the 20
  frames recorded. A shot past a pressing defender (bk_shot), where the original does not block: neither does the port. All other recorded scenes play as before.
- **`practice_test`:** eight kicks at a defender 2.5 to 6 m in front, four of them blocked, none from behind the kicker; put back in the middle of a block the scene goes on bit for bit.
- **Not there:** a block out of a duel; for team mates of a user without full help the rule that they
  block only from close by (the port knows the setting for the steered player only); what the hit ball does to him
  and the entry in the log of touches.

**What may follow what.** A kick ordered during a trap, a skill move, a stagger or a dodge begins as soon as that movement lets go of him, as in the original (0x1407266B0). Until 29 December the port never let it
begin and the button was lost. A tackle or slide may follow a dodge as well.

## A kick that somebody spoils (31 December)

An opponent who is already where the foot goes can stop a kick before it meets the ball (0x140718950, `kick_break.h`). In every frame before the touch the original looks at the opponents near the ball and at who made contact last.

- **He gives up** and goes on dribbling or running: the kick is no longer worth it and the movement can still be left.
- **He swings past the ball:** too late to leave. He plays one of the movements that miss, and the ball stays where it is.
- **Checked:** 8,000 and 1,500 made-up situations beside the original's function, 0 different; each of the three answers comes up in every kind of scene.
- **In the air** (0x1406F9B70, bit 11 of the flags): between two frames of a clip with a jump, or while a blow lifts him. Then he starts no duel, no dodge and no stagger out of a kick, and he stands less firmly. 20,000 made-up cases, 0 different.
- **A header after a push:** when the pushes of the last frames have carried him more than 0.1 m, the ball meets him as it would anybody; a header that does not quite reach never takes the ball.
- **Not there:** the gesture after a kick that was broken off (action 81).

## A kick bent round the opponents (31 December)

When the user's command leaves it free, the original chooses by itself to which side a pass, cross or shot curls: round an opponent in the way, away from the goalkeeper, or towards the receiver's run (0x1406D9A90 with nine rules, about 3,900 instructions; `kick_bend.h`). Until now the
port kicked straight then.

- **Checked:** 6,000 made-up situations beside the original's function, 0 different (`kick_bend_check.py`).
- **In play** (six recorded kicks; the port starts from the original's memory and then follows the buttons alone, its ball is its own):

  | Kick | Player off at most | Ball off |
  |---|---|---|
  | low cross | 0.3 cm | 0.0 cm until an opponent deflects it (frame 26) |
  | short pass | 0.3 cm | 0.0 cm until an opponent deflects it (frame 19 to 23) |
  | long pass | 0.3 cm | 0.3 cm after 54 frames; at most 35.9 cm for some frames in between, cause not found |
  | shot | 0.3 cm | 1.7 cm at most |
  | through pass to player 9 | 0.3 cm | 18.2 cm at most, 10 cm after 54 frames; cause not found |
  | through pass to player 8 | 18.3 cm | equal until an opponent deflects it (about frame 26) |

- Opponents who are not steered stand still in the port, so a ball that one of them deflects in the original flies on.

## Shots at a ball that comes, and orders that wait

The shoot button may be pressed long before the ball arrives. Four shots by a steered player at a pass to him were played by the port from buttons alone, the ball moved by the port as well, and compared with the running
original frame by frame (`player_follow.py compare … alone`; 29 December 2026).

| Shot | Frames | Same clip | Touch | Player at the end | Ball at the end |
|---|---|---|---|---|---|
| first time, along the pitch | 59 | 59 | same frame | 0.0 cm | 0.0 cm |
| first time, across | 59 | 59 | same frame | 0.0 cm | 0.0 cm |
| button during the trap | 49 | 49 | same frames | 1.2 cm | 1.1 cm |
| button after the trap | 69 | 69 | same frames | 1.4 cm | 1.2 cm |

In the two first-time shots the player's random numbers are the same in every frame. The other two start in the middle of a trap (frame 20), where the recording does not tell everything about his body.

- **An order waits also while the ball is nobody's** (0x140933450). It ends when another player owns the ball, when he begins to fall, when the ball has been played or deflected since (kinds 11 and 12 at once, other kinds
  above 8 when it is more than 4 m from him), and at the kick's own touch (0x1409F7CF0, 0x1409323D0).
- **While it waits the stick shows him no way** (0x1409F72C0): he stays where he is, or, with the ball at his feet, goes on the way of his present step. That decides which kicks he may choose: with a moving ball a shot
  counts as free only when he is not on his way elsewhere (part of 0x140833CD0).
- **Off balance after a badly met ball** (part of 0x1408397A0): the clip of the kick is left for a stumble. Ported with the draw.
- **How fast the foot moves** (0x1406E6D10) is taken from his real limbs. They are followed only while he is among the four nearest to the ball and within about 3.9 m; before that the last movement stays. At the touch it is the movement
  of this very frame: the body is posed before the touch is settled (0x14081DA30, then 0x1409F17EB). This decides how much of the ball's own spin is left after the kick, and with it the curve and the choice of the movement. Until 29 December the port used 20 m/s for everybody.
- An opponent who spoils the kick before the touch: see "A kick that somebody spoils".

After a pass the original gives the cursor to the receiver at once, before the ball has left the foot; what the user presses then is meant for that player. The port has one steered player and keeps him (slice D).

## Feet that are led

No clip fits a moving ball exactly. The original hides that by bending the legs: the standing foot goes to a fixed place on the pitch, and the foot that meets the ball goes to the ball. This was
point ME-B6 of slice B, and part of what slice C has to deliver.

| Part | Where | Source |
|---|---|---|
| A leg bent so that a point of its foot comes to a place | `formats/anim/limb.h` | 0x141B27F20, 0x1415C50E0 |
| When a foot is led, where to, how much of it shows | `foot_lead.h` | 0x1406FD740 (standing foot), 0x1406FB580, 0x1406FB8A0, 0x1406FA880, 0x1406FF2E0 (foot at the ball), 0x1406FA7C0, 0x1406FAAF0 (letting go) |
| Feet that stand while clips change, he waits or he glides (planting) | `foot_lead.h`, `anim::Stand` (`PivotInfo`) | 0x1406F19F0 |
| Who asks for it | dribble, trap, kick, skill moves (`FeetOrder`) | 0x1407965E0 and others; 0x1407A1310 for traps |

- **The standing foot** has a place in the clip (`PivothitInfo`) for one frame of it. Where he will be in that frame, and how he will face, gives the place on the pitch. The foot travels there on a
  smooth path at least 13 cm high and no faster than 20 km/h, stays, may roll onto its toes, and is let go when the clip says so, when he has gone 0.43 of his height past it or when the leg would be stretched.
- **The foot at the ball** is led from the frame the clip gives (`HitData`) to the place where the ball will be, in a straight line or on an arc around the hip, and back into the clip afterwards.
- Which facing is foretold depends on the action: kicks and dribbles take the turn under way, traps add the clip's own turn, skill moves the turn that is left. Kept as it is: without a
  turn under way the foretold facing is 0 degrees, whatever way he faces.
- Skill moves lead the standing foot alone. An earlier note here had taken the slide dribble's code (action 5) for theirs.
- **Checked:** scene d, 20 frames beside the original: the goals, shares and ages of both leads equal the game's leg objects number for number.
- **How far the feet are off now**, for the player with the ball, in the frames in which both play the same clip and nobody has touched him yet (29 December; the original runs beside the port, both from one state):

  | Scene | Frames | nine of ten within | most |
  |---|---|---|---|
  | b, dribble with a turn of 95 degrees | 113 | 0.2 cm | 0.4 cm |
  | c, dribble | 89 | 0.2 cm | 0.5 cm |
  | tk_a and cx_a, dribble with an opponent near | 35 and 41 | 0.2 cm | 0.9 cm |
  | trap in the run, the foot goes to the ball | 49 | 0.1 cm | 0.1 cm |
  | trap while standing | 49 | 0.7 cm | 0.8 cm |

  Before, the feet were 7 to 25 cm off for most of a dribble step. The man himself is 0.0 cm off in all these frames.
- **Planting.** While nothing else leads his feet, a foot that is on the ground in the clip (`PivotInfo`) is led too: it stays where the clip has it and gets the height of an ankle that stands. When he waits, it is
  lifted and set down again as soon as the clips draw it more than 1.5 mm along in one frame (0.75 mm with a stretched leg). When he moves, a foot that a change of clips takes 10 cm away in one frame steps there
  through the air instead of jumping. Three oddities are kept as they are: a right foot that lands puts the left ankle into the left foot's record; the test for a stretched leg looks to the same side for both feet;
  the left leg's reach counts for both.
- **Checked:** 6,000 made-up bodies beside the original function: state, frame count, share, place and target of both feet, 0 different (`plant_check.py`). Beside the running original, for the
  player who runs after the ball and changes his way all the time, in the frames before a contact (a defender's foot is what planting changes most):

  | Scene | nine of ten within, before | now | most, before | now |
  |---|---|---|---|---|
  | b, defender of the dribble with a turn | 2.9 cm | 0.5 cm | 17.0 cm | 3.8 cm |
  | c | 1.3 cm | 1.2 cm | 6.8 cm | 2.0 cm |
  | tk_a, before a tackle | 2.2 cm | 0.5 cm | 16.4 cm | 5.0 cm |
  | cx_a | 4.3 cm | 0.5 cm | 16.4 cm | 5.2 cm |

  What is left: the 0.5 cm of every frame is the running form (a layer over the clips, not ported when this was measured); it also lets one step begin a frame late (3.8 cm). The 5.0 cm and up to 16 cm in three other scenes begin when legs
  touch, which the port does not have yet (cause **probable**).
- **The bend** turns thigh and shin about one hinge, the knee's own axis; the hinge stays square to the plane of the clip's leg and to the way to the goal. A goal out of reach stretches the leg and no more.
  Compared with the original function (0x1415C0390, run alone) on 700 made-up legs: 0.2 mm apart in the middle case, 7.5 mm at most.
- **The look takes the pelvis along** (a quarter of its turn), and both ankles stay where they are (0x141B2AE20). Without that the feet were still 2 to 6 cm off while he looked to the side.
- **Two sizes of a player.** The original knows his height / 180 cm (action object +15128) and the scale of his model (0x141AF3180), which differ by up to 1.1 percent. The scale counts only for his pose, for how
  far a clip carries him, and for his paces and clip speeds. Every rule about distances and heights takes the height. The port had handed the scale to about twenty of those rules where the parts are joined;
  the comparisons of single functions could not see it, because each got its number from the original. Found by the running comparison: a foot had 9 frames for its way instead of 8, because its speed came out at
  20.04 instead of 19.99 km/h with a limit of 20. With the right size the tackler's place, 0.2 to 1.2 cm off before in the middle frame of six tackle and slide scenes, is 0.0 cm off in five and 0.2 in one.
- **Hands** (29 December) go the same way with the arm: `anim::lead_hand` bends the elbow about its one axis, `LimbLead` counts how a lead comes and goes, for legs and arms alike. Only the goalkeeper's saves ask for it so far.
- **Not there:** hands led to the ball by outfield players; planting of jumps and of the goalkeeper's own actions (three more ways of 0x1406F19F0, with C3); set pieces.

## The dribble by the table of movements (action 93, 30 December)

A gap of slice B, closed. The original has two dribbles. The one of single steps (action 4) plays a choice of clips for each step. The other one (action 93, `AnimeDataDriven`) searches a table of 24,899 rows, which tells for every clip in which stance it begins and ends,
which foot plays the ball, how far ahead the ball lies and how fast it is afterwards. It is what one sees when a player stops the ball and turns, goes sideways or backwards with it, shields it, or dribbles one way and looks another.

| Part | Original | Where |
|---|---|---|
| when he goes over to it: stop with the ball, turn back by 150 degrees or more at 18.4 km/h or more, shield, look elsewhere | 0x1407C44A0, called from 0x1407A7E40, 0x1407B2D60, 0x1407C00F0 | `player_dribble_run.cpp` |
| which rows fit, and how well | 0x140806F00, 0x140808790, 0x1407F7370 | `table_dribble_rows.cpp` |
| the search: stances, how much he may be moved, which row he reaches the ball with | 0x1407FD110, 0x140802B60, 0x1406ECBB0 | `table_dribble_search.cpp`, `ball_reach.cpp` |
| a frame of the action: begin, follow the row, go along with the ball, wait for it, leave | 0x1407F4D90, 0x1407F7030, 0x1407FD680, 0x1407FE3A0, 0x1407FD030 | `player_table_dribble.cpp` |
| the touch: where the ball goes and how fast | 0x1407FD380, 0x1407F51D0 | `table_dribble_touch.cpp` |
| its place in the player's frame | 0x1406EEBB0, 0x1407FB080, 0x140806E00 | `player_frame_table_dribble.cpp` |

It is **exact** beside the original's functions (`src/tools/me/table_dribble_check.py`, made-up situations inside a match image): search 700 of 700 cases; beginning 700 of 700; leaving 500 of 500; the frame 669 equal, 0 different, 31 where the port says that something is not ported; the touch 494 equal, 0 different, 6 not ported. In 10 of these the last digit of a number differs.
A switch of the game turns it on, the second flag of `feint.o` (on in the game's own file). With the switch on the dribble of single steps has some rules of its own; `dribble_check.py` now runs with it on (results in the next section).

**In play.** The scenes in which the port swung wide now equal the original, the ball being the port's own: `cf_a` 69 of 69 frames (0.02 cm at most), `cx_a` 99 of 99 (0.03 cm; 42 before), and the opponent who shoves him in `cx_a` 99 of 99 (0.09 cm).

**The steady button and looking elsewhere** use the same rules, so both do more now than slow down; before, the port only noted that something was missing.

**Not there:** the commands of the computer's players (skill moves out of the dribble, more ways; slice D); a clip that begins in the very frame in which he goes back to the other dribble is dropped.

**A fault of slice B, found on the way.** Three rules of running and walking ask in which direction a player's team plays: a quick start to behind, a turn the long way round, small steps along the last line. They want a fixed direction along the pitch. The port gave them
the direction from the player to a goal, and to the wrong one. The rules had been checked with the original's own values; what the frame handed them had not. They now work it out from the side he plays for, and the check gives them the side only.

## Dribbling with an opponent near, and a ball that comes high (30 December)

What slice B had left out of the dribble of single steps (action 4). Until now the port said "not ported" there and he went on dribbling as if nobody were near.

| What one sees | Original | Where |
|---|---|---|
| He breaks a step off to go to the other side or to stop, plants the foot, and goes on from there (steps 14 to 17, then 20 and 21) | part of 0x1407AA4E0; 0x1407A7940, 0x1407A7460, 0x1407B2A10, 0x1407B26B0, 0x1407BDAA0, 0x1407C1290 | `player_dribble_opponent.cpp` |
| He cuts past an opponent who is in the way of a step that has hardly begun | 0x1407B8420, 0x1407BE200 | same |
| With a man at his side he keeps the ball close, or takes it over to the other foot | part of 0x1407AD150, 0x1407C0BE0, 0x1407C00F0 | same |
| A first touch that takes the opponent on; some players have one of their own | 0x1407BF870 | same |
| He turns on the spot to stop a ball that comes, or to face a point; how he waits with the ball before an opponent (steps 10, 12, 18) | 0x1407B73D0, 0x1407C3690, 0x1407B01E0, 0x1407ACB70, part of 0x1407ABBF0 | `player_dribble_turns.cpp` |
| A ball that is too high for his feet: he brings it down with a trap instead | 0x1407B3470 | `player_dribble.cpp`, `player_frame.cpp` |

**Beside the original** (`dribble_check.py`, all steps that a match uses, opponents placed near him, his abilities, number and time since a dodge made up): 3,200 cases, 3,101 equal, 19 different in the last digit of a number only, 80 not compared (the trap for a long pass, which makes up 3 of 100 cases; frames that another rule ends before the choice; the two oddities below).
A trap for a high ball is only asked for there; which trap it is, is the search of `trap_check.py` (131 of 131, 136 of 136 and 145 of 145 equal).

**In recorded scenes** with the port's own ball: a defender slides in (`sl_a`, `sl_b`), the attacker breaks his step off and goes past him with steps 14 and 20. He now equals the original for 23 of 23 and 74 of 74 frames (0.01 cm at most); before, he left it after 13 and 10 frames.

**Not there:** the trap for a long pass onto his run (kind 1; nothing in the port orders it yet), the computer's own command to shield the ball (slice D), and the gestures. Before every frame of a dribble the original also asks whether a small scene in play begins (actions 82 and 83, class `InplayDemo`). They were read, not ported: 82 needs a state of the player's record that means he is hurt (probable), 83 is a gesture after a shot or a pass of his own or an opponent's, or a runner behind the defence who asks for the ball. In the made-up cases neither ever began. They belong to the presentation of a match (row ME-B11).
Two oddities of the original are left out and named in the code: after a trap or the table dribble has taken over, the original can still go on in the same frame and put a running clip over it. In 3,200 made-up cases this came up twice, in a recorded scene never.

## The sprint button while the stick rests (31 December)

He stops with the ball, or stands still without it. Three commands, by how the button is used:

| Button | Command | What he looks at |
|---|---|---|
| pressed | 17 | nothing of its own; he looks as he otherwise would |
| held for 8 frames, both sticks at rest for 4 | 19 | with the ball the goal he attacks; when that is up to 20 degrees off, straight up the pitch, and from 50 degrees on, sideways. Without it where the ball is in 10 frames |
| the same, and pressed once before within 17 frames | 18 | straight ahead |

- **Read:** the unit `MoveStopFront` 0x14260E268 (its message 0x1408B6810), and what he faces, 0x1409F2990 with 0x1409F2820. Its neighbour `MoveStopGoal` 0x14260E300 never acts in this version: a byte of the game's
  data (file 43, +9) turns it off. While a goalkeeper has just let the ball go and nobody else has touched it, only command 17 comes. A ball that comes and command 19: he takes it so that he faces the goal (0x1409F8A50).
- **Port:** `stop_command_from` and `face_while_stopping` (`player_command.h`), one more line in `trap_order.cpp`. The stop itself is the dribble by the table, which was there already.
- **Checked:** 24,000 made-up frames of buttons, 0 different; what he faces, 400, 2 different in the last digit; ways to take a ball with the three commands among the others, 4,000, 0 different.
  Beside the running original with the ball, six recordings: the same steps and clips in every frame and 0.0 cm off in five. Without the ball, two recordings with two players: the stop begins in the same frame with the same
  movement. A goalkeeper with the ball in his hands stands as before; only a number of the request changes.
- **The sixth recording** (to the goal out of a turn of 110 degrees) turned with another clip as long as the port measured every distance afresh; with the kept distances (next section) it plays the original's.
- **The comparison itself** had two faults, both corrected: the direction of the last step was not handed over at the start, and "sent to where he stands" was read as a way of a few hundredths of a millimetre.
- **Not there:** the steady button's own part in it (message bit 24).

## Distances that are up to five frames old (31 December)

The original does not measure in every frame how far each player is from the ball and from the two goals. It keeps these numbers, and nearly everybody who decides goes by them (`kept_distances.h`, from 0x140457070, 0x14045B420 and 0x14045B090).

| What | Measured |
|---|---|
| player and goal, goal by goal | every fourth frame, one goal after the other |
| player and ball, ball and goal | every fifth frame while somebody has the ball; without an owner more often, the faster the ball, from 60 km/h in every frame |

- **Port:** `KeptDistances` is a part of the state (saved, put back, in the checksum). About 125 of the ported functions read it now, each where the original does; the getters are named in the header. The rest measures afresh, as the original does there.
- **Checked:** every check whose inputs changed ran again beside the original with kept values that differ from the true ones: no difference that was not there before. 160 followed scenes are as before, and the sixth recording of the section above is equal.
- **Found on the way:** which of two players gives way more when they push goes by the first man of each team, not by who is nearest (a placeholder until now); and a goalkeeper's hands count as "on the ball" from a flag of their own.

## Who has the ball

Two rules of the original, one or the other in every frame: what a touch does (0x140A18810) and how the owner loses the ball without a touch (0x140A19290, `possession.h`).

- A dribble's touch and a taken ball make him the owner, a kick and a deflection make it nobody's.
- Without a touch he loses it when he falls, when a kick is broken off or has missed the ball for 0.1 s, when an opponent right in front of him takes it, when it lies behind him and
  is too far (4 m to the side, falling to 1 m right behind him), or when it is more than 30 m away. Off balance he loses it as soon as an opponent is clearly nearer.
- **Checked:** 44,000 made-up cases beside the original's function, 0 different. In 11,334 recorded frames of the game in which somebody had the ball and nobody touched it the original
  took it away once, the port too, in the same frame.
- **An opponent who gets there first** (30 December, 0x140A17E50): with the ball more than 1.5 m away the owner loses it to a presser who will have it 0.2 s sooner, stands between him and the ball on its line, looks where he goes, and is clearly nearer to where it is played next.
  1,500 and 3,000 made-up cases with such an opponent, 0 different.
- **Not there:** skill moves in step 26; restarts.
- **The side that has the ball** (0x1404FE9C0, `BallHistory::side`) stays known while nobody owns it. It decides whether the sticks make commands to dribble or to run (0x1408AF750), and how fast a man without the ball may
  get. Followed beside the original for 44 frames after a pass: 0.0 cm. The other side also gets it when its first player will be there
  half a second to a second earlier (`side_with_ball`).
- **The opponents' last line** is the place of their rearmost outfield player (seen in three images); the rules that ask for it got the halfway line until 29 December.

## Where players meet the ball, and who looks when (30 December)

Each of the 22 players keeps in mind where he will meet the ball and how long that takes. Pressing, duels, blocks, saves, the ownership of the ball and later all decisions of the computer's players ask for it. Until now the port put "who is nearest" in its place.

| Part | Original | Port | Checked beside the original |
|---|---|---|---|
| where he meets a ball that rolls, flies, is led by an opponent or is about to be played, at a sprint or a run | 0x140677700 | `ball_meeting.cpp` | 10,000, 0 different |
| how soon a trap or a tackle can touch it | 0x1406B3D60 | `trap_rules.cpp`, `tackle_choice.cpp` | with the estimate of a run, 1,500, 0 different |
| when he looks anew: at a touch, and otherwise every tenth of a second, five groups of players in turn | 0x14092ED30, 0x140928120 | `ball_plans.cpp` | 3,000, 0 different |
| what the others know of it, renewed the more often the faster the ball is | 0x14045E0D0 (its first list), 0x140457070 | `ball_plans.cpp` (`list_arrivals`) | in the scenes below |
| who has the ball or is about to have it, and which opponent each side has to reckon with | 0x140457070 | `next_play.cpp` (`note_holder`) | 3,300, 0 different |

- **Beside the running original, all 22 players:** 58 frames of open play with a trap and a dribble, and 48 frames of a wide shot. In every frame the next place, the next player, who is expected to have it, who is about to have it, the side and all times of arrival are equal (2,332 of
  2,332), and so is each of the 567 answers of a player who had just looked. The port got the original's players and the original's first men in each frame; it did not run on by itself.
- **The order in a frame** is measured: at its start everybody is told what the frame before has left; then the players in turn decide, look anew where they meet the ball and ask their bodies for a movement (0x140928FC0); then the side is settled (0x1404FE9C0), all move, touches count, and
  the board comes last. An earlier version of this page had the looks before the decisions. How far a player comes with a stop is also a frame old when he looks (`BallPlan::stops`).
- **Found on the way, all corrected:** the frame of a player's touch stays readable for the others after his last touch (the port set it to 0); right after a change of owner the next place moves only a tenth of the way, and a time without any owner counts for that, too.
- **What it replaces:** "nearest to the ball" for the opponent who is about to have it (block), whom a presser goes for, whom a tackle and a slide are aimed at, and for a goalkeeper who may stay down because somebody else gets there first (0x140757FB0, 0x1407706A0). The recorded tackles, slides, duels,
  presses and the ten saves stay as they were.
- **Placeholder:** whom each side counts on to be first (team data +120, 0x1404F0E50 with a weighted list of 0x14045E0D0, about 3,000 lines) belongs to the tactics of slice D. The port names the first by the times of arrival (`name_first_men`). The original often names nobody for the side
  without the ball: 0 of the 106 frames had the same two names.
- **Not there:** the same rules around restarts (slice E); how a player who goes for the ball is told so by his decision (slice D).

How long ago he left a stagger, a duel, a tackle or an action with the ball is counted as in the original (0x1406EB440). It makes crossfades slower for 20 frames after a stagger and keeps a
tackler's marks for 11 frames. The counts equal the game's memory in 28,893 followed frames except 10, all of them of an action that was not ported then (93).
When a limb reaches out for the ball is read from the game's own table (`DangerData.bin`); for every clip it equals the original's reader.

## Steps

| Step | Content | First question |
|---|---|---|
| C1 | bodies: overlap of trunks, push, stagger, fall, dodge, duel | do recomputed overlaps equal the recorded ones? |
| C2 | defending: commands without the ball, tackle, slide, block, dive; who wins the ball; style of a defender | which record of a contact makes a foul (needed in E) |
| C3 | goalkeeper's movements | do his classes share the search of the kick and the trap? (Answered below: no, but they share one of their own.) |
| C4 | what goalkeeper and defender are asked; being led onto a pass; the look | how many of the seven strategies does one against one use? |

The opponent of C1 and C2 has no mind of his own: he is steered by a second pad or stands (**placeholder**, removed by C4 for one defender and by D3 for all).

## Size of the goalkeeper (bounded look, 29 December)

Measured by following the calls of his classes in the program, each function once, without what is already ported or shared with outfield classes. Sizes are **confirmed** as counts; what a step of a save is for is a **guess** until it is read.

| Part | Instructions | What it is |
|---|---|---|
| his own way of moving (0x140714AD0, 0x140708750) | 14,100 | steps, side steps, setting himself |
| which save (0x14076ECB0 with the search 0x140769FE0) | 14,600 | choice of the movement that reaches the ball |
| the save itself: seven steps and what runs every frame (0x1407506B0) | 18,700 | flight, contact, landing, getting up, ball in the hands |
| the rest: before the save, throw, punt, drop, pick up, clear away, feint | 14,000 | 13 classes with small parts of their own |
| **C3, movements** | **61,400** | 294 functions; 46 of them hold 48,800 |
| his decisions for one against one and penalties, only his | 25,900 | when to come out, where to stand, which save is asked for |
| the same, shared with the decisions of outfield players | 24,500 | needed again in slice D; paid once |
| **C4, decisions** | **50,400** | without the throw to a team mate (17,500, slice D) and what serves free kicks (slice E) |

- **The first question of C3 is answered.** Catching, punching, turning away, snapping up, scooping out and blocking share one body of code; each further kind adds 14 to 710 instructions. They do not share the search of the kick and the trap as
  a whole, but 104 of the 294 functions call 48 functions that are ported already (reach of the ball, parts of the body that touch it, the player's trunk, random numbers, rules of movement).
- **Needed first:** nothing of slice D for the movements. The decisions need the times of arrival of ball and players; they are there since 30 December.
- **Material.** 35 recorded matches (380 minutes) hold about 160 saves and catches of goalkeepers with his place, movement and the ball in every frame (code 78 with clips such as 1370, 1436 and 1437: 82 times; code 67 with 1370, 1890 and 1916: 81 times; which code is
  which kind of save is **probable**, from the clips). They serve for choice, place and requests. The seven steps need the game's full memory: shots at the original's goalkeeper are recorded in the emulator from `trap_90`.

## Beside the running original, with the user's own buttons (31 December and 1 January)

Until now the port had been compared with scenes of the emulator and with single calls. Here it plays beside the running game: the lab copy in Free Training, eleven opponents of the computer (level Top Player), the
buttons and both sticks of the user's man given to the game by the debugger, everything recorded in every frame. The same buttons and sticks go into the port, the opponent and the ball come from the recording. How
the lab does it: `docs/me/vm-lab.md`. Tools: `live_cuts.py`, `live_stretches.py`, `live_kicks.py`. Recordings: `mx1` and `du4` (steered play against opponents), `rs1` (gestures of the right stick), `du1` (duels, without the orders).

**How it is counted.** Every twelfth frame of a cut is a starting point, from which the port goes on alone for up to 70 frames. Left out are frames in which the original itself leads the man (to a free ball, work 5:
slice D) and those in which he only acts as goalkeeper. A start needs ten frames of moving or watching before it, because a running movement is not completely recorded.

| | `mx1` | `du4` |
|---|---|---|
| starting points | 542 | 236 |
| same movements to the end of the stretch | 485 (89 %) | 204 (86 %) |
| within 5 cm to the end | 430 (79 %) | 187 (79 %) |
| frames with the same movements, quarters | 39, 70, 70 | 42, 70, 70 |
| frames within 5 cm, quarters | 34, 68, 70 | 41, 70, 70 |
| length of the stretches, quarters | 50, 70, 70 | 54, 70, 70 |

On the first evening 381 and 125 stretches stayed within 5 cm. These are distributions, no proof for every situation: two recordings of one player's settings on one pitch.

**How deep the bodies overlap (C-1)**, from ten frames after a start on and as long as both sides show the same movement in the same place (1 cm): 570 frames of 26 cuts, contacts of trunks and of legs (measured
again on 1 January with the plain body's legs and with depths to a thousandth of a millimetre; the figure before, 279 of 377, was of trunks only and rounded). The other man is the original's in all of them. The depth is within 1 mm in 417 (73 %; **99 % is asked for and stays the target**), within 5 mm in 486, within
2 cm in 529. By kind of frame:

| Kind | Frames | Within 1 mm | Within 5 mm |
|---|---|---|---|
| trunks, hands and feet with the clip, both men's place within 2 mm | 272 | 255 (94 %) | 272 |
| trunks, hands and feet with the clip, place 2 to 10 mm off | 128 | 106 (83 %) | 124 |
| trunks, a hand or foot of the original 5 cm or more away from its clip | 138 | 56 (41 %) | 90 |
| the original counts a leg, or the port does and the original does not | 22 | 0 | 0 |
| a third man | 10 | 0 | 0 |

- **The rule of the overlap is exact.** Fed with the trunks as the original itself has them in the two recordings, it gives the original's depth in 5,248 of 5,250 cases within 0.1 mm, in 5,244 within 0.01 mm. So a wrong depth in play is always a body that stands or leans otherwise, or a leg.
- **What the ragdoll does to arms and legs, confirmed in the emulator:** the same scene of a presser and a man with the ball was played by the original twice, once with the ragdoll's step (0x141B2EEA0) switched off. With it the right hand is up to 69 cm and the right foot up to 75 cm off its clip, without it
  3 cm and 2 mm.
- **Corrected on 1 January: how much it changes the depth is not shown by that.** The two runs had the same depth for eleven frames and then 11 to 214 mm of difference, but a control (state `s5_c98`, players 5 and 21, 26 frames) shows what "switched off" means: with the step the 16 parts of the finer body stay
  with the joints (feet 12 cm from the nearest part's middle in every frame); without it they drift away, 0.4 m after 8 frames and 0.9 m after 25. The step is what makes the physical body follow the animation. So runs without it are no stand-in for the port, which puts the body exactly on the animation.
- **In the running game it is probable, not confirmed**, for the third and fourth kind above: the feet and the belly lie on the clip while an arm is 40 to 87 cm away from it and the chest follows by 1.5 to 3 cm (cut 01677, 52 of the 82 misses of the third kind); legs of the original that touch are apart again in the
  next frame (cut 08972, 20 of 22 of the fourth). The ragdoll cannot be switched off there.
- **The other 49, looked at one by one on 1 January.** 39 of 1.0 to 7.9 mm (the 17 of the first kind and the 22 of the second): the man's own trunk stands or leans 0.9 to 10 mm elsewhere, 19 by place and 20 by posture, and the depth is off by at most 0.5 mm more than that; none crosses one of the limits
  (0.05, 0.06, 0.16, 0.23, 0.26, 0.46 m). In frames where the hands and feet lie within 2 cm of the clip and the place is right, 210 of 214 depths are within 1 mm; 13 of the 17 have a hand or foot 2 to 5 cm off. One of them decides something all the same: in cut 06455 the original's man turns in the duel because he
  faces 20.046 degrees away, the limit is 20, and the port's is about 0.05 degrees less; nine frames later the two play mirrored movements of the duel. 10 with a third man, whose legs the recording does have (an earlier text said no): in 7 (07289, 08075, 08235) the contact is 4 to 9 cm from the steered man's own shin and
  19 to 34 cm from the third man's visible one, who is stumbling or in another duel; in 3 (11933) the depths fit the finer body for the steered man with the pose of the frame before, and who has it is not recorded.
- **Limits crossed by the others:** 11 of the 82 with a limb held off, 7 of the 22 with a leg on one side, 3 of the 10 with a third man, mostly the one at 0.46 m (stagger, trip).

**How meetings of two bodies end (1 January).** The port from a start before the meeting, compared to 45 frames after it, by the list of actions of each man.

| Scene | Port plays | Result |
|---|---|---|
| tackles `cx_a`, `tk_a`, `tk_b`, `pt_a`, `pt_b`, `pt_sf` | both men; the ball too, but for `tk_b` | same winner, same reactions in all six, the frames up to 3 apart (`pt_sf`: 2 earlier from before the contact, and the ball is trapped 7 later). `pt_b` is equal for 104 frames, then the original's man takes the ball in the last three |
| slides `sl_a` to `sl_d` | both men and the ball | the same falls in the same frames |
| shove `cx_b`, no contact `pt_c`, `pr_far` | the same | equal |
| duels | the same | `pr_fast` equal; `pt_sb` equal for the 50 frames recorded; `pr_near` one man lets go 7 frames earlier; `pt_sr` ends 7 frames later; `pt_s` 22 frames instead of 66, but the run-up differed before; `du_a` a second stagger is missing |
| running game, 20 meetings of the cuts `mx1` and `du4` whose start is clean (place within 1 cm, same clip) | the steered man | 17 the same in every run (36 of 39 runs). The other three are duels: 02187 one hold of 1 frame instead of 2 and a later one missing, 06455 54 frames instead of 35, and 48 in one piece instead of 3 and 25 |

With the ball played by the port as well, more of the live runs part, because the recorded players then do not touch the port's ball; those runs say nothing about contacts and are not counted.

**Who reads what the ragdoll moves.** In three states (`f0090` of a stretch from S5, `s5_c98`, `s5_c106`, the last two with contact) one frame was run with and without the step and every function noted that reads a changed value in the next frame, outside the physics and the posing: who is near (0x140463E80), the
start of a duel and its hands (0x140775BC9, 0x140776BF0), the belly (0x1406E5FC0), gestures (0x140809144), feet on the ground and their speed (0x1408BFE65, 0x1408C0581, 0x14092F6D0), a foot near the ground (0x140928FC0, called from the thinking step; dirt, probable), and in one state each the two unnamed readers of a hand's place
0x1408450D5 and 0x140844ED7 with 0x1407B0DBD. None is a method of a `match::ai` class. Three single frames, no proof for all situations.

**A fault of the comparison, found on 1 January:** a man who is led by the recording had no heels and no toes, because these are not in it, so no leg of the port's man could meet his foot. Now they stand to his ankle as the port's own pose of his clips has them. In one scene (18304) a
tackler's foot brings the dribbler down in the original; the port let him dodge on, and with the foot there he stumbles and falls with the same movements in the same frames, within 6 cm for 24 frames. In two starts of one other scene the feet now touch a frame early: the gap there is
1.2 cm, less than the accuracy of a led man's foot. The tables above are measured again with it. Over all cuts, 644 frames have a contact of any part in the original and 638 of them have it in the port, always with the same man (before: 626 of 641). 13 frames have one only in
the port, eight of them right after a contact of legs: in the original its physics moves the legs apart at once (ME-C4).

**A presser and a man who stands with the ball** (1 January, scenes `pt_s`, `pt_sf`, `pt_sr`, `pt_sb` in the emulator, both on their own in the port). From the front he tackles by himself, wins the ball and traps it, the other one is surprised: from frame 16 on the port plays
the same movements in the same frames for 140 frames and ends 3 mm away. From the side the owner turns his body between and a duel begins: the same for 100 frames, within 1 cm; the duel then goes other ways. From behind likewise, for 105 frames. A scene in which the presser had been put exactly behind the ball
showed how little decides: 2 cm to one side, and he goes round the other way.

**What the running game showed that the scenes had not:**

- **A contact begins with the trunk, the finer body only answers when both men have one** (0x140463DB0), its parts are asked in the original's order, and the push back happens before the new push (`set_back`).
- **Taking the ball off an opponent** (0x1409F8220, 0x1409FA400, 0x1409FA720): a user's man who presses or runs at a man with the ball takes it by a trap when it comes into his way, without a tackle. A trap that found
  nothing is looked for again (step "may look again"), and while he presses it is asked for in the original's order.
- **After letting go of the press button he goes on for four frames;** the way of a press is kept between two decisions.
- **Style and eyes without the ball** (0x1409F3930, 0x14094F790): how deep he bends depends on the ball's distance, and whether he runs with his eyes on the ball on where he runs. On both recordings the rule gives the
  original's answer in 567 of 572 cases of "yes", 411 of 411 of "no", 308 of 311 of "follows the ball". A third case, across the pitch (0x140966400), is not ported: there the port says no, and 50 of 502 frames differ (ME-C10).
- **A man steered by a user may use his full pace**, the others 0.93 of it (0x140479470); the class of speed at the end of a trap is that of 0x14081E340.
- **"Somebody between him and the ball"** (0x140A4FF30) is asked with a width that depends on the question: 1 m to each side for most, 0.5, 0.4 or 0.3 m for a tackle, 1.5 m for one more.
- **A kick knows more of the others** than the scenes had needed: how fast and which way the receiver runs, whether he sprints, how near the opponents press, the surface of the pitch, and the speed of the foot at the touch of
  this very frame (0x1406E6D10 at 0x1406EE2EB). Of 15 live kicks 10 leave the foot within 5 cm/s of the original's when the port starts six frames earlier and is told the original's receiver (the choice is slice D). Two more have the same
  movements and leave it 0.1 and 0.4 m/s off, through a length of the receiver's own plan that the recordings do not hold (probable). One is ordered 32 frames ahead while the original leads him to the ball (slice D). In one two men head the same ball and the opponent's head wins it, which the comparison
  cannot show, because the opponent only repeats what he did. In the last one the opponent's foot grazes the ball by 1.2 mm in the port and not in the original, so the drawn kick is dropped.
- **A goalkeeper clears the ball off his own goal line by himself** (0x140979920, first seen live on 1 January). The port decided so in the same frame and in the same direction, but then looked for the kick a second time and lost it, asked again in every frame of the kick, and aimed farther than the original,
  which gives only a direction. All three are put right: from his trap on, through a change of step to the clearance, 25 frames are within 1.1 cm with the same random numbers, and the ball leaves within 3 cm/s.
- **The slip when a dribbler cuts the ball another way** compares the ball's new speed with the one before the touch. That speed is part of the match's note of the last touch (+92, written by 0x140A17B30); 149 of 150 recorded touches agree.
- **The goalkeeper's own steps** ask four things the match knew already: that the last touch was a free kick, when an opponent reaches the ball, the last point of his way, and the penalty taker's movement. The movement that had been called "waits for his own
  restart" is the goalkeeper's before a penalty.
- **Rules for a whole side that a user plays** (0x140A55D40): some hold for every man of that side, the computer's men too, and most only up to a certain value of one of the user's settings (probably that for changing the player).
  Ported: blocks from near only, the goalkeeper who does not run out or guess at a penalty by himself, the reaction time, and which tackles count for a stagger (only that of the steered man). The others belong to slice D.
- **A lifted body** (0x1406E3D80 and the trick over the opponent) counts as in the air for the judge of contacts.
- **He straightens up in every action that is not plain moving** (0x1406E6410): the lean of a runner, pelvis and belly, goes back to 0 by 120 degrees a second. The port had kept it, and so the feet of a tackle begun
  out of a run were 7 to 10 cm off; now they are within 0.1 cm until the legs of the two men meet.
- **A turn under way ends when he takes a trap movement** (0x14079C2D0), and the standing foot of a trap turns with the share of the clip up to where that foot may turn, not up to the end of the planned time (0x1406FD740). One trap had
  its foot 25 cm off through these two; it is exact now.
- **A clearance from behind the own goal line** goes where he looks; the port had turned it aside.

**What still separates the stretches**, by the frames in which it begins: the third case of the eyes (ME-C10); contacts whose depth depends on how the body stood before the recording began, or on the ragdoll that pushes a leg away (ME-C4); the choice of a standing movement by random numbers in a few
starts; single cases seen once (`private-reference/me/port-c/notes.md`).

**The right stick.** 72 gestures over 13,026 frames: 28 of 29 skill moves are ordered in the same frame, with the same number and side. In the one other case the stick alone would ask for the same move a second time,
13 frames later; in the whole frame that has no effect, he does what the original does for the 70 frames compared.

How the moves go on (`rs1`, 26 of them, the port on its own from ten frames before the order, for 60 frames): 23 play the same movements to the end of the move, 22 stay within 5 cm until then, 19 play the same movements to the end of the
60 frames. Of the other three, two start from a run that has only just begun and are 4 and 6 cm off when the order comes, one leaves the move a frame early. This is a distribution of one player on one pitch. What had to be added for it:

- **The right stick alone, with the ball** (message 0x4A), is a dribble by the table (action 93). The frame in which the stick has just been pushed is marked in the message (bit 25), and that asks for movements that slide the ball to a side or cut
  behind the leg. The original keeps this wish until he has begun such a movement, also when the stick is let go before (0x1409323D0, 0x1409F4DB0): `flick_order.cpp`.
- **Out of the table into a skill move** (0x1407D9210, 0x1407FB9B0): whether he counts as standing or as turning depends on the row of the table that he plays.
- **Out of a skill move into the table** (0x1407D29A0, 0x1407D4D00, 0x1407F4D90): out of a double touch or an inside-outside a feint of the table takes him to where the stick points, if that lies 40 degrees or more from the move's own way; out of a turning
  step-over he goes along with the ball.
- **A turn asked for in the frame in which an action ends** is dropped with it (0x1406EB440).

Not there: the slide with the ball (action 5). Only the five parries of the game (commands 36 to 40) lead into it, which a player with simple commands cannot ask for (ME-B11); the port dribbles on instead and says so.

## State of slice C on 1 January, measured

156,000 instructions of the original are ported against 120,400 estimated on 29 December (the table below); about 20,000 are open. In the 43 hours since that estimate the time went into reading (13.3 h), checking (13.5), writing (7.2), building and
committing (4.0) and taking up the thread again (4.8). Done: the ball that hits a player, the choice of a save, the seven steps with landing and second save, the goalkeeper's own steps, what he does before a shot and after a catch, throw, punt and drop, his decisions in open play.
Done since (31 December): penalties (criterion C-10 names them, so they count to this slice), the tackle a pressing player makes by himself, the remaining dodges and the way round a man, everybody's reaction time and the surprised player, the clearance off the own line.
Done on 31 December and 1 January: the comparison beside the running game (section above) and what it showed. Open, in this order: stored rows, planted faults, the folder for the user's test, the full pass.

## What is left of slice C (29 December, at the pace measured so far)

**The pace.** From 27 December 11:41 to 29 December 14:10: 50.5 hours, of which about 30 worked and 20 stood still (usage limits, nights). Ported in that time: 74,900 instructions, so about 2,500 an hour, tests and documents included; the
roadmap had reckoned with 7,400, a pace of slice B that counted shared code more generously. Of the hours since the night of the 27th, 11.0 of 26.2 went into waiting for the original in the emulator while nothing else was done.

| Work | Instructions | Hours at the old pace | Hours without idle waiting | Closes with |
|---|---|---|---|---|
| Rest of C2: spoiled kick, tackle out of pressing, three more dodges (the ball that hits a player is done) | 7,400 | 3 to 4 | 2 to 3 | checks per rule, ball path of a pass that hits a man |
| Save: choice, seven steps, landing | 33,300 | 13 to 14 | 9 to 11 | the original's saves replayed, ball's new speed equal |
| Goalkeeper's own way of moving (**done** 30 December) | 14,100 | 5 to 6 | 4 to 5 | his recorded steps followed |
| Before the save, throw, punt, pick up, clear away, feint | 14,000 | 5 to 6 | 4 to 5 | per kind |
| His decisions | 50,400 | 20 | 14 to 16 | requests equal in recorded matches |
| Joining, demonstration, planted faults, full pass, report | | 4 to 6 (guess) | 4 to 6 (guess) | criteria C-1 to C-11 |
| **Sum** | **120,400** | **50 to 56** | **37 to 46** | |

**The order that matters (critical path):** save, then his way of moving, then his decisions, then joining and the full pass. The first thing to play after the save: shots at a goalkeeper who is told where to go.
Beside it, in any order: rest of C2, the smaller keeper actions, sorting of the unnoticed planted faults, the steady button.

**Blocks the merge:** the goalkeeper; the stored rows of the `match_port` test, which have an older layout; the full pass on the unchanged tree.

**Stays tracked and does not block:** differences of 1 to 4 cm in followed scenes, a running-start clip left 12 frames early, a stumble one frame early, chest and head up to 6 cm off while running, the five-second target of slice B (measured again after slice D), unnoticed planted faults
that do not touch play.

**Sharp turn back with the ball** (found 29 December): ported on 30 December, see "The dribble by the table of movements".

**What makes it faster without less checking**

- Recordings of the original run in the background, in a queue, also at night, while the next part is read and written. Two at a time; the emulator is four to ten times slower when the machine is overloaded, so more than two gain nothing.
- Recorded matches are used before the emulator: they hold every goalkeeper's movement, place and the ball in each frame.
- Between packages only the checks of the parts that changed; one full pass at the end of the slice (rule of the main session: it says when one runs, no emulator beside it).

## Acceptance criteria (proposal, before any code)

- **C-1 Overlap.** For recorded pairs of bodies the port finds the same trunk contacts as the original: same pairs, depth within 1 mm, direction within 1 degree for 99 percent. What is missed is listed by cause.
- **C-2 Push and share.** From the original's contacts the port gives the same share and the same displacement, bit for bit, on made-up and recorded pairs.
- **C-3 Actions.** Stagger, fall, dodge, duel, tackle, slide, block and dive: rules, clip choice and random draws equal the original on made-up and recorded inputs, as B-2.
- **C-4 Goalkeeper.** The same for his actions; the frame, the body part and the ball's new speed of a save equal the original in every offline scene.
- **C-5 Requests.** What the goalkeeper, one defender and a steered receiver are asked for equals the original's request in recorded frames; share of equal frames reported by kind.
- **C-6 Beside the original.** The port decides beside the original in running frames with contacts, tackles and saves, on every image that has them.
- **C-7 Followed players.** As B-9, with two players near each other, and again in the scenes of slice B where being led onto a pass was the gap. Reported as a distribution.
- **C-8 State.** Both teams' players in the one `MatchState`; copy, restore and repeat give equal bits.
- **C-9 Planted faults** for every package; what goes unnoticed is written down.
- **C-10 Demonstration.** One against one with two pads after C2; penalties and one against one with a goalkeeper of his own mind after C4; tests V2 and V3 in `docs/playtests.md`.
- **C-11 Production rules** as A-11.

## Material

- Offline: the scene above, kept as three states (60, 98 and 106 frames into it) in `private-reference/me/port-c/`; contacts by `ct.py` in `private-reference/me/tools/`.
- Missing: images of a goalkeeper's save and of a slide tackle. The lab can wait for them (`lab_run.ps1 -DumpKind`), or a scripted player can bring them about in Free Training.
- PS4: not used so far; nothing on Windows was unreadable.
