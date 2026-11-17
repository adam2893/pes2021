# Five-season audit metrics

`baseline_2026-11-16.tsv` is the output of `ml_audit_test` (ctest `audit_five_seasons`) at commit b20e254 plus the metrics writer: policy `cpu`, start dump probe38/edit38_1.bin, fixed generator seed, 5 season switches. Aggregate counts and statistics only; no game data.

Regenerate and compare:

    PES_DATA=... PES_PRIVATE=... PES_AUDIT_METRICS=/path/current.tsv build/ml_audit_test
    python3 -I src/tools/audit_diff.py tests/behaviour/audit/baseline_2026-11-16.tsv /path/current.tsv

Keys: `S<year>.<stage>.<what>` (season starting July `<year>`; stages end, build, oct, feb, switch, preseason, ctr, fam), `C<year>.fam.*` (calendar-year families, checked before the year turn), `run.*`.
The family check (`*.fam.<name>.status`: ok, not_created, unplayed, no_winner, n/a) only reports. `PES_AUDIT_STRICT_FAMILIES=1` makes failures exit 2.
A change in draw use moves the generator, so compare aggregates, not records.

`after_cheap_fixes_cpu.tsv` and `after_cheap_fixes_idle.tsv` are the full five-season runs after the five fixes of 2026-11-16 (policies cpu and idle); see docs/ml-audit-2026-11-16.md, section "After cheap fixes".

`after_competition_fixes_{cpu,idle}.tsv` are the full runs after the year-turn build, the CL / EL list top-up and the third-place fix (run with `PES_AUDIT_STRICT_FAMILIES=1`, which exit-2s on any failing family or a CL / EL list that is not 16 / 24 / 40). New keys: `S<year>.build.list{2,3,5}_size`, `S<year>.build.slots_empty_t{2,3,5}`, `S<year>.dec.next_*`, `run.entrant_list_failures`. `PES_AUDIT_SLOTS=1` prints the CL / EL slot rows that stayed empty and the reason.


`before_transfer_model_cpu.tsv` is the CPU run at commit 3306589 plus the new keys (its old keys equal after_competition_fixes_cpu); it is the baseline of the transfer-model work. New keys `S<year>.oct.tm.*` / `S<year>.feb.tm.*` (moves 1 July to 1 October and 20 December to 5 February, classified like the game's dumps: perm, new_loan, loan_return, free_signing, release, reset, ages, buyer tiers, rating gaps) and `S<year>.oct.tp.*` / `S<year>.feb.tp.*` (squad sizes, position-group minimums, free pool by age, loans and overdue loans) come from `src/game/ml/transfer_metrics`; the game's values are in docs/transfer-model-metrics.md.

`after_players_moving_cpu.tsv`: CPU run after the three "players move correctly" commits (non-club sides out, free signings from the pool, loan returns on 1 January and no overdue loans); recruitment volume and squad need are not changed yet (compare with `before_transfer_model_cpu.tsv`).

`after_chile_playoffs_cpu.tsv` (regs 160 / 161 filed), `after_libertadores_replace_cpu.tsv` and `after_libertadores_replace_idle.tsv` (the Libertadores replacement; the idle file is `PES_AUDIT_USER=idle PES_AUDIT_STRICT_FAMILIES=1 build/ml_audit_test`, five seasons, about 3.5 minutes, deliberately not a ctest: `audit_idle_one_season` covers the first season).

`stress20_*_v2.tsv` (2026-11-17): the four 20-season runs of docs/ml-audit-2026-11-16.md ("20-season stress test") repeated after the calendar fix (365-day years, no 29 February) and the free-pool fixes of the transfer model; same commands as the v1 files. New keys: `S<y>.<stage>.contract.m<month>.y<n>` (club contracts by end month and years after the date's year, stages end, oct, feb and jul1 = right after the switch), `S<y>.jul1.{free_pool,rostered}`, `S<y>.end.led.*` (free-pool ledger of the season: `pool_in` / `pool_out` by `move` or `reset` and month, `reset_stay`, youth moves), and in list mode (`PES_AUDIT_REFS`) `ref.<dump>.*` with `PES_AUDIT_METRICS`; `PES_AUDIT_SIZES=1` prints per-club squad sizes of the listed dumps.

`stress20_cpu_seed0_v3.tsv` (2026-11-17): the 20-season cpu run (seed 0, `PES_AUDIT_STRICT_FAMILIES=1`) after the World Cup qualifier build (`build_wc_qualifiers`, include key 11) and the freeing of the previous tournament on 5 August (include key 10): the `world_cup` and `world_cup_qual` families are expected in every season ending 4n+3 (from 2023) and 4n+1 (from 2021). Same keys as the v2 files.

`stress20_cpu_seed0_v5.tsv` (2026-11-17): the 20-season cpu run (seed 0, `PES_AUDIT_SEASONS=20 PES_AUDIT_STRICT_FAMILIES=1`) after fees and CPU club budgets (`src/game/transfer/club_money.h`, ours) and the wage rule at permanent moves and free signings. Same keys as v4, plus `S<y>.<stage>.money.{n,mean,p10,med,p90,max}` (the CPU clubs' transfer budgets, units of 100 EUR) and `money.rich_rating` / `money.poor_rating` (mean team rating of the richest and of the poorest fifth of the clubs by budget).
`stress20_*_v6.tsv` (2026-11-18): the four 20-season runs after the 1 January development step, the wage rule at deals, and with CPU club budgets off by default (`cpu_club_budgets`). Same commands and keys as v5.
