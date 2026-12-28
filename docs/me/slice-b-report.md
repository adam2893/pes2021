# Slice B: report

One player who moves, controls the ball and kicks on command (M3 in part, M4). 2026-12-25 to 2026-12-27. Criteria, tables and limits in full: `slice-b.md`. Evidence about the original: `findings.md`, `animation.md`. Track C.

## In plain words

**One player can be played.** With a keyboard or a controller he walks, runs, sprints, stops, turns, dribbles, takes a ball that comes to him, passes, crosses, shoots, feints and does skill moves. Everything that moves is computed by new portable code from the animation and tuning
files of the user's own installed game. No recording is played, and no part of the original program runs.

Why it matters: every later part needs this body. A goalkeeper, an opponent and the computer's players will ask for their movements through the same request that the controller fills today.

Not there yet: anybody else on the pitch. No opponent, no goalkeeper, no team mate who receives a pass, no referee, and a view with plain shapes only. That is the work of slices C to E.

## Coverage

| Part | Counted: functions / instructions | Of these named in the port, whole or in part |
|---|---|---|
| Game data | 435 / 17,654 | own readers for the same files, checked by their answers |
| Movement | 339 / 40,190 | 85 / 33,082 |
| Clip to pitch | 444 / 39,319 | 14 / 1,536; replaced by own code on purpose (behavioural) |
| Dribbling | 239 / 48,505 | 98 / 27,348 |
| Receiving and trapping | 334 / 32,225 | 165 / 22,975 |
| Skill moves | 68 / 14,795 | 38 / 13,121 |
| Commands | 267 / 21,132 | 25 / 5,556 |
| Actions: move, dribble, skill move | 64 / 7,004 | 7 / 2,930 |
| Action: be led onto a ball | 131 / 18,079 | none (decision; register ME-B7) |
| Actions: shot, pass | 113 / 20,307 | 2 / 134; the rules of a steered player's kicks stand under commands |
| Clip of a kick (found during B6, not in the count) | 133 / 31,621 | ported except for opponents in the way |

"Counted" is every function that could be reached; much of it belongs to goalkeepers, opponents, computer players or restarts. "Named in the port" means that the source refers to the function as its origin; it is no measure of completeness. What is not ported is listed by name in `slice-b.md`,
and the port says so when it meets it.

## Verification

Checks of the original game and checks of the new code are kept apart. All lines below are about the new code.

| Check | Result |
|---|---|
| Data: every clip, record and table cell against the original's readers | 315,438 answers, 0 different |
| Movement rules, made-up situations | 10,200 equal, 0 different |
| Movement rules beside the original in running matches (seven images) | 6,017 steps in nine runs, 18 of the 24 states: 0 different |
| Buttons and sticks to messages, messages to orders | 8,640 frames of movement, 9,500 of kicks and feints, 5,693 of gestures, 2,957 aims, 1,500 orders for skill moves: 1 differs by 0.00003 degrees, the others are equal |
| Dribbling, made-up situations | 1,757 equal, 7 different in the last digit, 236 enter something not ported |
| Kicks: which movement | 9,697 situations equal, 1 with another number of random draws |
| Kicks in running play | 45 random kicks, 2,469 frames: 2,455 equal at first, 12 different, 2 with an opponent in the way. A missing question (is the ball out of play?) explained 11 of the 12; it was added and the two kicks repeated, equal. 1 frame stays open |
| Traps: decision and touch | 4,300 situations equal; of 96 with a second touch 1 differs, in a note that nobody reads yet (ME-B13); in running play 877 frames of 24 traps, 0 different |
| Skill moves: choice and frames | 7,400 and 5,915 equal. A last run found 1 choice that depends on the height of the player; repaired. |
| All of these rules once more with players of 155 to 203 cm | 1,000 movements, 200 kick choices, 900 skill choices, 319 skill moves, 1,668 situations of traps and 800 of the dribble. Two more small faults of the dribble: the first step after taking the ball along began too late in its clip when the ball rolled fast, and a short step beside the ball was off by 2 mm. Both repaired. Now 4 differ in the last digit and 1 in the known note (ME-B13) |
| Way past the goals and lines | 3,000 places, 0 different |
| Place and direction carried on for 120 frames without the original | place within 0.1 mm in 99.7 % of 2,751 steps, direction within 0.05 degrees in all |
| Followed offline, first second | 0.1 cm or less in every recording that can be compared |
| Followed in the running game (never used while developing) | see below |
| Copy, restore and repeat of the state | equal bits (`match_state`, `practice`) |
| Planted faults in dribble, trap and skill moves (20 files) | 249 of 558 numbers changed grossly are noticed, 210 after a small change. What stands behind the others: `slice-b.md`, B-11 |
| Full gates on the merged branch | all ten careers equal to the references, uninterrupted and reloaded; 218 of 218 tests. In the first pass one test of the text menu failed: it stopped reading the terminal before the program had ended. The test is repaired and was repeated 110 times. The last pass (me7, commit e2fdd2e9) has two more repairs in it, what an action leaves behind and when a kick ends, and had no failure |

**Followed in the running game.** A scripted player played four minutes of Free Training in the lab copy. The port starts from one frame of it, gets the same commands and moves player and ball alone.

- With the ball (148 starts): the same clips for 2.1 seconds in the middle case, a quarter of the starts for 3.7 seconds or more. As long as the clips are the same, the place agrees within millimetres. Four starts agree for 18.5 seconds within a millimetre.
- After that the port usually takes another step than the original, one that a very small difference decides, and goes on by the same rules from there.
- Not comparable: a player whom the game itself leads onto a pass (99 starts), and starts in the middle of a kick or trap (32).

## What kind of evidence stands behind what

| Kind | What is compared | What it does not show |
|---|---|---|
| Function against function | one call of the original and of the port on the same input, every output; inputs mostly made up, one or a few recorded moments and players | that the port asks for the right thing at the right time |
| Port beside the original | whole frames of running matches; every frame starts from the original's state | errors that add up |
| Followed offline | portable code alone against the original in the emulator, up to 5 seconds | other players, long times |
| Followed in the running game | the same against the real game, up to 18.5 seconds | skill moves of the right stick (not played there); what the player looks at |
| Play by the user | how it feels | **open: test V1** |

"Exact" is said of rules compared bit for bit or to the last digit, and only for the inputs that were tried. The mixing of clips, the reach of a trap and the speed of the foot at a kick are **behavioural**.

## Acceptance criteria against the final evidence

**Merged on 2026-12-28 with open points** (user): the merge approves integration and further work, not every criterion below. B-9 stays an unmet target, B-11 a limit of the checks, the right stick and the user's test V1 are outstanding (register ME-B5, B6, B10, B16, B17).

| Criterion | State | Evidence and rest |
|---|---|---|
| B-1 data | met | `motion_data`; an edited table in an archive changes the clip without a new build |
| B-2 movement rules | met | all 24 states |
| B-3 place and direction | **99.7 instead of 99.9 % for the place, 100 % for the direction** | the rest are steps with three clips at once, below 15 mm |
| B-4, B-5, B-6 dribble, trap, skill move | met at function level | dribbling: 7 of 1,764 differ in the last digit; the one difference in the live frames of traps was a fault of the check (it read a value after the next dribble had begun); repaired and repeated, equal |
| B-7 commands | met | super cancel is not supported (protected area); receivers of passes belong to slice D |
| B-8 swap test | met in another form | the port decides beside the original in each frame instead of taking its place: movement, dribble, kick, trap |
| B-9 followed for five seconds | **partly met** | offline no run reaches both numbers over the whole 5 seconds: one keeps 97 % of the clips and ends 0.1 cm off, one keeps all clips and ends 12.4 cm off because nobody commands him after 1.7 seconds, and in the others an opponent, the computer or a missing action comes first. In the running game 20 of 148 starts keep the same clips to the end, 36 end within 10 cm. Causes by kind in `slice-b.md`, B9 |
| B-9b longer stretches | reported | 18.5 seconds; no 60 seconds, because no stretch of the material is that long with one player in command |
| B-10 one state | met | tests `match_state`, `practice` |
| B-11 planted faults | met as a record; **the checks are weak at limits** | fewer than half of the changed numbers are noticed. All but 60 of 4,122 numbers occur in the original's functions; three have nothing behind them (`slice-b.md`, B-11) |
| B-11b functions left out | done; **two mechanisms are not without effect** | five functions change nothing in four scenes. Bringing a limb to the ball in a trap, and foot planting, move the ball by about 3 cm when a pass is taken; computer players answer to that and may then act differently. Left as a limit for slice C (ME-B6) |
| B-12 scripted scenes of the game | **met except for skill moves** | runs, turns, sprints, dribbles, passes, shots, traps and kick feints; the right stick has no key |
| B-13 demonstration | met | `pes_host --control`, and the same with a window (`--practice`) |
| B-14 production rules | met | standard headers only, no addresses as data, tuning values from the game's files |

## Limits

- **Steps decided by tiny differences.** The original's animation engine is replaced by own mixing. The difference is far below what can be seen, but over seconds it can decide between two clips that both fit.
- **Being led onto a pass, receivers of passes and crosses, what a player looks at:** decisions of the computer, slices C and D.
- **Not ported and reported by the program:** a slide with the ball, movements from the data-driven table, shielding, duels, dribble step 14, kinds of traps other than the usual one.
- **Feet and ball.** The original bends a leg so that the foot meets the ball and stands firm on the ground. The port takes the clip as it is; the point of contact differs by about 3 cm. Slice C.
- **Not seen in the running game:** skill moves of the right stick.
- **Weak spots of the checks:** planted faults in limits that no situation reaches go unnoticed; one or two match moments carry most of the made-up situations.
- Open single cases: `slice-b.md`, end of B9, and the register `docs/s1b-obligations.md`, section 8.

## Decisions about the structure

1. **The action request is the border.** The controller fills it today; goalkeepers, opponents and the computer's players will fill the same one. Nothing behind it knows who asked.
2. **The player lives in `MatchState`** beside the ball: plain values, a copy is a snapshot. `player_frame` is the only place where the parts of a frame meet.
3. **All movements, tables and tuning values come from the installed game** at run time through the virtual file system, with mod archives in front. An edited file changes the play without a new build.
4. **Gameplay, controller and view are apart.** The controller is a set of plain values, the view reads the state and holds no rule.
5. **What was pressed is recorded** and can be played again without a window, bit for bit. A finding of the play test becomes a test this way.

## What slice B taught about size and pace

- **Time: about 35 hours of work** against 47 to 58 estimated, without waiting for usage limits.
- The count of all called functions before the start was right this time in size, but it missed the clip of a kick, which is reached through tables of methods.
- Comparing whole frames and following the running game found what function tests had not: a flag that was never cleared, a run that kept its old label, a turn from the wrong start, the way past the goals.
- Most of the last discrepancies were not faults of the rules but decisions of the computer that act on a steered player, too. In slices C and D they come first.

## What the user can test

Entry "Match engine V1" in `docs/playtests.md`: start command, controls, task list of about 20 minutes. Start with `sh ~/Documents/pes2021/private-reference/playtest/me-v1/play.sh`.

Later slices, with hours: `roadmap.md`, "Slices C to E in steps, with hours".
