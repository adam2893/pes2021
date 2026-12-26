# Three rules that now follow the original (S2 package E): approved

**Approved by the user on 27 December 2026.** Tested branch and commit: `s2-morale2`, `025d8381` (package C of master included), full pass s149j. The new references are ag9, fd10, ia2ag9 and mp3; ag8, fd9, ia2ag8 and mp2 stay as they are. Evidence with addresses: FINDINGS "S2 package E". The text below is the paper as it was decided on; "today" means the state before the merge.

S1 left four rules that were only approximated. One, the calculation of player values, is replaced and on master: no reference changed. The other three are read, written and tested, but they change the course of every career. All four sets of references would be recorded anew, and that needs your approval.

## What changes for a career

| | Until now (master, and the build you test) | The original, on the branch | How sure |
|---|---|---|---|
| **Morale of your squad** | in a career of our program it does not move by itself, only by your answers in scenes: the fitted rule of S1 ran in comparison tests only, which I noticed tonight | after every match, both sides: who played may rise, who was left out may fall. At the end of a month: +1 for everybody at a club, then each player's share of the matches against what his importance lets him expect. A title or a promotion lifts the whole squad by 1 to 10 | read (probable); against the recordings see below |
| **Days a career stops at** | any match and nearly any calendar event | the first day with a match, or an event that counts. The career now stops on 29 November and no longer on 12 February and 16 April | read, equal to the original's own code on 1,095 of 1,095 days; a recording of 29 November 2021 that only this rule explains |
| **Monthly settlement of the money** | when a step reaches a new month | on the last stop of a month | the same |
| **The two exhibition teams** | the best players of the world in both | the Old Boys: players at the end of their career from your continent, every year against your club. The World Selection: the best player for each place, only for the winner of the club world cup | confirmed: 23 of 23 players in the recorded order in ten recordings |

**What you would notice:** players you leave out grow unhappy and may refuse a new contract. That is the original's rule for renewals, which was there before but never met an unhappy player.

## Compared with recordings of the original

| 99 pairs of neighbouring saves | today | new |
|---|---|---|
| morale of your squad right within one point | 97 | **99** |
| next stop on the right day (100 steps) | 99 | **100** |
| players of your squad whose morale moved (the game: 307) | 297 | **308** |
| the squad's hidden meter for playing time | not kept day by day | right in 95 |

## What it does to our records

- **Long careers stay healthy.** Five and twenty seasons: no competition missing or unfinished under either rule set. Mean rating, age, goals, squad sizes and wages of the world stay together (mean rating differs by at most 0.17 in twenty seasons).
- **Your club, automatic manager.** He never changes his team, so his reserves sink to a morale of 0 and leave when their contracts end: 17 refusals (in the ten other careers about 9 of 19 in two seasons), and from October 2024 on his squad is below 18 players (today only from 2038 on). He also signs nobody. This is a limit of the automatic manager, accepted in session 145, not of the rules; a person rotates and buys.
- **Money.** Twelve settlements a season under both. In the reference career the wage budget is lower (984,340 instead of 1,134,497 after the first season), because the club finished lower and missed a reward of 130,000. The new rules use up other random numbers, so results fall differently. Ten more careers of two seasons with other random numbers show no clear difference: on average 974,000 instead of 997,000 after one season, with a scatter of 54,000 from career to career.
- **How much of the records changes:** about half of the compared figures of each reference career. Counted are changed figures and new ones, against the number of figures in the old reference.

| Reference career | Figures | Morale alone | and the exhibition teams | and stops with settlement (all three) |
|---|---|---|---|---|
| main (nobody manages) | 5,175 | 0 | 2,228 | 2,870 |
| idle (a manager who does nothing) | 5,205 | 1,835 | 2,910 | 2,859 |
| career defaults (automatic manager) | 6,097 | 3,028 | 3,060 | 3,291 |
| scripted: mixed; mixed_retry | 6,263 each | not measured | not measured | 3,329 each |
| scripted: loan_buy | 6,229 | not measured | not measured | 3,289 |
| changes of post: every; every7 | 6,093; 6,087 | not measured | not measured | 3,245; 3,258 |
| changes of post: dism; dism7 | 6,098; 6,097 | not measured | not measured | 3,290; 3,300 |

The rules were added one after the other, so a column shows them together, not each alone. For the last seven careers only the sum was measured; the user agreed to that.

- **Where a career first leaves its old course** (random numbers and days, step by step):

| Rule | Main career | Career defaults | Reason |
|---|---|---|---|
| morale | never | 26 May 2021 | main has no manager. Morale itself moves after the first match, with draws that were made and dropped before, so the random numbers part only when something reads it |
| exhibition teams | 13 June 2021 | 14 March 2021 | 13 June is the day the World Selection is picked; in March the first visible difference is one tired player more |
| stops and settlement | 16 April 2021: no stop there any more | 29 November 2020: a new stop | the two days the rule names |

- **The check itself changed in two places,** both because of the exhibition teams: a counter of filled exhibition squads is gone, and a team that has left after its match no longer counts as a side with too few players. Of the audit's error counters two rise: the manager's own squad below 18 players (above) and, in both directions, players whose contract names another club than the one they play for.

## Checked on the joined branch

Full pass s149j, 27 December 2026, on the state you would approve: 212 of 212 tests; every saved and reloaded career equals the uninterrupted one; no competition missing or unfinished in any career. The ten reference careers differ from today's references, as they must; their new results are kept as candidates and are not references.

Saves keep their format (version 38): a career you begin in the test build can be loaded after the change and then follows the new rules. Tried with a short career: a reserve's morale fell from 60 in August to 41 in November; on master it stayed at 60.

## What stays open

- Register S1-A7: the formation of the World Selection when its best eleven hold fewer than three forwards and wingers was not seen in a recording; the program reports it and keeps the formation it has. Its code lies in a moved function that I did not read.
- Register S1-A8: the draws after your own match are made in the order of the squad; the original's order follows the match engine.

## What was proposed, and approved

I record the results of pass s149j as the new references (the old ones stay as they are), merge, and run the short checks on master. If program code on master changes before that, one more full pass of 40 minutes comes first. If you prefer to leave one rule out: the exhibition teams and morale can go in alone; the days and the settlement belong together, because the settlement of November would be lost under the old days.
