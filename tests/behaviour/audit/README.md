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

