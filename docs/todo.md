# Work list (current)

Updated 2026-11-18. It replaces docs/todo-2026-11-08.md and docs/todo-2026-11-13.md, which are kept for history. In the 2026-11-13 list, item 4 (CPU transfer search) was replaced by the behavioural transfer model (FINDINGS 2026-11-17); the game's search itself is still not ported.

## Now

1. Done 2026-11-18: lineup slots (FINDINGS "lineup slot map kept in step with the squad").
2. Done 2026-11-18: competition slot shortcut (FINDINGS "continental slot picks, the taken-club rule read"). Left: reg 115's tie-break and the 1208 / 2067 miss in probe 47's EL list.
3. Done 2026-11-18: resource assessment (report in private-reference/scratch_resources/assessment.md, local only). Small leads: PlayerRecord +0x147 bits 4 and 6 and the form arrow order; dt18 `injury.o` values against the injury draws; field28 as the in-game Form stat. None helps ageing, retirement, development, tie-breaks or +0x174.

## Later (needs a decision or the VM)

4. Idle-user squad decay. An idle user's squad falls below 11 from season 3. A VM run with an idle user would show whether the game auto-renews contracts.
5. Population ageing. In the 20-season runs, mean age falls from 26.8 to 24.7 and retirements from 770 to 560 a season. There is no game reference after 2023. A long VM simulation could give one, and the same run could answer item 4.
6. The game's retirement flag rule, the 1 January decline of flagged players, and the caller of the 1 January development step.
7. Keys 12 and 13 (Euro and other tournaments), the early BuildGroups caller 0x14135F0B0, and the day-advance routine.
8. The 28 unexplained January wage misses (probe 51), and the units of the market value field.
9. CPU fees and budgets as an optional feature of our own (off by default).
