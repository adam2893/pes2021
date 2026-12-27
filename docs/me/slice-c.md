# Slice C: an opponent and a goalkeeper (contacts of M3, M6, tackles of M8)

Draft of 2026-12-27, written while the last checks of slice B ran. Track C. Goal: one player against one defender, and a goalkeeper in goal, in portable code. Ported so far: the overlap of two trunks and the push (`src/game/match/body_push.*`, branch `worktree-me-slice-c`). Sizes and hours: `roadmap.md`, "Slices C to E in steps, with hours".

## What slice B taught for the order of work

Most of the last differences of slice B were decisions of the computer that act on a steered player, too. They are therefore read first, not last:

1. **Being led onto a pass** (request kind 5; 0x140514500 from 0x14094E0E0, seven strategies in 0x140945EC0; 18,079 instructions in the count, about 8,150 ran). It affects a third of all starts followed in the running game.
2. **What a player looks at and what his steps keep in view** (0x1409F4D40 with 0x140A01BE0, 22 kinds; 0x140515610). It turns the trunk, and the trunk decides about turns with the ball.
3. **How a defender stands** (rest of 0x1409F3930: styles 4 to 6).

## How two bodies meet (read on 2026-12-27; seen in five frames)

Scene: image s5, player 5 dribbles, opponent 21 comes from the side.

- **The push** is 0x1408C48C0, late in a player's step, after his own movement and before his place is published. Its parts: fixed things such as goals, nets and boards (0x1408C2760), other players (0x1408C31C0), contacts of his limbs (0x1408C3D10). **Confirmed** by reading.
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

## Steps

| Step | Content | First question |
|---|---|---|
| C1 | bodies: overlap of trunks, push, stagger, fall, dodge, duel | do recomputed overlaps equal the recorded ones? |
| C2 | defending: commands without the ball, tackle, slide, block, dive; who wins the ball; style of a defender | which record of a contact makes a foul (needed in E) |
| C3 | goalkeeper's movements | do his classes share the search of the kick and the trap? |
| C4 | what goalkeeper and defender are asked; being led onto a pass; the look | how many of the seven strategies does one against one use? |

The opponent of C1 and C2 has no mind of his own: he is steered by a second pad or stands (**placeholder**, removed by C4 for one defender and by D3 for all).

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
