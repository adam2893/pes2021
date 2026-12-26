# After fidelity: possible extensions and unused original content

User decision of 2026-12-26: kept as a list, without design. Nothing here is part of S2, the UI stage or the match engine, nothing may delay them, and none of it is switched on in the original rules. Each item would be an option of its own, off by default.

## 1. Possible extensions

| Extension | What the original does today | Class |
|---|---|---|
| Money for the computer clubs | their transfer search reads no budget, wage bill or debt; no money of a computer club was found at all | probable |
| Better recruitment by computer clubs | they weigh rating bands, positions, age mix and region; potential only for players under 20 rated above 64; no playing style, no finances | probable (24 search processes read, ten random courses compared) |
| A club that can go bankrupt | the manager's balance is limited to plus or minus 99,999,999 units of 100 euros; no rule for insolvency was found | limit confirmed, absence probable |
| Several human managers in one career | one byte per team already holds a controller number, but the career's rules know one manager; in our code about 250 places in 63 files say so too | byte confirmed, rest counted |
| Branching careers | nothing; needs only copies of saves (S2, package A) and a view that compares them | - |
| Switchable corrections of the original's faults | the faults are kept on purpose; each is named in FINDINGS | - |
| Restored content | section 2 | see there |

## 2. Unused story content

### What is certain and what is not

- **Confirmed:** of the 205 story scenes 67 share one test (0x141863350) that always answers "no", so the game never plays them. The PS4 version 1.07.02 has the same 67; the later version did not switch them on either.
- **Confirmed:** 28 of the 67 have dialogue attached in the code that fills the text box (0x140F34EC0). It is installed in all languages.
- **Confirmed:** 39 have none attached.
- **Probable:** about 75 more dialogue texts are installed that no code names (searched for as whole numbers in the executable; a number that is computed would be missed). They tell two complete stories: a long-term injury and the last weeks of a title race.
- **Inference only:** which of these texts belonged to which of the 39 silent scenes. Seven openings of the injury story stand beside seven silent injury scenes, and two pairs of dressing-room texts stand where silent scenes are numbered.
- **Not known:** why they were cut, what should start them, and whether camera work or voices exist for them. Their conditions are not in the program. **Restoring them means writing conditions of our own**, which is not original behaviour.
- No hidden system of the game hangs on them. 65 have the general effect routine or none. Two have their own: 45 (answers move the manager's points and look at the squad's join dates) and 61 (followers and points by the player's value in the last match). Both routines are read in part (**probable**).

Three short examples of the original wording: scene 158, before a derby after a defeat, "I don't know about you, but I've already forgotten that last loss."; scene 174, before a world final, "Anything can happen in a final."; text 226:411 of the injury story, "It's like he was made to play for us." The full wording stays in the private archive (`private-reference/cut-content/full_texts.md`).

### The 28 scenes with dialogue

Text numbers are group:number in the game's text file. The descriptions are ours.

| Scene | Name in the program | Texts | What is said |
|---|---|---|---|
| 36 | PreSeason_1_ptn_3 | 226:135, 675 | the assistant finds the squad too old and wants youth players tried in the pre-season cup; the manager will think about it |
| 40 | PreSeason_2_ptn_4 | 226:140, 144 | after that cup the assistant regrets that only the first eleven played; the manager disagrees |
| 42 | LeagueHasBegun_1_ptn_2 | 226:146, 155 to 157, 192 to 194, 205 | press before the first league match under a new manager: is the opponent a hard test? three answers |
| 45 | LeagueHasBegun_1_ptn_5 | 226:149, 165 to 167, 201 to 203, 208 | press after a disappointing season: what will improve? three answers |
| 51 | LeagueHasBegun_3_ptn_1 | 226:177, 178 | three wins at the start of the season |
| 54 | LeagueHasBegun_3_ptn_4 | 226:183, 182 | three matches without defeat, but it could be better |
| 56 | LeagueHasBegun_3_ptn_6 | 226:186, 185 | unbeaten and hardly winning |
| 61 | Turnover_2_ptn_1 | 226:213, 218 to 220, 265 to 267, 280 | press about a reserve who shone in the last match; three answers |
| 87 | DerbysFootsteps_1_ptn_3 | 226:291, 292 | a player will miss the derby through injury |
| 98, 99 | DerbyAgain_1_ptn_4, _5 | 226:327 to 330 | the second derby when the title is out of reach, in two versions |
| 114, 116 | DerbyAgain_3_ptn_6, _8 | 226:367, 353, 381, 385, 386, 392 to 394 | press before the second derby in poor form; the two scenes share all texts |
| 115 | DerbyAgain_3_ptn_7 | 226:366, 354, 378, 387 to 391 | press before the second derby in good form |
| 148 | Dismiss_1_ptn_1 | 226:395, 396 | a warning that the job is in danger, blamed on the sale of a player |
| 155 | LockerRoom_2 | 226:418, 419 | dressing room, first home match as the favourite |
| 157, 158 | LockerRoom_4, _5 | 226:422 to 425 | derby in good form; derby after a defeat |
| 160, 161 | LockerRoom_7, _8 | 226:428 to 431 | group stage with nothing at stake; a match that decides everything |
| 165, 166 | LockerRoom_12, _13 | 226:438 to 441 | a strong opponent; the match that can win the title against expectation |
| 169 | LockerRoom_16 | 226:446, 447 | an outsider one match away from the title |
| 170 to 172 | LockerRoom_17 to _19 | 226:448 to 453 | cup final after an exit elsewhere, after a good league season, and as the last chance of a trophy |
| 173, 174 | LockerRoom_20, _21 | 226:454 to 457 | final for the title of world champions, in two versions |

### The 39 scenes without dialogue

| Group | Scenes | Remark |
|---|---|---|
| InjuredPerson (all seven of the group) | 141 to 147, three chapters | the story of a long injury; texts 226:404 to 415 fit it |
| LateLeague (21 of 24) | 120 to 140, three chapters | the end of the league; many of the texts 226:486 to 545 fit it |
| LockerRoom | 159, 178, 179 | texts 226:426, 427 and 226:464 to 467 stand at their places in the numbering |
| Other | 182, 185 to 188 | no clue |
| Robbery, AcquisitionNegotiation, DerbysFootsteps | 73, 75, 94 | variants of scenes that the game does play |

### Installed texts that no code names

| Texts | Content, in our words |
|---|---|
| 226:404 to 415 | a key player is out for months; the scouts look for a replacement; the new player settles in, or does not; the team copes, or suffers |
| 226:426, 427 | dressing room: today we can overtake the opponent |
| 226:464 to 467 | dressing room before a final, as outsider and as favourite |
| 226:486 to 491, 495 to 498 | press: the goal of the season is reached early, the title is won with matches to spare, or one match decides |
| 226:507 to 545 | press in the last weeks: chasing the title, leading, out of the race, goal missed; three or four answers each |

**Source and method:** FINDINGS "Unused story scenes and texts"; scene table `docs/s1d-scenes.tsv` (column stage = never); how scenes work in the port: `docs/s1d-inventory.md`.
