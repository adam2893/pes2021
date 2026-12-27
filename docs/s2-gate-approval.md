# Gate receipts and the scripted manager (S2, after the play test): approved

**Approved by the user on 27 December 2026**, on condition that full grounds (confirmed by recordings) and grounds that are not full (read from the code) stay apart in the documents (register RV-5), and that every earlier record and the evidence of the dismissals is kept.

Tested branch and commit: `s2-gate-receipts`, `b86d336c` (master b6d40d7c included), careers s151a. Evidence with addresses: FINDINGS "gate receipts". 

Your play test found that home matches earn nothing. That was a part never built: the share of a gate was there, the number of spectators was not. It is built now after the original. Every career with a manager gets more money, so the records of these careers would be taken anew, and that needs your approval.

## What changes for a career

| | Today (master) | The original, on the branch | How sure |
|---|---|---|---|
| **Gate of a home match** | nothing | spectators from both teams' strength, the club's fans and the seats of the ground; 5 to 30 in 100 of the takings go to the salary budget at the end of the month, most for a win against a higher-ranked club, less against a rival | confirmed for full grounds: receipts and season totals equal the recordings in 15 of 15 spans; in recordings of nine more, 20 of 21 totals, the last one explained. A ground that is not full: read twice in the code, not seen running |
| **`finances`** | gate and bonus of cup matches always 0 | takings and bonuses for each competition | confirmed by the same recordings |

**What you would notice:** your test career, typed in again with gates, took 7,156,800 at eight home matches up to 16 May 2020. The salary budget then stood at 8,936,700; without gates it is 8,131,500 even on 1 July. That is about 800,000 more, a tenth.

**Why results change too:** scouts leave out players the club cannot pay. With more money they find others, other random numbers are used, and later matches fall differently. Proof: in half a season with all scouts told to ignore the budget, 0 of 30 results differ from a career without gates; otherwise 20 of 30.

## The second change: the audit's scripted manager

It concerns the three scripted reference careers only, no career of yours. He made a few offers the original's menus would not hold, such as for a player who has only just moved. Since the repair of the double signing a person cannot do that; now he cannot either. It was left out of the repairs because it changes the same records; doing both at once saves one renewal.

## What it does to our records

- **The world stays healthy.** Every competition is complete in all careers. After five seasons of the career-default run the mean rating is 68.80 (before 68.81), the mean age 26.16 (26.09), the mean team rating 72.34 (72.30).
- **The manager has more to spend.** Salary budget at the end of the season, career defaults: 1,032,279 instead of 984,340 after the first, 1,659,774 instead of 1,413,174 after the fifth.
- **How many figures change** (changed and new ones, against the number of figures in today's reference):

| Reference career | Figures | Menus alone | Menus and gates |
|---|---|---|---|
| main (nobody manages) | 5,178 | none | 0 |
| idle (a manager who does nothing) | 5,187 | none | 5: his salary budget at each season's end |
| career defaults (automatic manager) | 6,105 | none | 3,073 |
| scripted: mixed; mixed_retry | 6,258 each | 2,959; not run apart | 3,050 each |
| scripted: loan_buy | 6,237 | 2,951 | 3,272 |
| changes of post: every; every7 | 6,085; 6,080 | none | 0; 3,263 |
| changes of post: dism; dism7 | 6,107; 6,096 | none | 3,187; 3,305 |

"None" follows from the code: only the scripted manager uses the menu rule. About half of the figures change as soon as one other decision is made, because all later random numbers fall differently; that was so with package E too.

- **Where they part:** the money from October 2020 on; the world by February 2021, in "mixed" by June 2021. The menu rule alone parts only in autumn 2021.
- **Squads below 18 players:** the scripted manager of loan_buy ends with 15 players from October 2024 on (before 19); the automatic manager of dism no longer falls to 14 (now 20). Both managers never look after the size of their squad; a limit accepted in session 145, not of the rules.
- **One leftover contract** appears twice in the list of "mixed" from October 2023 on. The gates do not cause it: the same career without them has one as well. It comes from buying a borrowed player for the day after his loan ends. The original's code does the same as far as it is read; register RV-4, with a check in the running game in the queue.

## One reference career has to be exchanged

`dism7` was there to cover a manager who is dismissed during the season, in October. With the gates the matches fall differently and he is never dismissed, so this career no longer checks what it is for. I tried the starting numbers 1 to 6: number 3 brings the dismissal back, on 28 October 2021. I propose `dism3` in place of `dism7`, with the same test and the same length. `dism` still covers the dismissal at the end of a season.

It is played already, with the program of the full pass: five seasons complete, no competition missing, and the career with a reload at every step equals the one without.

## Checked on the branch

Full pass s151a, 27 December 2026, commit `b86d336c`: 213 of 213 tests; every saved and reloaded career equals the uninterrupted one; no competition missing or unfinished. The run ended with "different" only because the careers differ from today's references, as they must. The new results are kept as candidates. Since then only the wording of one refusal in the career program, a test for older mail and documents have changed, nothing the careers read.

Saves keep their format (version 38). The saves of your play test load in the new program and carry on.

## What stays open

- **A ground that is not full** was not seen in a recording: every recorded club fills its ground. Queue row 37, a small club on a large ground.
- **The two latest notices of the finance screen,** such as by how many percent star players raised the month's gate, are not shown. The money is right. Register S2-P3, for the UI stage.
- **Followers** still change by scenes only (register S1D-8). The gate does not depend on them: it counts the fans of the players in the squad.
- **A borrowed player bought for the day after his loan ends** is paid for and does not come. Read so in the original, not seen running (register RV-4, queue row 38).

## What was proposed, and approved

1. The results of s151a become the new references: ag10, fd11, ia2ag10, mp4, with `dism3` in place of `dism7`. The old ones stay as they are.
2. The branch goes into master and is pushed, followed by the short checks. If program code on master has changed by then, a full pass comes first.
3. Package G follows: the closing runs on the final code against the new references, among them one full pass.
