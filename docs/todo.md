# Work list (current)

Updated 2026-11-18. It replaces docs/todo-2026-11-08.md and docs/todo-2026-11-13.md, which are kept for history. In the 2026-11-13 list, item 4 (CPU transfer search) was replaced by the behavioural transfer model (FINDINGS 2026-11-17); the game's search itself is still not ported.

## Now

1. Lineup slots. In the model, `club_starter_slot_invalid_or_duplicate` fires for 3 to 102 clubs per snapshot. In the game's dumps it fires for 0 of 555 clubs (probes 38, 42 and 51). The cause is that roster changes never update `Team::slots`. Fix by reading and porting what the game does to the formation slot map on a squad remove or add.
2. Competition slot shortcut. `slots_empty_t2/t3/t5` leave 1 to 3 CL and EL places empty in most seasons. Read the game's place-filling rule and replace our duplicate-place shortcut.
3. Resource assessment, report only. Cover the dt18 PDFs (Aoba, MarcoZ), `pes-gameplay-editor-master`, the Edit file PDF, the Aoba engine research PDF (compare it with `private-reference/aoba/aoba.txt`), FoxDen `patterns.h`, the Sider 7 Lua guide, `Leg.dat info`, `Aoba:1000 games test` and `PES2019_research_index/`.

## Later (needs a decision or the VM)

4. Idle-user squad decay. An idle user's squad falls below 11 from season 3. A VM run with an idle user would show whether the game auto-renews contracts.
5. Population ageing. In the 20-season runs, mean age falls from 26.8 to 24.7 and retirements from 770 to 560 a season. There is no game reference after 2023. A long VM simulation could give one, and the same run could answer item 4.
6. The game's retirement flag rule, the 1 January decline of flagged players, and the caller of the 1 January development step.
7. Keys 12 and 13 (Euro and other tournaments), the early BuildGroups caller 0x14135F0B0, and the day-advance routine.
8. The 28 unexplained January wage misses (probe 51), and the units of the market value field.
9. CPU fees and budgets as an optional feature of our own (off by default).
