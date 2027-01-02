# Slice C: report

Opponent and goalkeeper (M5). 2026-12-27 to 2027-01-01. Criteria, tables and limits in full: `slice-c.md`. Evidence about the original: `findings.md` and the same file. Track C.

## In plain words

**Merged into master on 2027-01-01 with open points** (user). The approval covers integration and further work, not full fidelity: the 99 % of the overlap (C-1), the ragdoll (ME-C4), the 49 other misses (ME-C14), the ball's speed after a parry (ME-C16) and the user's tests V1 to V3 stay open.

**Slice C is not fully verified against the original yet.** How deep two bodies overlap misses its target (73 % of the frames instead of 99 %), and the user's own tests are open. What that means for the next slice is answered below ("Does this undermine slice D?").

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
| Arms against an opponent | ported; **the publisher's ragdoll that holds an arm or a leg off another man is not: mandatory open work** (ME-C4, milestone M10) |

What is left out has a row in `docs/s1b-obligations.md`, section 8 (ME-B and ME-C).

## Verification

| Kind of evidence | What was compared | Result |
|---|---|---|
| Function against function | each rule on some hundred to a hundred thousand made-up situations, every output and the random numbers | equal, but for the single cases listed in `slice-c.md` |
| Port beside the original, frame by frame | recorded scenes: tackles, slides, duels, saves, catches, throws, dribbles | tables in `slice-c.md`; the goalkeeper's decisions 249 of 251 frames equal |
| Followed offline | the port alone from one frame of such a scene | middle case: see C-7 below |
| Beside the running game | a steered player with scripted buttons against eleven computer opponents, 236 and 542 starting points; 15 kicks; 26 skill moves | see below |
| Play by the user | how it feels | tests V1 to V3 passed on 2027-01-01, except the goalkeeper in the user's hands (V3 task 4) and an opponent steered by a person; both passed in the retest of 2027-01-02. Open: slow running and close control (ME-C17) |
| The whole project | full pass me10 on 683830ca (slice C with master e74fc03a): all tests, ten careers of several seasons | 260 of 260 tests passed, 0 skipped (the test step of the pass itself ran into its 50-minute limit on a busy computer with 97 tests done and none failed; the whole set was run again on the same tree and programs); all careers identical to the references ag10, fd11, ia2ag10 and mp5 |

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
| C-1 overlap | **not met** | beside the running game the other man is always the right one, but the depth is within 1 mm in only 417 of 570 frames (73 %; **99 % stays the target**), within 5 mm in 486, within 2 cm in 529. The rule itself is exact; see "The overlap of bodies" |
| C-2 push and share | met | bit for bit on made-up and recorded pairs |
| C-3 actions | met for the single rules | made-up and recorded inputs, exceptions listed by name in `slice-c.md` |
| C-4 goalkeeper | rules met; whole saves: kind of touch, its frame and the owner afterwards are equal in ten of ten shots, **the ball's new speed is not** | ball within 2 cm in his hands, 0 to 9 cm off after a parry |
| C-5 requests | reported | goalkeeper 249 of 251 and 371 of 371 frames; a receiver who is led to the ball belongs to slice D |
| C-6 beside the original | reported | table above |
| C-7 followed players | reported | 28 players, 17 with the same movements to the end, 19 within 5 cm |
| C-8 state | met | `practice_test`: every scene put back in the middle goes on bit for bit |
| C-9 planted faults | measured; **most go unnoticed** | 466 of 1,261 usable faults are noticed (37 %). Comparing the numbers with the original found nine wrong ones, now corrected; see "Planted faults" |
| C-10 demonstration | met | the user's tests V2 and V3, 2027-01-01: passed; the steered opponent and V3 task 4 passed in the retest of 2027-01-02 (`docs/playtests.md`). Open question of the user: ME-C17 |
| C-11 production rules | met | no platform code, no address as data; checked by `light_checks.sh` |

## The overlap of bodies (C-1)

Criterion: the depth within 1 mm in 99 % of the frames. Reached: 73 % (417 of 570). The target stays. What is known about the 153 misses, with the confidence it has:

1. **Our rule is not the cause (confirmed).** Fed with the original's own trunks from the two recordings of the running game, it returns the original's depth in 5,248 of 5,250 cases within 0.1 mm. A miss means that a body stands or leans otherwise, or that a leg is somewhere else.
2. **The original's physics moves arms and legs away from the animation (confirmed in the emulator).** In a duel a hand of the original is up to 69 cm and a foot up to 75 cm away from the animation's place; with the physics step (0x141B2EEA0) switched off 3 cm and 2 mm.
3. **That this is the main cause of the wrong depths is probable, not confirmed.** Of the 153 misses, 82 are in frames in which the original holds a hand or foot 5 cm or more off its clip, and 22 in frames where a leg counts for only one of the two sides. In one duel followed closely (`pr_near`) the original's foot
   stands 4 to 6 cm beside the clip, and just that removes the contact of legs, 2.5 cm deep, which the port sees there. 52 of the 82 come from a single duel, so the share is not a reliable number.
4. **The remaining 49** were looked at one by one on 1 January:
   - **39 small ones, 1.0 to 7.9 mm.** In every one the man's own trunk stands or leans 0.9 to 10 mm elsewhere, and the depth is wrong by hardly more than that (at most 0.5 mm more, in 32 of 39 not more at all). So they belong to the accuracy of place and posture, 19 and 20 of them, not to the
     overlap. None of them crosses a limit at which a player is pushed, staggers or falls. Why place and posture are off by these millimetres is not known for each.
   - **10 with a third man.** In 7 the contact lies on the steered man's own shin, but 19 to 34 cm from the visible leg of the third man, who is stumbling or in another duel: his physical leg is probably not where the animation shows it, so this is the ragdoll again. In 3 the numbers fit the finer body
     for the steered man, and the port gives him the plain one; who has the finer body is not in the recordings (probable).

**Two corrections to earlier versions of this section.** "The third man's legs are not in the recording" was wrong: they are. And the sentence that the physics changes the overlap "by 11 to 214 mm, confirmed" said too much: a control on 1 January showed that with the step switched off the original's physical body does
not follow the animation any more but drifts away from it, up to 0.9 m in 25 frames. Runs with the step switched off therefore show that the step moves the limbs, not how large the error of the port is. They are not used as evidence for that any more.

Looking at the misses one by one also brought up a fault of our own: the original gives the finer body with shins and feet to three players at a time, everybody else has two plain shins and needs 10 cm of overlap. The port gave everybody the finer one. In one scene that was 9 cm; now it is 1 mm.
With 22 players it would have mattered in every crowd. The check now covers it with 12,000 made-up lists of both kinds of bodies, 0 different.

## Planted faults (C-9)

One number in the code is changed on purpose, by 2 % or by one, and the recordings are compared again. A fault that changes nothing shows a number that the comparison does not guard. 1,321 faults in 122 files of the match code, slices A to C, on the final code. Judged with the recorded scenes and, where a file has them, stored calls of the original's functions. The long comparisons with made-up inputs are not part of it, so what only they would notice counts as unnoticed here.

| | Goalkeeper | Meetings of two bodies | Ball, kicks, traps, movement | Penalty | Together |
|---|---|---|---|---|---|
| Noticed | 188 | 140 | 135 | 3 | **466** |
| **Not noticed:** | | | | | |
| does not compile | 9 | 7 | 0 | 0 | 16 |
| equivalent: the same machine code | 1 | 2 | 3 | 0 | 6 |
| unreachable | none shown | none shown | none shown | none shown | 0 |
| insufficient coverage: the line never runs in a recording | 39 | 26 | 64 | 13 | 142 |
| insufficient coverage: only a much larger fault at the same place is noticed | 51 | 48 | 52 | 3 | 154 |
| insufficient coverage: the result changes by less than the comparison shows | 3 | 2 | 8 | 0 | 13 |
| insufficient coverage: the line runs, and even a much larger fault is not noticed | 203 | 120 | 160 | 3 | 486 |
| genuine difference from the original | 0 | 1 | 0 | 0 | 1 (in the 486) |
| Not repeated, because the line has changed since the first round | 8 | 5 | 22 | 3 | 38 |

- **Nothing is called unreachable or equivalent without proof.** Some of the 486 may be either: a limit that no value can reach, a movement that looks the same. That was not examined, so they count as missing coverage.
- **The 795 numbers without a guard were compared with the original.** A program looked for each of them among the numbers that the functions named in our source load or test, and in the tables beside them; 781 were found, 14 were looked up by hand. Of these, 7 are measurements on the original's bodies, 6 are in the original in another form or place (centimetres, a double, a pair of limits), and **1 was wrong.** Small whole numbers occur everywhere: for 408 of the 781 the find says little.
- **That one led to a stricter comparison of all decimal numbers, bit for bit** (`src/tools/me/number_check.py`). It found eight more that had been rounded or mistyped. The recordings had noticed none of them, because their effect is smaller than what is compared:

| Number | Was | Is in the original | Effect |
|---|---|---|---|
| smallest body factor that scales a step (`player_body.cpp`) | 0.9167 | 0.9166 (0x1425DDF78) | players under 165 cm moved 0.01 % too far, 1 mm in 10 m |
| jump height (`body_height.h`) | 0.435 | 0.43499994 (0x1426489C4) | less than 0.001 mm |
| height at which a slide leaves the ball he keeps (`player_frame_slide.cpp`) | 0.1087 m | 0.10868593 m, the ball's radius (0x140786817) | 0.014 mm |
| ball too high to get in front of a man (`duel_move.cpp`) | 0.217372 m | 0.21737187 m (0x140778736) | 0.0001 mm |
| whether a slide reaches (`slide_aim.cpp`), squared | 17.64 | 17.6399975 (0x140A510B9) | 0.0003 mm |
| a defender's step to the side in a block, a trap's height, a chip's share, how near an arm reaches | last digit of a float | 0x14072B1EC, 0x140865B0C, 0x140A50955, 0x14080AEAD | none that could be measured |

  Of 727 decimal numbers outside tables, 646 are now among those the original's code loads, bit for bit; 17 differ from a loaded one by less than 3 parts in 10,000, and each of these is a coefficient or table entry found exactly in the original's data, a default that real data replaces, or 3.456 (ME-B15).
- **What stays open:** the 795 places themselves. That the number is right does not show that the rule around it is used right. The thinnest files: penalty run-up, stagger, taking a ready position, stepping on after an action, bending a kick. Register: ME-C15.

## Does this undermine slice D?

**Short answer: no blocking dependency was found. Duels do come out differently because of it, so it has to be closed before slice D can be accepted, but not before slice D can be built.**

Measured with the port against the original, from a start before the meeting to 45 frames after it: 19 staged scenes, in which the port plays both men and mostly the ball, and 20 meetings in the recordings of the running game, in which it plays the steered man. Small numbers; no proof for every situation.

| Asked | Affected? | Evidence |
|---|---|---|
| Who meets whom | no case found | in all 570 contact frames the other man is the original's |
| Tackles | no case found | 6 of 6 staged tackles: same winner, same reaction of the man tackled. 4 of 4 slides: the same falls |
| Falls, staggers | once | the same in all scenes but one: in `du_a` the original's man staggers a second time, the port's runs on |
| **Duels (two men leaning on each other)** | **yes** | 7 of 11 last longer or shorter: mostly by 1 to 19 frames (0.02 to 0.3 s). In one of the 7 the run-up already differed. In the running game these are the only 3 of 20 meetings that go on differently |
| Recovery after contact | through the duel | whoever is let go 7 frames earlier can run 7 frames earlier. After tackles, slides and falls no difference |
| Possession | in timing; another winner not seen, not excluded | no scene in which the other man wins the ball. In 3 of the 19 the next touch comes at another time (`pt_sf`: 7 frames later, so late that the recording ends first), and over a whole match that can decide who gets a ball |
| Decisions of the computer's players | not directly | the joints that the physics moves were followed through one frame of three scenes in the original: contacts, duels, gestures and footsteps read them, no function of the decision classes (`match::ai`) does. One reader is called from the players' thinking step (0x140928FC0); it asks only whether a foot is near the ground, for dirt on the shirt (probable). Decisions see the result: place, action, contact, ball |

**Why slice D needs no rework for it.** The missing step belongs between the pose of a player and the search for overlaps. It changes the joints and the physical body that the port already keeps for each player (`PlayerBody`), and the rules after it stay as they are. No decision would get another input or another
interface. Decisions are checked against the original with the original's own bodies and situations as input, so a wrong millimetre in a body does not hide or excuse a wrong decision.

**What must be watched.** Numbers of a whole match that depend on duels (how long they last, balls won in them) cannot be accepted before the physics is there. Slice D can show a match to watch first and is accepted only after milestone M10 (`roadmap.md`).

**What the ragdoll costs.** In one duel the original runs 122,551 bytes of it, about 27,000 instructions: 15,000 of the publisher's own layer and 12,000 of the engine beneath. That is a sixth of slice C. Parts that only other situations use come on top.

**Mandatory work from it, with milestone and measure:** ME-C4 (the ragdoll) and ME-C14 (the 49 misses) in `docs/s1b-obligations.md`, both due with M10.

## What is open, by its weight for slice D

**Affects slice D.** To be done in it or watched from its first match on:

| What | Why it matters with eleven a side | Register |
|---|---|---|
| The ragdoll (mandatory, M10: after the first match to watch, before slice D is accepted) | computer players start duels and shoves all the time; how long they last, who is free first | ME-C4 |
| The 49 other misses (mandatory, M10) | millimetres in place and posture, the body of a third man | ME-C14 |
| Being led to the ball | without it nobody receives a pass as in the original; first sample of slice D | ME-B7 |
| Who is first at the ball | a stand-in now, named as one; every decision of a team begins with it | ME-C2 |
| Eyes on the ball while running | every man without the ball asks it; 50 of 502 frames differ | ME-C10 |
| Slide, press helps, time limits, reaction time | orders that only the computer gives | ME-C8 |
| Facts nobody fills | named in the code, filled by the team's decisions | ME-C12 |
| Bones and form of running of each player | 22 different bodies; reach and contact by centimetres | ME-C5 |
| Receivers of passes, crosses and throws | a pass has no receiver now | ME-B8, ME-C1 |

**Can wait for a later pass on fidelity**, because it changes neither who gets the ball nor what a player decides, as far as it was measured:

| What | Register |
|---|---|
| Neck and head (1 to 4 cm; matters for headers with an opponent close by) | ME-C3 |
| Three ways of a goalkeeper's feet | ME-C6 |
| Small branches, wet pitch, gestures | ME-C7, ME-C11 |
| Reactions of restarts and of the referee (slice E) | ME-C9 |
| Single differences without a known cause | ME-C13 |

## Limits

- **Small distances decide.** The original's animation and physics engines are replaced by own code. Millimetres in a leg or an arm can decide whether two men touch, and from there both go other ways. This is the main reason why a stretch of play parts from the original.
- **Decisions of the computer:** nobody is led onto a pass, a pass looks for no team mate, a throw goes where the stick points, and a computer player who is not the goalkeeper stands still unless a second user steers him.
- **Facts nobody fills yet:** shown by name in the code, listed in ME-C11 and ME-C12.
- **Weak spots of the checks:** made-up situations reach every rule, but not every limit in it; "Planted faults" says where.

## What slice C taught about size and pace

- The count of functions was too small by a third, for one reason: what a rule asks for (a table, a mode, an opponent who is near) only shows when the rule is read.
- **The running game finds what made-up situations do not.** The two evenings beside the running original brought up the faults listed in `slice-c.md`, most of them in what the frame hands to a rule and in the order in which rules are asked, hardly one in a rule itself. Slice D should have such recordings from its first package.
- Long recordings run in the background while the next part is read.
