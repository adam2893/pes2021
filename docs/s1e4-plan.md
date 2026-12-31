# S1E-4: tactics and set-piece takers in the career (plan)

Brought forward by the user on 2026-12-28, because the match engine's slice D4 depends on it. Approved by the user on 2026-12-28 with conditions (`docs/user-decisions.md`); work starts after UI-1.
**It needs neither the VM nor the emulator**, so it does not touch the match-engine session: memory images of earlier probes (52, 58, 60, 61) hold the original's result for 659 teams.

## What is missing

The career keeps positions, the 40 places of the line-up and the captain. The original's record of a coach (600 bytes) also holds:

| Part | Content | Known |
|---|---|---|
| three tactics blocks of 160 bytes | per block three formations (with the ball, without, at kick-off: which is which is not settled) of 11 positions with coordinates, five sliders, further options | positions, coordinates and sliders equal the data files for 659 of 659 teams (confirmed, probe 52); the options' bytes are copied by the original, meaning partly unread |
| six takers | place in the squad per role | rule read on 2026-11-24, not ported: a taker in the eleven stays, otherwise the best available by role rating; the rating's table is located, one helper unread |

## Packages

| Part | Delivers | Accepted when | Hours |
|---|---|---|---|
| A. Data | the blocks of every team from the user's files, all 160 bytes, unread options kept as numbers with a name that says so | equal to the images for 659 of 659 teams, all bytes; differences named | 1 to 1.5 |
| B. Career | blocks and takers live with the coach: change of club, free coaches, the manager's two teams, national teams; save version 40, version 39 loads | a change of coach carries them; save, load and continue equal; a stored version 39 career loads and gets its tactics by a written rule | 1.5 to 2 |
| C. Takers | role rating and choice, at the places where the original makes them | equal to the images for all teams with a complete line-up; no random number drawn | 1 to 1.5 |
| D. Connection | both go through the match interface; command `tactics` shows them; the test view uses the formation's coordinates and placeholder PH-5 ends | interface test with a real career; test view by the user together with UI-5 or D4 | 0.5 to 1 |

Together **4 to 6 hours**, with documents; the full test pass (about 50 minutes of computer time) comes on top.

## Bounds and risks

- **Reference careers must stay identical.** By reading, none of these steps draws a random number. If one changes a reference career, the work stops there and the user is asked.
- A version 39 save does not tell which tactics a coach brought from a former club. Rule proposed: the coach's current team decides, stated in the load report.
- Not contained: changing tactics by the user (UI-5); the original's step on tactics after every 15th match of the manager's club (read in part, `MLUser_MatchPost_TacticsStep`), which changes careers and
  therefore joins the next migration of the references if it is confirmed; what a slider does on the pitch (D4).

## Result (28 December 2026, branch `s1e4`)

| Acceptance | Result |
|---|---|
| A: all bytes of the blocks, 659 of 659 teams | met: all 148 bytes of a block that the original sets, in all 1,977 blocks. The other 12, three behind each of the four options, are filler (section "Closing") |
| B: a change of coach carries them; save and load equal; version 39 loads | met: nine captured changes of coach; careers saved by versions 38 and 39 get their tactics, play on and give the same after saving and loading again |
| C: takers equal, no random number drawn | met: 555 of 555 clubs and 102 of 102 nations of a captured new career; the code draws none, the full pass shows the careers |
| D: interface, command, test view | `SetupSide::takers` and `SetupSide::tactics` filled; command `tactics`; in the test view players stand by the coach's formation, the scale in metres is still ours (PH-5) |

**Better than the approved rule for old saves.** The plan let a coach's present club decide. Captures show that a computer's coach never changes his tactics (616 memory images, 11,727 records of coaches who had moved), so an old
save gets the original's own tactics for each of them, by the first team the files give him. A rule is needed only for the manager's records: his club's tactics if its positions are the saved ones, otherwise the first set
of the files with them. The load says so. On captures whose tactics were taken away it gives all 657 computer coaches and both records of the manager back, without one byte that the original sets on his first match day.
Takers cannot be got back from an old save; they are chosen anew from the eleven, which gives the captured ones for 377 to 474 of 657 coaches.

**Placeholders and gaps** (`docs/s1b-obligations.md`, S1E-4, S1E-4a, S1E-4b and PH-5): what switches, sliders, options and roles are called and do; the preset of the exhibition's world selection beyond its positions; two numbers at +0x3C of
a coach's record; the byte of the manager's first match day; the state files of the reference careers do not hold tactics until the next migration.

## Closing (29 December 2026; the user's play test is still outstanding)

**The 160 bytes of a block.**

| Bytes | Content | Known |
|---|---|---|
| 99 | three formations: 11 position codes and 11 places each | meaning known |
| 32 | seven switches, the number and one byte of four options, five sliders | values equal, meaning mostly unread |
| 11 | always 0xFF | set by the original, meaning unread |
| 1 | the byte of the season (S1E-4a) | 0 at the start, meaning unread |
| 5 | zeros between and after the fields, cleared with the whole block | no use seen |
| 12 | three bytes behind each option | never set by the original: filler |

Evidence for the filler: the function that sets a block's defaults writes the number and one byte of an option and copies three bytes more that it never filled (decompile and assembly). In 1,977 captured blocks 54 of these 23,724 bytes are not 0; all
54 are 0x7F and all stand directly behind the one byte, where the rest of an old address of a 64-bit Windows program would leave exactly that. Of the accesses to an option by its number in the program's ordinary code, one takes all eight bytes at once; it uses the number and the one byte only. A
reader that goes another way was not searched for, so "unused" is probable; "never set" is confirmed. Copies carry the filler along, and so does the port.

**The two special sides.** The takers were compared for 555 clubs and 102 nations, 657 of 659 teams. The other two are the sides of the exhibition match (teams 4971 and 5129). A new career has no squad for them, so there is nothing to compare. They get one for
the yearly match, and then the same rule chooses their takers: equal in 129 of 129 captured squads. They are supported.

**Older saves.** The takers cannot be restored (S1E-4b). Tried and measured: the takers of the game's files, where the first holder is still in the eleven, are right in 1,275 of 2,108 and 838 of 1,636 places of two later captures; choosing anew is right in 1,836 and 1,278 of the same
places, so it stays. Samples of versions 38 and 39: three loads give the same career byte for byte, and ten rounds of saving and loading with version 40 change nothing (tactics and takers of 659 of 659 teams).

**Verification.** Commit 39152321, full pass s157b: 225 of 225 tests, 0 skipped, ten careers equal to ag10, fd11, ia2ag10 and mp5. Inputs before and after the pass identical; SHA-256 of the lists:

| Input | SHA-256 |
|---|---|
| program files, tests, scripts, captures, game files and compiler together | 7447ad721938375dc7a26f27ff54920dc266df2e598da751b8132341c85a6c7f |
| of these the captures (8,705 files) | 0f940fd6ac5f7a093f7aa42c9e9dcbd0b88f95059fca5e1a2e7b21d47a740859 |
| of these the game files | 3cdd80e30268f13303aca68fbb951c1f9d517b0f2f53c4532a4257770330f0fa |
| name records | a1416f77b68dec5fcfafa643571656ccb702b84cf2beb83fbebc0ecc25635b28 |

**Merge.** Master commit 3762c8111b46016d53548a3e705cf5fd08c0ab29 (29 December 2026). Program inputs identical to pass s157b by hashes, of the name records only FINDINGS.md differs; light checks 78 of 78, so the full pass was not repeated (rule of 2026-12-26).

**The sample file added during s156a** (UI-1, commit 970e5b53, 28 December 2026, AEDT): inputs recorded 22:50:39; tests ended 23:04:00; the sample of version 40 written 23:26:19; inputs recorded again 23:47:55 with one file more. Without that file both
records are identical, program and names. The number of tests was fixed when the pass was built, and the test that opens such samples asks for the versions the program knows, at that commit 38 and 39. The later pass s157b had the file from its beginning.
