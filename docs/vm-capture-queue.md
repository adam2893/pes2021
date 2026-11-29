# VM capture queue (consolidated)

Every S1b, S1c or K9 item that cannot be closed without a capture from the Windows VM. Ordered so one VM session does the most with the fewest career setups. Staged probes have their files and steps in `private-reference/probeNN/READMEnn.md`. Unstaged rows still need their probe written; that is offline work for the main session, done before the VM session where possible.

Last updated: 2026-11-29.

| order | probe | status | blocks | career / setup | stop condition |
|---|---|---|---|---|---|
| 1 | 66e: scout step pre-value checks (66, 66b, 66c, 66d done 2026-11-29) | **staged** (`private-reference/probe66e`) | U10/T1: ScoutComponent_Step's 14-day Below(2) and shuffle; the chained-day breaks in probes 38 and 40 | an ML career with a hired scout; Proceed one day at a time | log line `PROBE66_DONE` |
| 2 | 67: user-match squads | **done 2026-11-29** (cause found and ported) | match-sim chain spans whose first break is a user-club match | an ML career; play, or sim, two user matches | README67.md |
| 3 | U12 gate clear: EditData +0x1787A4E | not staged | U12 (user-match gate also gating duty stamina) | a career where the gate is clear (writer not read yet: read first, offline) | - |
| 4 | F1: owner objectives across activation and result | not staged | F1 `MLObjectives_DayStep` (0x14132DC10), F6 | an ML career run from creation past the first objective's evaluation | - |
| 5 | C22: WC qualifier pot order on 5 Aug 2020 | not staged | C22 | a career crossing the qualifier draw step | - |
| 6 | C2 / C29: European-place replacement and CL qualifier duplicate rule | not staged | C2, C29 | a season end where a qualified club is already entered | - |
| 7 | U20 / U22 / C32: stamina, trait-10 condition boost, match tie rules | not staged | U20, U22, C32 | a career with a trait-10 player and a match that reaches penalties | - |
| 8 | K9-R1..R5, R7: user-related creation branches | not staged; need edited data | K9 residuals | an edited save where the creation-day pass bids for a user player, or more than 40 state-3 records | - |
| 9 | D2b: user player table (EditData +0x1676324) | not staged; can likely ride on probe 66's career | D2b user-team development pass | any ML career; dump the table at a development day | - |
| 11 | C21 key 12: the 2023 build of regs 0x2C, 0x2E, 0x68 (5 August of a year with low bits 3) | not staged; a dump just before and after 5 August 2023 (the step day), with the generator state | key 12 stays **probable** until then; also shows reg 0x2E's list (DrawPots path) and whether knockout regs 42, 43, 45 are refilled | an ML career advanced to late July 2023 (or an edited save with the date moved, if the loader allows) | - |
| 10 | UI screenshots: top mode-select menu at rest (topModeSelectDMM over topModeSelectDMMBg) and the ML start-type screen (modeStartType) | not staged; no debugger needed, plain screenshots at 1920x1080 | resting tile positions (frame scripts not decoded), the `page` scroll of modeStartType, wave texture noise (dither or decode error) | any profile; main menu, then Master League start | - |

Rules for every probe: no hot breakpoints, guard the dumps, the simulation must close before the probe stops, no fixed dump count, and no scp while the probe runs (memory notes on cdb probes).
