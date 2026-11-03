# PES 2021 RE, modding and portable engine

The full plan is `pes-workflow-guide-v3.md`. Read the section a task needs, not the whole file. Community addresses are in `RE-INVENTORY.md`; grep it instead of reading it whole.

## Hard rules (from guide section 2)

- Never remove, bypass, emulate or devirtualize Denuvo or the startup protector (`.impdata` startup path, CRT seam). Reading relocated ordinary functions and decoding XOR constants is fine.
- Offline only. Nothing derived from Konami binaries leaves this machine.
- Every name or claim carries `confirmed | probable | guess` plus its evidence. Community research starts as `probable`. FootballLife addresses are FL_2026.exe addresses, not mine, until section 8 carries them over.
- State acceptance criteria before changing anything. Reading is not verification.
- `src/engine/` and `src/game/` contain no platform headers, Windows types or raw game addresses.
- Third-party code is read, not copied, unless its licence allows it. `sider7-master` and `pes-file-tools-master` have no source licence.
- One heavy job at a time on this Mac (16 GB). Builds use `-j2`. Never run two agents that build or run long analyses at once.

## Naming as we go

Every game address cited in `FINDINGS.md` gets a seed row, or a skip reason, in the same commit:
- functions: `db/seeds/*.tsv` (`Subsystem_Area_Action`);
- globals, constants, tables, strings and instruction sites: `db/seeds/data/*.tsv`;
- struct fields: `db/seeds/structs/*.tsv`;
- deliberately unnamed: `db/seeds/skip/*.tsv`.
Name only what was read; use `guess` when unsure. Then run `seed_db.py`, `classify_relocated.py` and `ghidra_apply_names.py` (it names the Ghidra copy in `private-reference/pc/ghidra-project`, which `ghidra_batch.py` uses). The `names_cover_findings` ctest fails on any gap.

## Subagent routing (cost order: cheapest first)

| Task | Use | Model |
|---|---|---|
| Find an address, name, file or note | `caveman:cavecrew-investigator` | haiku |
| Name a batch of decompiled functions (guide 7.5) | `pes-namer` | sonnet |
| Try to falsify a claim, check section 12 rows, review a naming batch | `pes-skeptic` | sonnet |
| Write portable C++ (format readers, `src/game/` logic) with tests | `pes-porter` | sonnet |
| Review a diff | `caveman:cavecrew-reviewer` | haiku |

The main session plans, picks the next smallest falsifiable check, and writes `FINDINGS.md`. Subagents return results; they do not edit `FINDINGS.md` or promote anything to `confirmed`.

Typical loop for one subsystem: investigator gathers seeds, then pes-namer names a batch, then pes-skeptic checks 10 to 20 percent of it, then pes-porter writes the C++ and tests. Run these one after another, not in parallel.

## Reporting (guide section 17)

Lead with what changed, then evidence, then what is unverified. Separate confirmed, probable and guess. Name the track (A, B or C) and say whether the work moved anything closer to running in the host.
