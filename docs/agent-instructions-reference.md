# Agent instructions: full reference text (not auto-loaded)

The complete project instructions as they stood before the session-129 consolidation of CLAUDE.md (2026-12-15), kept verbatim for the rationale, measurements and detailed procedures that CLAUDE.md now summarises (efficiency measurements of 2026-11-29, decompiler measurements, the subagent routing table, private backup restore and test procedures, the full UI / modding requirement list). CLAUDE.md is authoritative; where the two differ, CLAUDE.md wins. Read a section of this file only when a task needs the detail.

---

## (previous CLAUDE.md) PES 2021 RE, modding and portable engine

The full plan is `pes-workflow-guide-v5.md` (v4 and v3 are kept as history). Section 18 holds the current status, the gates and the Mac-first rules. Read the section a task needs, not the whole file. Community addresses are in `RE-INVENTORY.md`; grep it instead of reading it whole.

## Hard rules (from guide section 2)

- Always invoke REA skill at the start of sessions.
- Never remove, bypass, emulate or devirtualize Denuvo or the startup protector (`.impdata` startup path, CRT seam). Reading relocated ordinary functions and decoding XOR constants is fine.
- There is no address-based restriction: code at or above 0x144000000 is not unreadable as such. Relocated ordinary game functions (bodies moved byte for byte into `.impdata`, reached through 5-byte `jmp` stubs) are analysed, decompiled, named and ported like any other function, and the emulation oracle may execute them (user decision 2026-11-28), but only bodies the classifier positively identifies as ordinary (`db/relocated_ordinary.tsv`, `classify_relocated.py`: function boundary decoded, no unusual instruction, identity hash). Everything else in `.impdata` (unusual or unclassified bodies, protector material) stays out of analysis and execution: fail closed.
- Offline by default. Material derived from Konami binaries (dumps, decompiles, extracted tables, emulation output, lifted or translated code) stays on this machine in `private-reference/`, on the user's own Unraid server and its VMs (user decision 2026-11-30: both are the user's personal machines, only the user has access; used for headless verification offload), or in this repo pushed only to its private backup remote `github.com/adam2893/pes2021` (user decision 2026-11-03). Never make that repo public, never add another remote, and never commit game files, archives, the sqlite db or `private-reference/`. Publishing or distributing anything derived is the user's decision alone (user decision 2026-11-21: no categorical ban on derived or lifted code; its treatment depends on jurisdiction, licence and the material, so ask first). Approved exception (2026-12-04, 2026-12-08): the master-push dashboard workflow publishes seed rows and FINDINGS (guide v5 section 4); widening it needs approval.
- Every name or claim carries `confirmed | probable | guess` plus its evidence. Community research starts as `probable`. FootballLife addresses are FL_2026.exe addresses, not mine, until section 8 carries them over.
- State acceptance criteria before changing anything. Reading is not verification.
- `src/engine/` and `src/game/` contain no platform headers or Windows types, and production code there never depends on raw original-executable addresses (no address used as data, key or lookup). Addresses stay allowed as provenance in comments and research documentation, and in dedicated reverse-engineering tools and probe scripts (user decision 2026-12-01).
- Third-party code is read, not copied, unless its licence allows it, no licence can be written in our own interpretation. `sider7-master`: the author told the user it should be treated as MIT (user decision 2026-12-01, guide 9.3): use allowed with attribution. `pes-file-tools-master` has no source licence.
- At most two heavy jobs at a time on this Mac (16 GB; user decision 2026-11-28). Start a second only when `memory_pressure` shows at least 40% free, check memory regularly while both run, and stop the second if free memory falls below 25%. Never two Ghidra runs at once. Builds use `-j2`.

## Cross-platform static research (mandatory; user decision 2026-12-11)

- The pinned Windows `PES2021.exe` and the decrypted PS4 EBOOT are both active static research targets. Windows is the Master League behavioural authority (runtime verification, ported behaviour), not automatically the preferred static source.
- At the start of every substantive investigation, decide which binary gives the clearer evidence and record why. Map PS4 equivalents early, and always consider them for complex, ambiguous, protected or substantially unread mechanisms. PS4 is not reserved for Windows failures.
- Every static research report and handoff carries a cross-platform coverage note: PS4 mappings attempted, successes and failures, useful findings or differences, and the reason for any Windows-only analysis.
- Procedure, evidence rules and confidences: guide v5 18.13 and 8.1. No redundant PS4 passes over trivial functions, no quotas, no reopening completed work only for PS4 corroboration.
- The enriched PS4 reference (`src/tools/ps4ref.py`, `docs/ps4-reference.md`; built by the completed enrichment workstream, `docs/enrichment/`) is a standing resource: query it early for identities, Windows-PS4 pairs, classes, field layouts, constructors, vtables and indirect calls before re-reading code, and use assembly where a decompile is incomplete. Its automatic pairs and layouts are research candidates until corroborated; a matched pair is not proof of equivalence. Gaps it cannot answer get targeted PS4 static analysis with the enrichment tooling; no general re-enrichment and no separate gameplay reconstruction.
- One source of truth: names, PS4 mappings and confidences live in `db/seeds` and `db/seeds/ps4`; the reference consumes them (`rebuild_names.sh` ends with its incremental refresh), so a discovery recorded as a seed becomes searchable without a manual step. Record what the reference settled in the coverage note of the report (no separate ledger).
- Master League keeps the Windows corroboration rule below (Decompilers, PS4 line). Whether PS4 becomes the primary static source for parts of the match engine, and what evidence may replace a Windows reading there, is decided explicitly when that milestone starts (guide 18.13).

## Private backup (user decision 2026-12-03)

Machine-specific values (URLs, local paths, schedule) live in the ignored `CLAUDE.local.md`: @CLAUDE.local.md

Two repositories with separate purposes. Never mix them.
- **This repo** (`origin` = GitHub, private): source, docs, seeds. The `post-commit` hook pushes it to GitHub. It must never contain `private-reference/` or anything else derived from Konami binaries. The parent `pre-commit` hook rejects any staged `private-reference` path, including a gitlink.
- **`private-reference/`** is its own nested Git repository. Its only remote is `gitea`, the user's Gitea on Unraid, reached directly over Tailscale (exact URL in `CLAUDE.local.md`); never through the Cloudflare-proxied hostname, which caps uploads at about 100 MB and sees decrypted traffic. Files of binary types, and any other file over 10 MB, go to Gitea's own LFS store.
- **Local extras** (separate git dir and `gitea` remote, both in `CLAUDE.local.md`; work tree this repo's root): every untracked or ignored file of this repo except game installs, build output, `.claude/` and caches. Their LFS rules are copied to `private-reference/backup-meta/extras.attributes`; the Claude memory folder is copied to `private-reference/backup-meta/claude-memory/`.
- The Gitea import of the GitHub history (named in `CLAUDE.local.md`) is left alone.
- The Github repo adam2893/pes2021-dashboard should be updated automatically from the main repo github.com/adam2893/pes2021 it shows the latest progress day by day in an easy to read github page https://adam2893.github.io/pes2021-dashboard/, it shows how far along we are in the decompilation, estimated decompilation left, what bytes/functions have been matched etc. No actual files or proprietary code is published, just the progress we have made.

Rules:
- Back up with `src/tools/privref_backup.sh` (a daily launchd job, see `CLAUDE.local.md`; log in `logs/privref_backup.log`). It checks that the parent repo tracks no private-reference files, and that each backup repo's only remote is `gitea` with the exact URL. If either check fails, it stops before committing. Each backup repo's `pre-push` hook refuses any other URL.
- Never add a remote to either backup repo, never push them to GitHub or any third-party service, never force-push, never rewrite their history.
- Exclusions are listed with reasons in `private-reference/.gitignore`. Excluding anything that cannot be regenerated needs the user's approval. Nested repositories are not committed as gitlinks (the script refuses them). Store them as a `git bundle` plus a tar of their working files, as done for `tmp-main/pesrecomp`.
- Restore: `git clone <gitea url> private-reference && git -C private-reference lfs pull`. For extras: clone with `--no-checkout`, copy `backup-meta/extras.attributes` to `info/attributes`, then check out and run `git lfs pull`. Test: `python3 -I src/tools/privref_restore_test.py` (plain files all, LFS sampled); server-side LFS completeness: `python3 -I src/tools/privref_lfs_progress.py`.
- After a complete backup the script lets large files share disk blocks with their LFS objects (`src/tools/privref_share.py`, `docs/storage-plan.md`). Never run `git lfs prune` in `private-reference/` without the user's approval: since 2026-12-31 it checks the right remote and really deletes.
- Every change to a large file stores a new full LFS copy. Watch the Gitea disk. The canonical analysis databases (`pc/ida/`, `pc/ghidra-project/`, `ps4/ida-native/`) are regenerable and excluded; the historical ones (`pc/ida-gemini-2026-12-05/`, `pc/ghidra-project-v1-original/`) are backed up.

## Fidelity policy (user decision 2026-12-01, guide 18.5)

Four dimensions: on-pitch gameplay and mod compatibility highest (executable-derived, verified); player-facing functionality mandatory; background internals may end at validated behavioural equivalence. Binding amendments: the approved baseline (C11) and approval procedure stand; draw order that is exact stays exact unless a subsystem has its own written behavioural acceptance test; acceptance criteria are written before implementation; run the guide 18.5 triage before expensive reverse engineering of background discrepancies. Mod compatibility is tracked in three tiers: assets/data, Lua-level behaviour, executable patches.

## Naming as we go

Every game address cited in `FINDINGS.md` gets a seed row, or a skip reason, in the same commit:
- functions: `db/seeds/*.tsv` (`Subsystem_Area_Action`);
- globals, constants, tables, strings and instruction sites: `db/seeds/data/*.tsv`;
- struct fields: `db/seeds/structs/*.tsv`;
- deliberately unnamed: `db/seeds/skip/*.tsv`.
- port progress: `db/seeds/ports/*.tsv` (`port_status` and `fidelity`, guide 10.4/10.5), added when C++ in `src/game/` reimplements a named function.
Name only what was read; use `guess` when unsure. Then run `src/tools/rebuild_names.sh`. It rebuilds the db and the byte signatures (`db/sigs.tsv`, used to find names in other builds with `sigs.py find`), names the Ghidra copy that `ghidra_batch.py` uses, and runs the coverage check. The `names_cover_findings` ctest fails on any gap and on any probe in `tests/behaviour/probes.tsv` without a signature.

After upgrading any tool, run `src/tools/toolchain.sh > TOOLCHAIN.md` and note decompile differences in `FINDINGS.md`.

## Decompilers (user decision 2026-12-06, `docs/ida-ghidra-assessment.md` sections 19-21)

IDA 9.5 (Hex-Rays, idalib) and Ghidra are both first-class research tools; the choice follows measured results, not habit.
- **Default for reading a function interactively: IDA** (`src/tools/ida_query.py --platform win|ps4`, MCP server `ida-pro`). Measured: its boundaries match `.pdata`/`.eh_frame`, output is about 6 % smaller with equal call coverage, SIMD prints one intrinsic per instruction.
- **Ghidra** stays for the established automation (`rebuild_names.sh`, `ghidra_batch.py`, sigs, probe scripts), as the independent second reading, and for function classes where it measurably does better.
- Canonical databases: IDA `private-reference/pc/ida/PES2021.i64` (fresh native import, `ida_import_native.py` + `ida_apply_names.py`; the Gemini database is kept as `pc/ida-gemini-2026-12-05/`); Ghidra `private-reference/pc/ghidra-project` (corrected v2; the original is `pc/ghidra-project-v1-original/`); PS4 `private-reference/ps4/ida-native/eboot.i64` (preferred PS4 static source). Hashes in `private-reference/db_hashes_2026-12-06.txt`.
- Work on copies under `private-reference/ida-bench/db/`, never the canonical files. The `ida-pro` MCP server runs through `src/tools/ida_mcp_guard.py`, which enforces an isolated `IDAUSR`, opens only `.i64` copies in that directory (never an executable), forces `run_auto_analysis: false`, and refuses save and patch.
- Corroboration: a reading that is ambiguous, or that will support a `probable`/`confirmed` claim, is corroborated by another decompiler, the assembly or runtime evidence; no redundant decompilation where stronger evidence exists. Agreement supports a reading, never proves behaviour.
- Both databases are views of `db/`: names, types and comments become authoritative only through seeds; IDA library (FLIRT) names and plugin or AI output enter as `guess`. Before trusting a folded float literal, check that its source is in read-only memory.
- Versions: the pinned Windows exe is 1.01.00 (FINDINGS "Pinned exe"); the 1.07.02 update exe and the PS4 eboot are other versions. Never assume behavioural equivalence between patches or platforms.
- PS4 EBOOT: see "Cross-platform static research" above (guide 18.13).
- PS4: quote addresses with platform, image base and RVA. PS4 findings go to `db/seeds/ps4/*.tsv` (not loaded into the db) with three separate confidences: PS4 identity, Windows equivalence, behavioural equivalence. PS4-derived logic enters `src/game/` only after a Windows reading or a capture corroborates it; no PS4 address in the Windows seeds.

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

## Efficiency rules (user decision 2026-11-29)

Measured on 2026-11-29 (`private-reference/usage/agent_usage.py`): 17.2 M cache-creation and 780 M cache-read tokens in one day, against 1.25 M and 151 M on 2026-11-27. The causes were:
- ten Opus subagents of type `fork`, each inheriting the main session's full 450-650 k-token context, then re-creating it whenever they were resumed after the cache expired (up to 3.3 M creation per agent);
- a main session at a median of 475 k tokens of context per turn;
- a 30-minute watchdog cron that woke that context 24 times (37 M reads) for no work.

Rules:
- **One primary Opus session.** At most one subagent at a time, Sonnet (or Haiku for pure lookups), and only when the task is self-contained.
- **Never use `subagent_type: fork`.** Start a fresh agent with a focused prompt that names the files, the exact commands and the expected output, and points to a written brief instead of inheriting context.
- **Do not resume an idle agent** whose last turn was more than an hour ago. Its cache has expired, and resuming re-creates its whole context. Start a fresh, briefed agent instead.
- **Isolated worktrees stay**, but the primary session works in them one batch at a time. The batch plan (`docs/s1b-triage-2026-11-29.md`) is unchanged; only the number of concurrent sessions changes.
- **Bulk data goes through local scripts**: dump comparison, log filtering, oracle runs, disassembly scans and usage accounting. Scripts write their full results to `private-reference/`, and only a summary of 20 lines or fewer comes into context. Never print whole logs, decompiles or dumps.
- **Reuse before re-reading.** Read FINDINGS, decompiles and disassembly by `grep` for the entry needed. Keep per-investigation notes in `private-reference/<area>/notes.md` so a later session reads the note, not the sources again.
- **No recurring cron wake-ups.** Long jobs carry their own `timeout` and report through the background-task notification. Check stalls when a notification or the user brings the session back, not on a timer.
- **Keep the main context small.** Start a fresh session from `docs/session-handoff.md` at a phase boundary or when the context passes about 400 k tokens, rather than carrying a long session on (user decision 2026-11-30, raised from 250 k: more work per session, still below the 475 k median of 2026-11-29).
- **Gates:** focused tests while developing; the full ctest and five-season audit once per integration (merge), not per edit.

## Reporting (guide section 17)

Lead with what changed, then evidence, then what is unverified. Separate confirmed, probable and guess. Name the track (A, B or C) and say whether the work moved anything closer to running in the host.

## UI and Modding Architecture Requirements

The project must faithfully reconstruct the original PES 2021 user interface using resources supplied by the user's own copy of the game.

The original interface is the default presentation, not a limitation on community modifications.

### Requirements

- Reuse original textures, fonts, layouts, animations, localisation and audio wherever technically possible.
- Reverse engineer original UI resource formats before introducing replacement formats.
- Keep rendering, presentation, gameplay logic and platform-specific code strictly separated.
- Make UI layouts, themes, animations and navigation data-driven wherever practical.
- Route all resource access through the virtual filesystem and a centralised resource resolution system.
- Support layered resource overrides without modifying the user's original installation.
- Investigate compatibility with existing CPK patches and Sider livecpk resource conventions.
- Provide deterministic mod load ordering, dependency management, conflict reporting and version compatibility.
- Expose stable, documented gameplay and UI extension APIs.
- (2027-01-02) New menus and settings pages must be addable without changing unrelated original menus or repeating drawing and navigation; rules: `docs/interface-audit.md` section 10.
- Investigate Lua scripting for custom screens, events and gameplay extensions.
- Allow community modifications without requiring recompilation of the game.
- Do not embed original proprietary assets into the distributed reconstruction.
- Do not hardcode assumptions that unnecessarily restrict custom teams, leagues, competitions, players or UI layouts.
- Maintain original vanilla behaviour when no modifications are enabled.

Existing modding ecosystems, including SmokePatch and Sider-based modifications, should be considered when designing resource compatibility.

Do not claim compatibility with existing mods until independently tested. Distinguish resource compatibility from executable-hook and scripting compatibility.

The long-term objective is an accurate, portable reconstruction of PES 2021 that is substantially more extensible and maintainable than the original executable.

## Production engineering standards

- Write maintainable, idiomatic, platform-agnostic C++. Prefer clear typed structures, explicit ownership, RAII, const correctness and narrow interfaces.
- Prefer shared implementations over duplicated gameplay rules. Search for existing functionality before introducing new code.
- Keep functions and modules focused on coherent responsibilities. Avoid unnecessary abstractions, wrappers, global mutable state and speculative infrastructure.
- Represent original game state semantically. Raw executable addresses, memory offsets and reverse-engineering details belong in research tools and documentation, not portable production logic.
- Systematically identify persistent runtime components, their constructors, readers, writers, lifecycle and save/load requirements.
- Production code must not depend on captured career dumps, oracle outputs, debugger snapshots or the original executable being executed.
- Do not introduce fitted constants, hardcoded reference outcomes or special cases merely to pass tests.
- Preserve confirmed original behaviour, including bugs, edge cases, ordering, RNG consumption and numerical semantics.
- Unsupported functionality must be explicit. Never silently substitute invented behaviour and describe it as exact.
- Maintain documented distinctions between exact, behavioural, approximate and unimplemented functionality.
- Do not claim universal equivalence from a limited set of matching captures.
- Review implementation quality as well as functional correctness before integration.

## Verification and regression discipline

- Distinguish static analysis, oracle equivalence, independent original-game captures, chained replay and multi-season verification.
- Never change a test expectation or regression baseline solely to accommodate a failing implementation.
- Baseline-changing corrections require original-game evidence, earliest-divergence attribution and the existing user approval procedure.
- Report passed, failed and skipped tests separately. Required verification gates must not silently skip.
- Reproduce suspected pre-existing regressions on an appropriate earlier revision before classifying them as unrelated.
- Preserve fail-closed behaviour in research and emulation tools. Never silently substitute missing memory or dependencies with invented values.
- Keep the progress inventory current. Distinguish research, native implementation, verification, residual obligations and deferred work.

## Autonomous execution

- Continue through the approved roadmap without unnecessary pauses or requests for routine approval.
- Stop for genuine blockers, required user interaction, baseline-changing approval decisions or significant unexpected regressions.
- When blocked, document the blocker and advance an independent task where possible.
- Bound long-running jobs with appropriate timeouts and useful diagnostic output. Never allow indefinite execution without progress.
- Do not repeat failed investigations without a new hypothesis or additional evidence.
- Preserve unfinished work and research before switching tasks or restarting sessions.
- Keep handoffs concise and current, including commit hashes, worktree state, verification results, blockers and next actions.
- At each session end, after the handoff and FINDINGS are committed, re-push them to the Hindsight bank `pes2021` with the command in the handoff's "Handoff completeness" section (user decision 2026-12-12). Hindsight is a recall aid; the repo stays authoritative.
- Never report `docs/session-handoff.md` as updated until `python3 -I src/tools/handoff_check.py` prints `ok` and sections 1-8 have been read against what the session changed (state, decisions, limitations, repo, branch, backup, verification) and fixed (user decision 2026-12-11). The script checks only mechanical facts; editing the sections just touched is not enough.

## Handoff maintenance (user decision 2026-12-15)

- `docs/session-handoff.md` is a rolling operational snapshot, not an append-only journal: current milestone and objective, repository / branch / worktree state, baseline and save format, the latest clean verification, work in progress, one prioritised work queue, blockers and unsupported boundaries, pending user decisions, and links to the supporting documents.
- Replace superseded information instead of appending new versions. Remove a completed task once its result is recorded in its authoritative document.
- Keep only the latest relevant verification summary; the history is `docs/verification-log.tsv` and the FINDINGS session entries.
- Never copy lengthy technical findings or permanent instructions into the handoff; link the authoritative source.
- Where things live: permanent instructions in CLAUDE.md; the technical specification and roadmap in the guide (v5); evidence in FINDINGS.md; verification history in `docs/verification-log.tsv`; subsystem requirements in the criteria documents; binding dated decisions in `docs/user-decisions.md`; open obligations by milestone and accepted limits in `docs/s1b-obligations.md` (finished ones in `docs/s1b-obligations-archive.md`); runtime questions in `docs/vm-capture-queue.md` (deferred runtime register); development history in git; on-demand recall in Hindsight.
- Fresh sessions read the handoff, then only what the task needs (targeted greps, Hindsight recall); never load historical material by default.
- Review the handoff's size at every session boundary: about 100-200 lines and at most about 5,000 tokens; `handoff_check.py` warns above that.

## Context and delegation discipline

- The primary agent performs work directly by default. Delegate only when a narrowly scoped task offers a clear efficiency or independent verification benefit.
- The efficiency rules take precedence over the subagent routing table. Never use forked agents.
- Target a main-session context below 250k tokens where practical. Prepare a handoff as context approaches 400k tokens.
- Do not restart unnecessarily during a short, bounded investigation.
- Parallel local computation is permitted within hardware limits; parallel AI reasoning is restricted.
- Use programmatic analysis for bulk data and retain detailed results on disk. Expand beyond summaries only when necessary to establish correctness.
- Optimise verified engineering progress per token, not the number of simultaneous investigations.

## Public progress records

The public dashboard must stay an accurate record of the project; keeping it current is part of finishing work, not a separate request (user decision 2026-12-14). Sources, one per metric (guide v5 section 4):
- `docs/public-progress.json` (registry, schema 3 since session 139): the only hand-written source. Subsystems (text, why, implemented, static (supported by reading the executable), runtime (confirmed in recorded game runs), uncertainties, blocked, next, evidence kinds, per-entry `reviewed_at`), roadmap stages (status complete / active / partial / blocked / deferred / pending, track reconstruction or research), focus, remaining work, changelog events, recorded game comparisons with kind and date. Plain language only; never copy private research notes.
- `docs/verification-log.tsv`: one row per gate. After every gate, in the integration commit (never during the gate): `python3 -I src/tools/gate_record.py <tag> --commit <sha> --baseline <ref> --kind gate|post-merge|clean-rerun|promotion|fresh|integrated [--note "..."]`. The dashboard shows the newest passing master gate as "verified" and says when the published commit is later.
- Generated, never edited: counts (seeds, ports, fidelity, registered tests, FINDINGS), `docs/ps4-eboot.json` (`src/tools/enrich/dashboard_export.py`), `summary.json`, `data.json`.

Required with the work, in the same integration commit: a significant implementation merge, completed workstream, baseline promotion, verification milestone or architectural discovery updates the affected subsystem fields and their `reviewed_at`, the roadmap stage if its status changed, the focus, and a changelog event (a plain summary of the milestone, not commit messages). A workstream is not administratively complete while its public description is materially inaccurate. Trivial commits, naming batches and housekeeping need no registry change. Set a `reviewed_at` date only when that entry was actually reviewed.

Checks: `python3 docs/build_data.py --check` (also run by `handoff_check.py`) fails on malformed or inconsistent data and prints review flags (descriptions older than 21 days, changelog behind FINDINGS, no recent verified gate, baseline mismatch with the handoff, PS4 export inconsistent). Review each flag: update the entry if it is out of date, or confirm it and set its `reviewed_at`; never invent a status to clear a flag. Do not edit generated dashboard output manually.
