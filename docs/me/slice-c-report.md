# Slice C: report

Opponent and goalkeeper (M5). 2026-12-27 to 2027-01-01. Criteria, tables and limits in full: `slice-c.md`. Evidence about the original: `findings.md` and the same file. Track C.

## In plain words

**Two people can play one against one, and there is a goalkeeper.** With a keyboard and controllers a defender presses, tackles, slides, blocks and holds an opponent off; whoever is hit staggers or falls as in the original, and a ball that meets a body bounces off it. The goalkeeper keeps his
place, comes out, saves, gets up for a second save, picks the ball up and brings it back into play by himself or by the user's buttons. Penalties are taken and saved. A player who shields the ball, turns on the spot or cuts it sideways now does it with the original's own movements.

Everything that moves is computed by new portable code from the animation and tuning files of the user's own installed game. No recording is played, and no part of the original program runs.

Why it matters: from here on every action a player of the original can carry out in open play exists once, behind one request, whoever asks for it. What is missing for a match is the mind of the computer's players and the referee.

Not there yet: team mates and opponents who decide by themselves (slice D); throw-ins, corners, fouls, bookings, a match with an end (slice E). A user's man who waits for a pass is not led onto it, as he is in the original (slice D begins with that).

## Coverage

156,000 instructions of the original are ported in this slice; 120,400 had been estimated on 29 December. The estimate had missed the dribble by the table of movements, an opponent near the dribbler, penalties, the surprised player and what the comparison with the running game brought up.

| Part | State |
|---|---|
| Two bodies meet: contacts, push, stagger, fall, being held off | ported |
| Standing tackle, slide, press, block, dodges, duel, surprise | ported; the slide that the computer makes by itself: slice D |
| Goalkeeper: choice of a save, its seven steps, landing, second save, the ball in it | ported |
| Goalkeeper: own way of moving, place, coming out, picking up, clearing, throw, punt, drop | ported; to whom he throws: slice D |
| Penalty: taker, aim, goalkeeper; both sides by a user or the goalkeeper by himself | ported; aiming in steps (a setting) is not |
| Dribble by the table of movements, dribble with an opponent near, ball that comes high, right stick | ported; the slide with the ball out of a parry is not |
| Feet led to the ball and to the ground | ported for field players; three ways of a goalkeeper's feet are not |
| Arms against an opponent | ported; the publisher's ragdoll that lifts an arm or leg off another man is not (behavioural limit) |

What is left out has a row in `docs/s1b-obligations.md`, section 8 (ME-B and ME-C).

## Verification

| Kind of evidence | What was compared | Result |
|---|---|---|
| Function against function | each rule on some hundred to a hundred thousand made-up situations, every output and the random numbers | equal, but for the single cases listed in `slice-c.md` |
| Port beside the original, frame by frame | recorded scenes: tackles, slides, duels, saves, catches, throws, dribbles | tables in `slice-c.md`; the goalkeeper's decisions 249 of 251 frames equal |
| Followed offline | the port alone from one frame of such a scene | middle case: see C-7 below |
| Beside the running game | a steered player with scripted buttons against eleven computer opponents, 236 and 542 starting points; 15 kicks; 26 skill moves | see below |
| Play by the user | how it feels | **open: tests V1 to V3** |

**Beside the running game** (recordings `mx1` and `du4`; the port goes on alone from every twelfth frame for up to 70):

| | `mx1` | `du4` |
|---|---|---|
| starting points | 542 | 236 |
| same movements to the end of the stretch | 485 (89 %) | 204 (86 %) |
| within 5 cm to the end | 430 (79 %) | 187 (79 %) |

Skill moves with the right stick: 26 followed for 60 frames, 23 with the same movements to the end of the move, 22 within 5 cm until then. Kicks: 15, of which 10 leave the foot within 5 cm/s of the original's when the port is told the
original's receiver. These are distributions from one player on one pitch, no proof for every situation. What separates the rest is listed in `slice-c.md`.

"Exact" is said of rules compared bit for bit or to the last digit, and only for the inputs that were tried. **Behavioural** are: the mixing of clips, the physics engine (contacts of bodies against each other are searched by own code, the ragdoll is left out), the bones of a player whose own proportions are not known.

## Acceptance criteria against the final evidence

| | State | Evidence |
|---|---|---|
| C-1 overlap | **not met** | beside the running game the other man is always the right one, but the depth is within 1 mm in only 279 of 377 frames (74 %; asked for were 99 %), within 2 cm in 344. Most of the rest are two scenes in which the original's ragdoll moves the trunk of men who lean on each other; the search for contacts itself agrees within 0.1 mm on the original's capsules |
| C-2 push and share | met | bit for bit on made-up and recorded pairs |
| C-3 actions | met for the single rules | made-up and recorded inputs, exceptions listed by name in `slice-c.md` |
| C-4 goalkeeper | rules met; whole saves: kind of touch, its frame and the owner afterwards are equal in ten of ten shots, **the ball's new speed is not** | ball within 2 cm in his hands, 0 to 9 cm off after a parry |
| C-5 requests | reported | goalkeeper 249 of 251 and 371 of 371 frames; a receiver who is led to the ball belongs to slice D |
| C-6 beside the original | reported | table above |
| C-7 followed players | reported | 28 players, 17 with the same movements to the end, 19 within 5 cm |
| C-8 state | met | `practice_test`: every scene put back in the middle goes on bit for bit |
| C-9 planted faults | being measured | |
| C-10 demonstration | **open** | the user's tests V2 and V3 |
| C-11 production rules | met | no platform code, no address as data; checked by `light_checks.sh` |

## Limits

- **Small distances decide.** The original's animation and physics engines are replaced by own code. Millimetres in a leg or an arm can decide whether two men touch, and from there both go other ways. This is the main reason why a stretch of play parts from the original.
- **Decisions of the computer:** nobody is led onto a pass, a pass looks for no team mate, a throw goes where the stick points, and a computer player who is not the goalkeeper stands still unless a second user steers him.
- **Facts nobody fills yet:** shown by name in the code, listed in ME-C11 and ME-C12.
- **Weak spots of the checks:** made-up situations reach every rule, but not every limit in it; the planted faults (C-9) say where.

## What slice C taught about size and pace

- The count of functions was too small by a third, for one reason: what a rule asks for (a table, a mode, an opponent who is near) only shows when the rule is read.
- **The running game finds what made-up situations do not.** The two evenings beside the running original brought up the faults listed in `slice-c.md`, most of them in what the frame hands to a rule and in the order in which rules are asked, hardly one in a rule itself. Slice D should have such recordings from its first package.
- Long recordings run in the background while the next part is read.
