# Gate receipts and the scripted manager (S2, after the play test): for decision

Tested branch and commit: `s2-gate-receipts`, `b86d336c` (master b6d40d7c included), careers s151a. Evidence with addresses: FINDINGS "gate receipts". Nothing of this is on master.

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
