# PES 2021 RE, modding and portable engine

The plan is `pes-workflow-guide-v5.md` (section 18: status, gates, Mac-first rules; read only the section a task needs). Community addresses: grep `RE-INVENTORY.md`. Rationale, measurements and detailed procedures behind these rules: `docs/agent-instructions-reference.md` (the full pre-consolidation text; not auto-loaded). Machine-specific values: @CLAUDE.local.md

## Hard rules (guide section 2)

- Invoke the REA skill at the start of sessions.
- Never remove, bypass, emulate or devirtualize Denuvo or the startup protector (`.impdata` startup path, CRT seam). Reading relocated ordinary functions and decoding XOR constants is fine.
- No address-based restriction: relocated ordinary game functions in `.impdata` (5-byte `jmp` stubs) are analysed, named, ported and may run in the emulation oracle (user decision 2026-11-28), but only bodies `classify_relocated.py` positively lists in `db/relocated_ordinary.tsv`. Everything else in `.impdata` stays out of analysis and execution: fail closed.
- Offline by default. Material derived from Konami binaries (dumps, decompiles, tables, emulation output, lifted code) stays in `private-reference/`, on the user's Unraid server and its VMs (2026-11-30), or in this repo pushed only to the private remote `github.com/adam2893/pes2021` (2026-11-03). Never make it public, never add another remote, never commit game files, archives, the sqlite db or `private-reference/`. Publishing anything derived is the user's decision alone (2026-11-21: ask first). Approved exception (2026-12-04, 2026-12-08, 2026-12-14): the master-push dashboard workflow publishes seed rows, FINDINGS, `docs/ps4-eboot.json` and (2026-12-20) the external reference catalogue `docs/external-reference.json` (guide v5 section 4); widening it needs approval.
- Every name or claim carries `confirmed | probable | guess` plus its evidence. Community research starts as `probable`. FootballLife addresses are FL_2026.exe addresses until section 8 carries them over.
- State acceptance criteria before changing anything. Reading is not verification.
- `src/engine/` and `src/game/` contain no platform headers or Windows types and never use raw executable addresses as data, keys or lookups; addresses are allowed as provenance in comments, docs, RE tools and probe scripts (2026-12-01).
- Third-party code is read, not copied, unless its licence allows it. `sider7-master`: treat as MIT with attribution (2026-12-01, guide 9.3). `pes-file-tools-master`: no licence.
- Probe files reach the VM only through `src/tools/vm/push_probe.sh <dir>`, which runs the mandatory cdb lint (`src/tools/vm/cdb_lint.py`) and copies nothing on a finding (2026-12-20).
- At most two heavy jobs at once on this Mac, counted over all sessions (16 GB; 2026-11-28, 2026-12-26): start a second only with `memory_pressure` >= 40% free, stop it below 25%. Enforced since 2027-01-02: run builds, ctest, passes, decompilers and anything above 2 GB with `heavy run --name X --mem GB -- command` (`docs/heavy-jobs.md`); a guard ends what runs without it. Never two Ghidra runs. Builds `-j2`. Long jobs carry a `timeout` and report by background notification; no recurring cron wake-ups.
- Work (tools, notes, recordings, sources) is never kept in a temporary folder; only logs and build output may go there, `src/tools/temp_rule.py` decides. Sources are edited in the worktree, so that `src/tools/checkpoint.py` saves them (`refs/checkpoints/<worktree>`: unverified, never merged). Summaries and handoffs name lasting paths only. Why: `docs/incidents/2027-01-02-crash.md`.

## Cross-platform static research (2026-12-11, 2026-12-14; guide v5 18.13, 8.1)

- The pinned Windows `PES2021.exe` (1.01.00) and the decrypted PS4 EBOOT are both static research targets; Windows is the Master League behavioural authority. Never assume equivalence between patches (1.07.02) or platforms.
- At the start of each substantive investigation decide which binary gives the clearer evidence and say why; map PS4 equivalents early for complex, ambiguous or protected mechanisms. No redundant PS4 passes over trivial functions, no quotas, no reopening finished work for PS4 alone.
- Query the enriched PS4 reference first (`src/tools/ps4ref.py`, `docs/ps4-reference.md`); its pairs and layouts are candidates until corroborated. Gaps get targeted PS4 analysis, no re-enrichment.
- External reference catalogue (session 139; FootballLife's FL_2026.exe shares PES2021 1.01.00's layout): `python3 -I private-reference/extref/query.py <regex> [--addr VA]`; `ref.py win <addr>` lists its rows. Rows are leads (relation agrees / extends / contradicts, bytes and semantics as separate evidence); names enter seeds only from our own reading.
- Every static research report carries a cross-platform coverage note (mappings tried, results, differences, reason for Windows-only work).
- Names and PS4 mappings live only in `db/seeds` and `db/seeds/ps4` (three confidences for PS4: identity, Windows equivalence, behavioural equivalence; addresses quoted with platform, image base and RVA; no PS4 address in Windows seeds). PS4-derived logic enters `src/game/` only after a Windows reading or a capture corroborates it. Master League keeps this Windows corroboration rule; the match engine's static source is decided when that milestone starts.

## Decompilers (2026-12-06; `docs/ida-ghidra-assessment.md` 19-21)

- IDA (`src/tools/ida_query.py --platform win|ps4`, MCP `ida-pro`) is the default for reading functions; Ghidra stays for the automation (`rebuild_names.sh`, `ghidra_batch.py`, sigs, probes) and as second reading. Choose by measured results.
- Canonical databases: IDA `private-reference/pc/ida/PES2021.i64`, Ghidra `private-reference/pc/ghidra-project`, PS4 `private-reference/ps4/ida-native/eboot.i64`. Work only on copies under `private-reference/ida-bench/db/`; the MCP server (via `ida_mcp_guard.py`) never saves, patches or re-analyses.
- A reading that is ambiguous or will support `probable` / `confirmed` is corroborated by another decompiler, the assembly or runtime evidence. Agreement supports a reading, never proves behaviour. Database names, FLIRT names and AI or plugin output become authoritative only through seeds: unverified automatic naming suggestions enter as `guess`; a discovery independently corroborated (another decompiler, assembly, runtime evidence) gets the confidence its evidence supports. Check that a folded float literal comes from read-only memory.

## Naming as we go

- Every game address cited in `FINDINGS.md` gets a seed row or a skip reason in the same commit: functions `db/seeds/*.tsv` (`Subsystem_Area_Action`), data and sites `db/seeds/data/`, struct fields `db/seeds/structs/`, deliberately unnamed `db/seeds/skip/`, port status `db/seeds/ports/` (guide 10.4/10.5). Name only what was read.
- Then run `src/tools/rebuild_names.sh` (db, signatures, Ghidra names, coverage, PS4 reference refresh). `names_cover_findings` fails on any gap. Never run it while a gate holds `private-reference/remediation/.gate_lock`.
- After upgrading a tool: `src/tools/toolchain.sh > TOOLCHAIN.md` and note decompile differences in FINDINGS.

## Fidelity and verification (2026-12-01, guide 18.5)

- On-pitch gameplay and mod compatibility highest (executable-derived, verified); player-facing functionality mandatory; background internals may end at validated behavioural equivalence. Exact draw order stays exact unless a subsystem has a written behavioural acceptance test. Run the guide 18.5 triage before expensive RE of background discrepancies. Mod compatibility in three tiers: assets/data, Lua behaviour, executable patches.
- Preserve confirmed original behaviour, including bugs, edge cases, ordering, RNG consumption and numerics. No fitted constants, hardcoded outcomes or test-only special cases. Unsupported behaviour is explicit and fails closed; never present invented behaviour as exact. Keep exact / behavioural / approximate / unimplemented distinct, and never claim universal equivalence from limited captures.
- Distinguish static analysis, oracle equivalence, independent game captures, chained replay and multi-season verification. Never change a test expectation or baseline only to fit an implementation; baseline changes need game evidence, earliest-divergence attribution and the user's approval. Report passed, failed and skipped tests separately; required gates never skip silently. Reproduce a suspected pre-existing regression on an earlier revision before calling it unrelated.
- Production code never depends on dumps, oracle outputs, debugger snapshots or running the original executable. Research and emulation tools stay fail closed: never substitute missing memory or dependencies with invented values.
- Keep the progress inventory current: research, native implementation, verification, residual obligations and deferred work kept apart.
- Focused tests while developing; the full `gates.sh` (and the fresh-career run) once per integration, on an unchanged tree; after each gate run `gate_record.py` into `docs/verification-log.tsv` in the integration commit. After every merge: `src/tools/light_checks.sh`, and the full pass again unless `src/tools/same_inputs.py compare` proves every relevant input identical to a green pass (2026-12-26; never by judgement).

## Progressive playable integration (2026-12-26; guide v5 18.15)

- Every major milestone ends, where practical, with something the user can play, watch or operate, joined to the parts that exist. Joining comes early, before much is built on top of it. A milestone with nothing visible is tried by a short replay of the last playable state.
- Four separate acceptance dimensions, each with its own verdict: automated correctness, fidelity to the original, integration, play as the user experiences it. **Fidelity goes first:** what feels bad but equals the original stays; a user's impression starts a comparison with the original, never free tuning.
- A human test has a written task list of about 15 to 30 minutes and a recorded verdict (`docs/playtests.md`). Where practical a problem can be captured and repeated: state, seeds, inputs. A confirmed fault becomes an automated regression test where practical.
- Temporary presentation only for the match and test views: light, reusable, drawn from the engine's real state. None for menus (the original's are recreated directly).
- A placeholder is named as one in code, output and documents, never counted as reconstructed or verified, and has a row in `docs/s1b-obligations.md` section 10 with the milestone that removes it. A milestone does not close while a placeholder it should have replaced remains.

## Production engineering

- Maintainable, idiomatic, platform-agnostic C++: typed structures, explicit ownership, RAII, const correctness, narrow interfaces, focused modules, shared implementations over duplicated rules; search before adding code; no speculative abstraction or global mutable state.
- Represent game state semantically; systematically identify persistent components (constructors, readers, writers, lifecycle, save/load).
- Review implementation quality as well as correctness before integration.

## UI and modding (full requirement list: `docs/agent-instructions-reference.md`)

- Reconstruct the original PES 2021 UI as the default from the user's own game resources (textures, fonts, layouts, animations, localisation, audio); reverse engineer original formats before inventing replacements; never embed or distribute proprietary assets.
- Keep rendering, presentation, gameplay and platform code separate; data-driven layouts, themes and navigation; all resource access through the virtual filesystem with layered overrides that never modify the installation; deterministic mod load order, dependencies, conflict reporting, versioning; stable documented extension APIs; investigate Lua and CPK / Sider livecpk / SmokePatch conventions; no hardcoded limits on teams, leagues, competitions, players or layouts; vanilla behaviour with no mods. Community modifications must be possible without recompiling the game. New menus and settings pages must be addable without changing unrelated original menus or repeating drawing and navigation (milestone UI-16, rules: `docs/interface-audit.md` section 10).
- Never claim compatibility with existing mods until tested; distinguish resource compatibility from executable-hook and scripting compatibility.

## Private backup (2026-12-03; procedures: `docs/agent-instructions-reference.md` "Private backup")

- This repo (`origin`, private GitHub; the `post-commit` hook pushes) never contains `private-reference/` or anything derived from Konami binaries (the `pre-commit` hook rejects it). A merge commit does not trigger the hook: push by hand and verify with `git ls-remote`.
- `private-reference/` and the local extras are separate repositories whose only remote is `gitea` on the user's Unraid over Tailscale (URLs in CLAUDE.local.md; never the Cloudflare hostname). Back up with `src/tools/privref_backup.sh` (daily launchd job). Never add a remote to them, push them elsewhere, force-push or rewrite their history. Excluding anything not regenerable needs approval; nested repositories are stored as bundle + tar, never as gitlinks. Watch the Gitea disk (every large-file change is a new LFS copy).
- The dashboard repo `adam2893/pes2021-dashboard` (https://adam2893.github.io/pes2021-dashboard/) is updated automatically from master and shows progress only, never files or proprietary code.

## Public progress records (2026-12-14; guide v5 section 4)

- `docs/public-progress.json` is the only hand-written source (plain language, never private notes). A significant merge, completed workstream, baseline promotion, verification milestone or architectural discovery updates the affected subsystem fields and `reviewed_at`, the roadmap stage, the focus and a changelog event in the same integration commit. Trivial commits and naming batches need none.
- The same register now has six `workstreams` records, including the detailed milestone list. For a significant approved public progress update, the owning session updates only its relevant record (status, scope, stage, summary, next, milestone states and review date); update the existing roadmap and changelog when acceptance changes. The scope distinguishes accepted work, unmerged branch work, prototypes, studies and plans. Never turn a candidate into accepted without the normal approval and verification. Public summaries are exported automatically on master pushes; do not edit the website or generated summary by hand, scrape private branches, or copy private records to the register. The interface audit supplies the public page counts automatically.
- Generated, never edited: counts, `docs/ps4-eboot.json`, `docs/external-reference.json` (`private-reference/extref/build_catalogue.py --public`), `summary.json`, `data.json`. `python3 docs/build_data.py --check` (also run by `handoff_check.py`) must pass; review every flag (update the entry or confirm it; never invent a status).

## Agents, context and efficiency (2026-11-29, 2026-11-30)

- One primary Opus session works directly. At most one subagent at a time, only for a self-contained task with a clear benefit, Sonnet (Haiku for pure lookups), with a focused written brief and its own temp dir. Never `subagent_type: fork`; never resume an agent idle for over an hour. Subagents do not edit FINDINGS or promote anything to `confirmed`. Routing table: `docs/agent-instructions-reference.md`. Development happens in separate worktrees, one batch at a time; parallel local computation is fine within the hardware limits, parallel AI reasoning is not.
- Bulk data goes through local scripts that write full results to `private-reference/` and bring back 20 lines or fewer. Never print whole logs, decompiles or dumps. Reuse notes before re-reading; keep per-investigation notes in `private-reference/<area>/notes.md`.
- Never load FINDINGS.md whole: use `python3 -I src/tools/findings_index.py [regex | --show <line>]`, grep, and Hindsight recall.
- Target main context below 250k tokens; at about 400k prepare the handoff and start a fresh session.

## Scope discipline

- Distinguish mandatory milestone acceptance requirements from optional research, engineering improvements and future functionality. Do not expand an active milestone indefinitely through unrelated discoveries: record non-blocking obligations for the appropriate later milestone (`docs/s1b-obligations.md`, guide 18 roadmap).

## Autonomous execution

- Continue through the approved roadmap without routine approval requests (offline work needs none). Stop only for genuine blockers, required user interaction (VM), baseline approvals, significant regressions or material architectural decisions. When blocked, document it and advance an independent task. Do not repeat a failed investigation without a new hypothesis. Preserve unfinished work before switching tasks; bound long jobs with timeouts and useful diagnostics. Optimise verified progress per token.
- At each session end: handoff and FINDINGS committed, then the Hindsight refresh command from the handoff (bank `pes2021`, 2026-12-12; the repo stays authoritative).

## Handoff maintenance (2026-12-15)

- `docs/session-handoff.md` is a rolling operational snapshot (milestone, repo / branch / worktree state, baseline and save format, latest clean verification, work in progress, one prioritised queue, blockers, pending decisions, links), about 100-200 lines and at most about 5,000 tokens. Replace superseded text; remove completed tasks once recorded in their authoritative document; keep only the latest verification summary; never copy findings or permanent instructions into it.
- Where things live: instructions here; specification and roadmap in the guide; evidence in FINDINGS.md; verification history in `docs/verification-log.tsv`; subsystem requirements in the criteria documents; dated binding decisions in `docs/user-decisions.md`; open obligations by milestone and accepted limits, all stages, in `docs/s1b-obligations.md` (finished and superseded ones only in `docs/s1b-obligations-archive.md`); runtime questions in `docs/vm-capture-queue.md`; history in git; recall in Hindsight.
- Never report the handoff as updated until `python3 -I src/tools/handoff_check.py` prints `ok` (it warns above the size target) and sections 1-8 have been read against what the session changed (2026-12-11). Review its size at every session boundary.

## Reporting (guide section 17)

Begin every session report with a plain-English explanation of what gameplay functionality changed, why it matters, which milestone it advances, and what remains before that milestone closes. Technical details follow: what changed, then evidence, then what is unverified. Separate confirmed, probable and guess. Name the track (A, B or C) and say whether the work moved anything closer to running in the host.
