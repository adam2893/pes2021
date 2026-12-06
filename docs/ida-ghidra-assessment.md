# IDA Pro / Hex-Rays versus Ghidra for PES 2021: assessment (2026-12-06)

Status: assessment only. No production code, database, baseline, roadmap or T7 state was changed. Track B tooling.
Raw results (derived material) live in `private-reference/ida-bench/`; this file holds counts and conclusions only.

**Update 2026-12-06 (second pass, sections 13-18 supersede where they differ):** the corrected Ghidra project
exists (section 13); the option effects were isolated (Switch Analysis = body growth; Parameter ID = the
0x1413B80A0 drop; Function ID = MSVC runtime names). Two statements in section 1 were wrong and are corrected
there: the original project stores *no* analysis option values (an unregistered option returns whatever default
the caller passes, which is where "False" came from), and the protected `.impdata` span starts at 0x143D14000,
not 0x144000000.

## 1. Summary

- **Recommendation: B now (Ghidra primary, IDA selectively through idalib), moving to a thin D (one shared query
  interface over both backends) before ME.** Not C: Ghidra is not the weak link we assumed. Most of the defects
  attributed to "Ghidra" are defects of our 2026-11 import configuration, and they are fixable in a few hours.
- **Fix the Ghidra import first (highest value, lowest cost).** pesrecomp's import script tried to *disable* nine
  analyzers; six writes failed with `NoTransactionException` and the project stores no option values at all
  (corrected: an earlier draft read "stored False", an artefact of `getBoolean(name, False)` on an unregistered
  option). Which analyzers ran in 2026-11 is therefore known only from behaviour. Benchmark evidence:
  - the FINDINGS case "Ghidra drops these blocks as unreachable" (0x1413B80A0) is caused by the missing callee
    prototype (Parameter ID off), not by the decompiler: giving 0x1413B7910 a five-argument prototype on a copy
    restores the loop (14 "Removing unreachable block" warnings down to 1, the two missing calls reappear);
  - re-running switch analysis on a copy grows 0x140F930C0's analysed body from 55 to 247 bytes (IDA: 336);
  - Function ID off leaves the MSVC stack-cookie check (`FUN_14159f3e0`) in every function with a stack buffer.
- **IDA is already installed and working headless**: IDA Professional 9.5, Hex-Rays, idalib, `ida-pro-mcp` 2.0.0,
  an existing `PES2021.i64` with our db names applied (`src/tools/ida_apply_names.py`). Open 5.9 s; 15 functions
  decompiled in 3.0 s total. No purchase, installation or migration is needed for B.
- **Where IDA measurably helps:** about 20% fewer pseudocode tokens (55.4k vs 68.5k over 15 functions; fewer in
  11 of 15), float constants folded into the expression (`/ 100.0 ... / 365.0` in the B10b training formula,
  where Ghidra shows globals), SIMD as `_mm_*` intrinsics rather than pseudo-calls, robustness to missing
  prototypes. **Where it is worse:** 48% more `goto` (145 vs 98) and IDA-style offset arithmetic. Apart from the
  configuration-caused drop above, no backend difference in called functions was found; no line-by-line semantic
  comparison was done. Neither is a substitute for disassembly and captures.
- **Adopt during S1b at zero migration cost** (second opinion on demand), defer any pipeline work to S2, and
  set up the shared interface before ME, where the SIMD/float advantage matters most.

## 2. Current tooling (inventory)

| Item | State |
|---|---|
| Ghidra | 12.1.2 import (project `private-reference/pc/ghidra-project`, 1.1 GB, 188,117 functions, analysis 3,300 s), Ghidra 12.2 installed now |
| Ghidra automation | pesrecomp `ghidra_query.py` (PyGhidra, JSON per VA: function, signature, decompile, disassembly, xrefs, data types, strings), `src/tools/ghidra_batch.py` (one JVM, 5 GB heap), `ghidra_apply_names.py` (db names into a named copy), `rebuild_names.sh` |
| Source of truth | `db/seeds/**.tsv` -> `db/functions.sqlite` (names, confidence, evidence), `db/sigs.tsv`, FINDINGS. Both tool databases are *views* of it |
| Ghidra import options | Intended off: all nine (Parameter ID, Switch Analysis, Aggressive Instruction Finder, ASCII Strings, Apply Data Archives, Create Address Tables, Function ID, PDB Universal, PDB MSDIA); three writes reported success, six failed; no values are stored in the project (checked 2026-12-06). Behaviour shows switch analysis and Function ID did not run |
| IDA | 9.5 Professional + Hex-Rays (arm64 macOS), idalib venv `~/Applications/ida-mcp/venv`, `ida-pro-mcp` 2.0.0 headless config `~/Applications/ida-mcp/ida-mcp.json` (registered 2026-12-06 as Claude Code MCP server `ida-pro`, local scope, section 15) |
| IDA database | `private-reference/pc/ida/PES2021.i64` (483 MB, 118,334 functions, db names applied) |
| IDA plugins already in `~/.idapro/plugins` | HexRaysPyTools, abyss, xray, classy, diaphora, lighthouse, IFL, IDAMagicStrings |
| REA MCP | can open IDA (`provider_id: "ida"/"hexrays"`, private copy of the .i64) and Ghidra; Kuna optional |

## 3. Benchmark method

Three configurations, same 15 functions, never touching the original databases:

1. **G1**: existing Ghidra project, decompile only (`src/tools/ghidra_bench.py`).
2. **G2**: copy of the project, `Decompiler Switch Analysis` and `Function ID` enabled, enabled analyzers re-run on
   the 15 function spans in memory (72.5 s), never saved. **G3**: G2 copy plus one corrected callee prototype.
3. **IDA**: copy of `PES2021.i64`, opened without re-analysis (`src/tools/ida_bench.py`), never saved.

Comparison: `src/tools/decomp_compare.py` (lines, tokens = characters/4, goto, switch/case, called names; a callee
present in one run and not another flags dropped code, then checked in the disassembly). Constants were compared as
sets. Timings: IDA = Hex-Rays decompile only; Ghidra = full `ghidra_query` record (decompile + disassembly + xrefs),
so the Ghidra figure is an upper bound. JVM / idalib start-up excluded (IDA open 5.9 s).

Sample (names from our db): verified ports ScoutComponent_Step 0x140F1E410, Injury_PickType 0x14150F7D0,
MLObjectives_UserMatchPost 0x14132E2A0; Ghidra problem cases Competition_SlotPick_FillCountry 0x1413B80A0,
ComAgentComponentBase_HandleMessage 0x140F930C0 (jump table); T7 process 23 0x140FB4790 and its two unread callees
0x140C78C90, 0x140F56320; B10b ML_UserClub_DailyStep 0x1412E3500, ML_UserClub_DailyPointsRoll 0x1412DF260,
MLUser_TrainingGrowth_Player 0x141535AE0; ME proxies = the four functions below 0x144000000 (size <= 4 KB) with the
most packed-SIMD instructions: 0x141AD3050, 0x1415C34C0, 0x1423A8540, 0x1415C92D0 (unnamed).

## 4. Results

| Function | IDA tok | G1 tok | G2 tok | IDA goto | G2 goto | Notes |
|---|---|---|---|---|---|---|
| ScoutComponent_Step | 10,698 | 12,381 | 12,185 | 70 | 45 | IDA recovers a 4-case switch; same callees |
| Injury_PickType | 1,664 | 1,700 | 1,679 | 6 | 3 | equivalent |
| MLObjectives_UserMatchPost | 1,942 | 1,744 | 1,736 | 8 | 5 | equivalent |
| SlotPick_FillCountry | 1,119 | 1,116 | 1,119 | 7 | 1 | G1/G2 drop the standings loop; G3 (prototype fixed) recovers it |
| ComAgent HandleMessage | 376 | 337 | 337 | 7 | 0 | both show the 8-case switch; Ghidra body 55 B (G1), 247 B (G2), IDA 336 B |
| T7 process 23 + 2 callees | 1,005 | 1,125 | 1,124 | 0 | 0 | equivalent; nothing new about the unread callees |
| B10b DailyStep | 2,100 | 2,432 | 2,387 | 4 | 5 | equivalent |
| B10b DailyPointsRoll | 5,813 | 7,538 | 7,392 | 26 | 15 | Ghidra shows memset/qmemcpy where IDA inlines loops |
| B10b TrainingGrowth | 4,816 | 5,811 | 5,738 | 16 | 10 | IDA folds float literals (100.0, 365.0); Ghidra shows `.rdata` globals |
| 4 SIMD functions | 25,833 | 34,875 | 34,808 | 1 | 14 | IDA `_mm_*` intrinsics; Ghidra `sqrtps()`/`divps()` pseudo-calls, cookie call |
| **Total (15)** | **55,366** | **69,059** | **68,505** | **145** | **98** | IDA fewer tokens in 11/15 |

Other measurements:
- **Function boundaries.** All 15 starts agree. Ends agree to one byte (IDA end exclusive, Ghidra inclusive), except
  0x140F930C0 (jump-table targets, fixed by switch analysis). Whole program below 0x144000000: IDA 117,219,
  Ghidra 183,008, both 116,609. Of the 66,399 Ghidra-only entries, 43,216 are 12-byte MSVC unwind funclets
  (`lea rcx,[rdx+off]; jmp dtor`), most others small thunks; IDA folds funclets into their parents through the EH
  data. IDA-only: 610 (not examined). Neither backend lost game code in this sample.
- **Indirect calls / vtables.** Not measured. Without class types neither backend can name a vtable target;
  IDA's built-in RTTI parsing and the plugins in section 6 are the lever.
- **Correctness against runtime evidence.** The three verified ports were written from Ghidra output and match
  captures. IDA's pseudocode for them calls the same named functions (differences are thunk naming and the cookie
  call). Constant sets differ in 2-37 values per function; the samples checked were representation (decimal vs hex,
  offset units, folded floats), but not every difference was checked, and no line-by-line semantic comparison was
  done. So IDA adds no new correctness signal on the verified functions, and the only confirmed misleading output
  in the sample is G1/G2's 0x1413B80A0, explained by configuration. 15 functions do not establish general equivalence.
- **Float constants (open cause).** `.rdata` is read-only in the PE section table, yet Ghidra did not fold the B10b
  float constants. Candidate causes (data typing, block mapping) not tested.

## 5. GhIDA, DecLib and a shared interface

- **GhIDA** (Cisco Talos, last update 2021-02): IDA 7.x, Ghidra 9.1.2, works by `idaxml` export + headless Ghidra per
  function. Not practical with IDA 9.5 / Ghidra 12, and redundant: both decompilers already run headless here.
  Yagi (2024) is the same idea and also stale.
- **DecLib / libbs** (BinSync): one Python API over IDA >= 8.4, Ghidra >= 12 (PyGhidra), Binary Ninja, angr;
  headless; functions, types, structs, comments as TOML/JSON artifacts. Fits as a *sync* layer (names and types
  both ways). It does not expose what our workflow uses most: raw disassembly records, xref kinds, switch tables,
  analysis warnings, `ghidra_query`'s JSON. Verdict: not as the query interface; optionally later as the type/name
  pusher if hand-written apply scripts become a burden.
- **Preferred: our own thin interface** (section 7): two small backends (idalib, PyGhidra) emitting the existing
  `ghidra_query` JSON shape, so no consumer changes. Most of it exists already (`ghidra_query.py`,
  `ida_bench.py`, `ida_apply_names.py`).

## 6. Plugins (hex-rays plugin repository, 288 entries, filtered list in `private-reference/ida-bench/web/plugins_relevant.tsv`)

Not run yet: executing cloned third-party plugin code inside idalib was blocked by this session's permission
classifier, so everything below is from documentation and repository metadata, not measured.

| Plugin | Use for us | Notes |
|---|---|---|
| IDA Pro MCP (13.7k stars) | agent access | installed; register in Claude Code to use. REA can also drive IDA |
| PyClassInformer | MSVC x64 RTTI: class names, vftables, ctor/dtor candidates | cheap mass naming of component classes; IDA 7.4-9.3 tested; licence "Other" |
| symless (MIT), Suture (MIT) | automatic struct/class recovery from pointer use | EditData, component and match-engine layouts |
| hrtng (GPL-3) | struct building, virtual-call help; HexRaysPyTools successor | C++ build against the 9.5 SDK on macOS required |
| ApplyCalleeTypeEx (Apache-2) | prototypes on indirect calls | component vtable dispatch |
| BinExport + BinDiff (Apache-2) | diff/name carry-over across IDA and Ghidra, PC/PS4/FL_2026 | both backends; complements `sigs.py` |
| diaphora (AGPL) | diffing, name import | already installed |
| IDASQL | SQL over the database | bulk queries with small output |
| IDAssist / IDAssistMCP (MIT), Gepetto (GPL-3) | LLM explanation, rename proposals, RAG/knowledge graph | allowed (user 2026-12-06). Overlaps this session + MCP; IDAssist's graph/RAG could reduce re-reading. Output enters only as seeds with `guess`/`probable` |
| lucid, HRDevHelper | microcode/ctree inspection | debugging Hex-Rays output only |

Not recommended: GhIDA, Yagi, Virtuailor, IDArling, YaCo, dsync (stale); d810-ng (deobfuscation, not needed here).

## 7. Recommended architecture

```
db/seeds/**.tsv  ->  db/functions.sqlite  (single source of truth: names, confidence, evidence, types later)
        |                         |
 ghidra_apply_names.py      ida_apply_names.py        (one-way, regenerable views; never edited by hand)
        v                         v
 Ghidra named copy           IDA .i64 copy
        \                         /
         decomp query <va> --backend ghidra|ida|both   -> same JSON shape as ghidra_query, cached under
                                                         private-reference/decomp/<backend>/<va>.json
```

Rules: names, types and comments enter only through seeds; an edit made in either GUI is copied back into a seed
before it counts. Evidence cites the backend (`ghidra-12.2` / `hexrays-9.5`) like any other source. A disagreement
between backends is a finding to settle from disassembly or a capture, never by majority. Function addresses are
the key in both; funclet and thunk differences are normalised by the parent-function lookup.

## 8. Plan and effort

| Step | When | Effort |
|---|---|---|
| 1. Ghidra re-import with the options set inside a transaction (Switch Analysis, Function ID, Parameter ID, ASCII Strings, Address Tables), then `rebuild_names.sh`; diff names/function count against the old project | S1b, at a convenient pause (one Ghidra job, ~1 h analysis) | 0.5 day |
| 2. Use IDA on demand: `ida_bench.py` for a second opinion when Ghidra warns ("Removing unreachable block", switch, cookie noise) or for float/SIMD code | S1b now | none |
| 3. Register `idalib-mcp` (or REA's IDA provider) in Claude Code for interactive queries | S1b, optional | 0.5 h |
| 4. Run the plugin trials (PyClassInformer, symless, ApplyCalleeTypeEx, BinExport) on a copy | after user approval of third-party plugin execution | 0.5-1 day |
| 5. `decomp query` interface: IDA backend emitting the `ghidra_query` JSON shape, cache, `--backend both` | S2 | 1-2 days |
| 6. Types and structs flow from seeds (`db/seeds/structs`) into both databases | S2, before ME | 2-3 days |

S1b: steps 1-2 speed up the remaining T7/B10b/B3/B7 reading slightly (fewer misleading drops, fewer tokens on long
functions). They do not change the critical path, which is VM captures and behavioural verification, so no S1b work
should wait on tooling. ME: SIMD/float readability, type propagation and vtable recovery matter far more there;
steps 5-6 should land before ME starts.

## 9. Costs, risks and limits

- **Licence and infrastructure:** IDA 9.5 Professional and Hex-Rays are already licensed and installed; no new cost
  for B. Disk: IDA .i64 483 MB (+~1.2 GB unpacked while open); Ghidra project 1.1 GB. Each changed database adds a
  full LFS copy to the Gitea backup (watch the disk). Memory: idalib ~0.5 GB; Ghidra 5 GB heap; never run two
  Ghidra jobs; IDA plus Ghidra together only within the two-heavy-jobs rule.
- **Two sources of truth** if anyone renames in a GUI without a seed. Mitigation: apply scripts overwrite; checks
  compare tool names with the db.
- **Hex-Rays readability is not correctness:** more `goto`, different offset units, hidden helpers (cookie,
  inlined memset). Ports still follow disassembly and captures.
- **PS4 eboot** was not benchmarked. The pesrecomp PS4 dump exists (guide section 8). IDA needs an Orbis/PS4 ELF
  loader plugin or a manual ELF load; Ghidra has one via the community GhidraOrbis loader. Unverified here.
- **Protected code:** both backends must keep the fail-closed rule: inside the `.impdata` segment
  (0x143D14000..0x15B952000) or at/above 0x144000000, only eligible relocated bodies (`relocated_body.eligible`)
  are analysed. `ida_apply_names.py` creates functions only for eligible bodies; `ida_query.py` refuses other
  addresses there (tested); `ida_bench.py`'s SIMD scan skips the segment. The four SIMD picks were all below it.
- **Sample size:** 15 functions; the token and goto ratios are indicative, not general.

## 10. Reproduction

Versions: IDA Professional 9.5 (idalib, Python 3.12 venv `~/Applications/ida-mcp/venv`, ida-pro-mcp 2.0.0);
Ghidra 12.2 runtime over a 12.1.2 project (pesrecomp `.venv`, PyGhidra, heap 5 GB). Token counts are estimates
(characters / 4); no Anthropic API key is available for `count_tokens` (the account uses OAuth).

```
VAS="0x140f1e410 0x14150f7d0 0x14132e2a0 0x1413b80a0 0x140f930c0 0x140fb4790 0x140c78c90 0x140f56320 0x1412e3500 0x1412df260 0x141535ae0"
B=private-reference/ida-bench; P=<pesrecomp>
cp private-reference/pc/ida/PES2021.i64 $B/db/                       # IDA works on a copy
IDADIR=".../IDA Professional 9.5.app/Contents/MacOS" ~/Applications/ida-mcp/venv/bin/python \
  src/tools/ida_bench.py $B/db/PES2021.i64 $B/ida --simd 4 ${=VAS}   # zsh: ${=VAS} splits words
$P/.venv/bin/python src/tools/ghidra_bench.py $P private-reference/pc/ghidra-project $B/ghidra1 <VAs + SIMD picks>
cp -R private-reference/pc/ghidra-project $B/ghidra-copy
$P/.venv/bin/python src/tools/ghidra_bench.py $P $B/ghidra-copy $B/ghidra2 --reanalyse <same VAs>
$P/.venv/bin/python src/tools/ghidra_bench.py $P $B/ghidra-copy $B/ghidra3 \
  --proto "0x1413b7910=void Competition_SlotPick_CountryLeagueStandings(longlong a1, longlong a2, longlong a3, void *out, int mode)" 0x1413b80a0
python3 -I src/tools/decomp_compare.py $B/compare3.tsv ida=$B/ida g1=$B/ghidra1 g2=$B/ghidra2
rm -rf $B/db $B/ghidra-copy                                          # copies are not backed up
```

## 11. Decisions (user, 2026-12-06)

Accepted: option B now, thin D before ME. Approved Track B tooling, in order: commit this assessment and the
scripts; one corrected Ghidra import as a separate project (original kept; kept out of LFS until accepted), with
option effects isolated on function spans; register and verify ida-pro-mcp; reduced plugin trials
(PyClassInformer, symless, ApplyCalleeTypeEx, BinExport/BinDiff; Diaphora briefly against BinDiff; IDASQL and
IDAssist only if they install cleanly; hrtng deferred to S2); an `ida_query` adapter in the `ghidra_query` JSON
shape; docs and handoff. Deferred to S2: caching with full identity, the `decomp query --backend` wrapper, type
propagation, PS4 cross-binary work (before ME). Budget 2-3 days. Stop before replacing the canonical Ghidra
project or changing authoritative records from automated analysis.

## 12. Questions for the user (answered in section 11)

1. Approve running third-party IDA plugins (PyClassInformer, symless, ApplyCalleeTypeEx, BinExport) under idalib on
   a database copy, for step 4? This session's permission classifier blocked it.
2. Approve the Ghidra re-import (step 1)? It replaces the named project, adds a 1.1 GB LFS copy and may change
   function boundaries that FINDINGS cites (expected: only additions such as jump-table targets).

## 13. Corrected Ghidra project (2026-12-06)

`src/tools/ghidra_import_corrected.py` -> `private-reference/pc/ghidra-project-v2` (1.4 GB, kept out of the Gitea
LFS backup until accepted; the original project is untouched). Options are registered by the AutoAnalysisManager
first, written in a transaction and read back with the opposite default; any mismatch aborts (fail closed).

| Option | v2 | Why |
|---|---|---|
| Decompiler Switch Analysis | on | jump-table bodies (isolated effect below) |
| Function ID | on | MSVC runtime names (`__security_check_cookie` now named) |
| Apply Data Archives | on | Windows types |
| ASCII Strings | off in the main pass, then a one-time pass over `.rdata`/`.data` | the main-pass scan of `.impdata` ran a 6 GB heap out of memory |
| Create Address Tables | off | ran an 8 GB heap out of memory (`AddressTableAnalyzer.removeNonSearchableMemory`) |
| Decompiler Parameter ID | off | ~1.1 s per function on spans, about 60 h for the whole program; use on demand |
| Aggressive Instruction Finder, PDB x2 | off | protector data; no PDB |

Run: import 28 s, analysis 2,071 s (original 3,300 s), peak RSS 3.9 GB (8 GB heap), 196,799 functions (original
188,130), strings 83,716 -> 151,970 after the `.rdata`/`.data` pass (8 s). Db names applied with
`ghidra_apply_names.py <pesrecomp> private-reference/pc/ghidra-project-v2`: 1,442 functions, 241 labels, 192 sites,
90 relocated bodies created, 471 resized, 0 failures. Two failed attempts first (heap), recorded in the script.

**Differences from the original** (`src/tools/ghidra_project_compare.py`, full table
`private-reference/ida-bench/project_v1_v2.tsv`): 180,260 functions identical; 2,196 bodies changed (2,188 grew,
8 shrank; end address mostly unchanged, so the growth is jump-table code inside the same span), 71 of them cited in
FINDINGS or seeds (`cited_boundary_changes.tsv`); 8,154 new functions (6,196 of 16 bytes or less, 9 cited);
14 removed (none cited); `.impdata` entries counted only (5,452 both, 80 new, 195 old).

**Isolated option effects** (copy of the original, the three options set explicitly, the others off, 9 functions
including callee 0x1413B7910):

| Enabled alone | Body growth (55->247, 201->3,790, 992->2,524 ...) | 0x1413B80A0 unreachable warnings | cookie named |
|---|---|---|---|
| Switch Analysis | yes, all of it | 24 (unchanged) | no (cookie function not in the span) |
| Function ID | none | 24 | no (same reason); yes in the full v2 import |
| Parameter ID | none | **1** (fixed) | no |

**Consequences checked** (35 functions decompiled in v1 and v2, `compare_v1v2.tsv`; call edges of the 2,196 grown
functions, `callsites_v1.tsv` / `callsites_v2.tsv`):
- Pseudocode: the decompiler already followed jump tables in v1, so text changed mostly cosmetically (cookie call
  named, helper names); line counts within +-3 except Competition_Calendar_GetRoundDates 0x14157F810: v1 rendered
  each date case's tail-jumped helper inline (3,582 lines), v2 shows the calls (573 lines). IDA agrees with v2
  (case 0xA0 tail-jumps to the 155-byte function 0x141581BB0, its only caller). Same semantics; FINDINGS 544/2205
  unaffected.
- Body-based data was incomplete in v1: `ghidra_query`'s callees/xrefs_from missed calls in jump-table code
  (call edges 12,608 in v1 vs 27,227 in v2 for these functions; 23 edges only in v1). 7,741 call targets gain
  callers, 147 of them cited. Only three sit near a caller-uniqueness claim in FINDINGS; all three checked: the
  Finance_UserClubSetup claim (line 5323, caller at 0x140EFAAFA) names the same caller that v2 now records
  (0x140EFAA10 contains 0x140EFAAFA); the other two contexts refer to other functions. **No evidence conflict.**
- Still open in v2: the 0x1413B80A0 drop (needs Parameter ID on the callee or an explicit prototype) and float
  folding (unchanged: the B10b constants stay globals; one of them, 0x143508C38, is in writable `.data` with
  initial value 10.0, so not folding it is correct; IDA's output for that function does not reference it at all,
  so check an IDA float literal's section before relying on it).

**Recommendation:** make v2 the canonical Ghidra project (needs approval): rename the current project to
`private-reference/pc/ghidra-project-2026-11` (kept as the reference for existing citations), move v2 into
`private-reference/pc/ghidra-project`, remove the `.gitignore` exclusion. Cost: one 1.4 GB LFS upload. Until then
the tools still use the original by default; pass the v2 path explicitly to use it.

## 14. Plugin trials (2026-12-06)

| Plugin | Result |
|---|---|
| ida-pro-mcp 2.0.0 | registered (`claude mcp add --scope local ida-pro ... idalib-mcp --stdio --max-workers 1`), health check Connected; tools load in a new session. Use it on a working copy, never on `private-reference/pc/ida/PES2021.i64` |
| PyClassInformer | timed out at 30 min under idalib with no output (pure Python over ~11.9k RTTI records). Replaced by `src/tools/ida_rtti_scan.py` (seconds): IDA's autoanalysis had already parsed the RTTI (11,882 COLs, 11,161 type descriptors) but named only 1 vftable. Scan: 17,655 vftables, 9,167 classes, all COL signatures valid. All 10 seed vftable rows it covers agree with RTTI (7 confirmed; `PlayerSearch_Layer4Process8_Vtable` = RTTI `Layer4thProcess24`, consistent if our 8 counts within layer 4); one disagreement for review: 0x1427ED4C0 `ComAgentComponent_DayHookB_vtable` (probable) is RTTI `SyncData<ComAgentComponentDataImpl,...>`. The 24 `Layer1stProcess1..Layer4thProcess24` classes name the T7 processes. Candidates only; nothing written to seeds |
| symless | whole-program CLI mode did not finish in 45 min (no progress output under idalib). Note: its default `rebase_db: true` rebases the database to 0; must be off. Deferred (its README recommends the interactive mode for conflicts) |
| ApplyCalleeTypeEx | rejected after source review: a Qt dialog around IDA's own `ida_typeinf.apply_callee_tinfo` + `set_op_tinfo`, which scripts call directly |
| BinExport / BinDiff | deferred: latest release v12 (2024-04) is x86_64 and links IDA 8's `libida64.dylib`; IDA 9.5 here is arm64 `libida.dylib`; its Ghidra extension targets 11.0.3. Needs a source build against the 9.5 SDK (S2/PS4 work) |
| Diaphora 3.4 | kept (installed, pure Python, batch mode `DIAPHORA_AUTO`/`DIAPHORA_EXPORT_FILE`); a whole-program export is a multi-hour job for the S2/PS4 cross-binary work. Wins over BinExport today only because BinExport does not load |
| IDASQL 0.0.20 | deferred: the macOS arm64 CLI must be copied into the IDA app bundle (not a clean install); licence forbids using its source as AI input |
| IDAssist / IDAssistMCP | deferred: metadata lists IDA 9.1-9.4 only; GUI-first; overlaps ida-pro-mcp + this session |
| hrtng | deferred to S2 (C++ build against the SDK) |

## 15. `ida_query` adapter and access paths

`src/tools/ida_query.py <i64 copy> <out_dir> <va>...` writes the `ghidra_query` JSON shape (same keys; consumers
unchanged) plus `switches` (site, table, case count, targets) and `identity` (backend, IDA version, input SHA-256,
database path, `.impdata` span) for a future cache key. Tested on 0x14132E2A0 against Ghidra: callers 1/1,
callees 11/11, xrefs_from 76/76, disassembly 338/338, data types 1/1; xrefs_to 1 vs 4 (Ghidra also records
data refs from tables at 0x143BB64E8 and 0x1430DB180; IDA has no xref from those areas). Signature source is
reported (`database` or `hexrays`). Fail closed tested at 0x1440000A0 and at 0x143D14010 (non-eligible `.impdata`).

Access paths, cheapest first for this workflow: (1) `ida_query.py` / `ida_bench.py` batch runs through idalib
(one open per batch, JSON on disk, summaries into context); (2) the `ida-pro` MCP server for interactive
questions; (3) REA's IDA provider when REA's evidence records are wanted. All three use idalib underneath.

## 16. Benchmark timing (like for like)

| | IDA 9.5 | Ghidra 12.2 v1 | Ghidra v2 |
|---|---|---|---|
| Cold start (interpreter + engine + database open) | 5.9 s open (database, no re-analysis) | 3.8 s | 3.7 s |
| Decompile only, first call per function | 3.0 s / 15 functions (max 0.85 s) | 14.8 s / 35 (max 1.24 s) | 14.2 s / 35 (max 1.29 s) |
| Peak memory, batch of 35 | ~0.5 GB (idalib, earlier run) | 0.48 GB | 0.55 GB |

Ghidra's per-call time includes starting a decompiler process per call (`ghidra_query.decompile` builds a new
`DecompInterface` each time), which is how our tooling runs; a reused interface would be faster. Token counts are
estimates (characters / 4); no tokenizer for Claude is available offline and the account has no API key.

## 17. Final recommendations

1. Make v2 the canonical Ghidra project (approval needed, section 13).
2. IDA as the approved secondary backend: use `ida_query.py` when Ghidra warns "Removing unreachable block",
   when a prototype or indirect call is unclear, for SIMD/float code (check the section of any folded literal),
   for class/vftable questions (`ida_rtti_scan.py`), and when a second independent decompile settles a reading.
   Agreement is supporting evidence, not proof.
3. Parameter ID on demand: `ghidra_bench.py --enable "Decompiler Parameter ID"` over a function and its callees,
   or an explicit `--proto`, when a Ghidra decompile drops blocks.
4. Review item for the RTTI disagreement at 0x1427ED4C0 the next time ComAgentComponent is read.
5. S2 (before ME): `decomp query --backend` wrapper with the cache identity, types from `db/seeds/structs` into
   both databases, BinExport build or Diaphora export for PS4/cross-binary, hrtng, RTTI-derived class candidates
   reviewed into seeds.

## 18. Remaining tooling work and limits

- Not done: count_tokens measurement (no API key); hrtng, BinExport, IDASQL, IDAssist (deferred above); symless
  and PyClassInformer as plugins (timed out); PS4 eboot (S2).
- Option isolation used 9 functions; whole-program effects come from the v1/v2 comparison, not from isolation.
- The v1/v2 semantic check covered 35 functions plus the three caller-claim contexts; the cited-boundary list
  (71 functions) is the place to look first if a later reading disagrees with an older finding.

## 19. Fresh native IDA database (2026-12-06)

**Why.** The existing `private-reference/pc/ida/PES2021.i64` ("Gemini database") was described as built from a
Ghidra export. Its own metadata says otherwise: an IDA 9.5 native PE load (input SHA-256 matches), created
2026-10-29, 4 opens, 909 s of analysis, autoanalysis never finished (`auto_is_ok` false), no FLIRT, no Ghidra
names (`FUN_`/`LAB_`/`DAT_` absent). Gemini session `83672b10` (2026-12-05) only copied it, ran
`ida_apply_names.apply_all` and installed plugins. Inherited from us: db names and comments, plus 177 relocated-body
functions created with the classifier's `hi` as end. It also analysed protected space (1,202 functions in `.impdata`).
Kept unchanged as historical reference.

**Import.** `src/tools/ida_import_native.py` (idalib, clean `IDAUSR` holding only `ida.reg`, no user plugins,
no Lumina): exe loaded without autoanalysis; every segment from 0x143D14000 up deleted with its bytes except the
IAT segment (`.tls$` part 0x15B960000-0x15B961B70, read-only); each of the 1,584 eligible relocated bodies gets a
code segment holding exactly its bytes; then `ANALYSIS=0xDFFFFFF7`/`ANALYSIS2=0xF` (metapc defaults: code,
jump tables, EH (`DOEH`), RTTI (`DORTTI`), macros, string merging, data/strings, FLIRT and type libraries), the
`mssdk64_win10`/`ntapi64_win10` type libraries and the MSVC x64 signatures (vc64rtf, vc64_14(.v1), vc64ucrt(.v1),
vc64seh(.v1), vc64extra) planned explicitly, because IDA picks startup signatures from the entry point, which is
protector code. Fail-closed assertion after analysis: no code head at or above 0x143D14000 outside eligible bodies
(passed). Prototypes and calling conventions: Hex-Rays' own (`__fastcall` x64) plus the type libraries; no
Ghidra boundaries, names or prototypes imported. Names then applied with `ida_apply_names.py` (1,442 functions,
24 bodies, 241 labels, 192 sites; no body function had to be created: all eligible bodies were already functions).

| | Gemini IDA | native IDA | Ghidra v2 (corrected) |
|---|---|---|---|
| analysis time | 909 s (unfinished) | 330 s (load 31 + analysis 293) | 2,099 s (import 28 + analysis 2,071) |
| storage | 483 MB `.i64` | 2.2 GB `.i64` (as saved by idalib; packing not tried) | 1.4 GB project |
| functions | 118,334 | 194,152 | 196,799 (190,610 below `.impdata`) |
| `.pdata` primary starts covered (of 117,032) | 116,793 | 116,796 | 116,754 |
| functions without `.pdata` (leaf code) | 223 | 75,656 | 73,820 |
| FLIRT library functions | 0 | 15,152 | Function ID off |
| RTTI (`ida_rtti_scan`) | 9,167 classes, 17,655 vftables | 9,119 classes, 20,257 vftables | - |
| functions in protected space outside eligible bodies | 1,202 analysed | 0 (asserted) | fail closed by tooling |

**Boundaries, arbitrated by `.pdata`** (the compiler's unwind ranges, independent of both tools;
`private-reference/ida-bench/pdata_check.py`). Of 13,306 functions whose end differs between native IDA and
Ghidra v2, 12,813 have a `.pdata` record: native IDA matches it in 12,399, Ghidra v2 in 26, both (via chained
records) in 334, neither in 54. Ghidra v2 still ends many functions early (13,177 of the differences are IDA
larger). Native and Gemini agree on boundaries except 2,363 functions, where native matches `.pdata` in 2,323.
One-sided functions with no `.pdata` record (6,600 native-only, 4,764 Ghidra-only) are leaf code or errors and are
not arbitrated. Both tools make a few chained `.pdata` parts into functions (native 116, Ghidra 36).

**Representative benchmark** (`vas_v1v2.txt`, 35 functions + 5 SIMD picks; `decomp_compare.py`,
`private-reference/ida-bench/cmp3_native.tsv`; 34 functions decompiled by all three):

| | lines | tokens (chars/4) | goto | switch / case | "missing" callees |
|---|---|---|---|---|---|
| Gemini IDA | 17,593 | 130,866 | 471 | 41 / 1,295 | 43 in 23 functions |
| native IDA | 17,589 | 131,884 | 471 | 41 / 1,295 | 45 in 23 functions |
| Ghidra v2 | 16,255 | 140,225 | 325 | 37 / 823 | 34 in 15 functions |

Native and Gemini pseudocode is the same structure for these functions (token differences are names: FLIRT and
seeds). Every "missing callee" candidate that was not plainly a naming difference was checked in the instructions
(`verify_and_reach.py`): in 0x140F3AFD0, 0x1413AB230 and 0x14153D440 all of them are naming differences, not
lost code: IDA shows the 5-byte `.trace` stub, Ghidra the `.impdata` body behind it; IDA shows FLIRT names where
Ghidra shows addresses. IDA recovers more switch cases on this set (1,295 vs 823) at the cost of more `goto`.
Token savings are about 6 % with equal recovered calls; that is a readability result, not a correctness one.

**Regressions and limits of native IDA.**
- FLIRT names on short functions mislead: 72 % of the 15,152 library matches are 16 bytes or less, and identical
  code folding makes a game helper carry a runtime name (`_FPmsw`, `QuickBitSet::~QuickBitSet`,
  `GetGroup` = our `Object_GetU16At8`). 4 of 1,345 seeded functions were flagged library; our names override them.
  Treat any IDA library name as `guess`.
- `auto_is_ok` reads false after the save although a further `auto_wait` finds nothing (1.2 s, no new functions).
- RTTI: 59 classes only in the Gemini database, 11 only in native; not explained (not protected-space vftables).
- 2.2 GB on disk; within budget (39 GB free on 2026-12-06) but four times the Gemini file.

**Tools on the native database.** `ida_query.py` (now `--platform win|ps4`, refuses a database whose input SHA
is not that platform's binary, writes `<out>/<platform>/`, records VA, RVA, image base and binary SHA; fail closed
tested: entry point and an ineligible body refused, an eligible body decompiled), `ida_rtti_scan.py`,
`ida_apply_names.py` (now refuses to create a database: a default load analyses protected code) and the
`ida-pro` MCP server (`idb_open` with `run_auto_analysis: false`, then `decompile`: names and seed comments
present) all work. MCP caveat: `idb_open` defaults to `run_auto_analysis: true` and the server runs without an
isolated `IDAUSR` (user plugins load); always pass `run_auto_analysis: false` and open only `.i64` copies,
never the exe.

**Windows reachability of ineligible relocated bodies** (direct calls only, static; data references such as
vtables counted, not followed): 472 of the 594 ineligible stubs have direct callers (713 functions); 68 are
address-taken. The reverse call closure holds 12,717 functions, 94 of our 1,442 named ones (by prefix: ComAgent 10,
ML 10, Competition 10, PlayerEvent 7, MatchSim 4, Referee 4, BallPlayer 3, ...). 13 named functions call one
directly. S1b case: `ML_UserClub_DailyPointsRoll` calls `MLUser_Training_DefaultKindHelper` (stub 0x141534470,
body ineligible `mut:write_rsp0`), the known "kind assignment is not readable" gap (FINDINGS, B10b).

## 20. Native PS4 IDA database (2026-12-06)

**Loader.** SocraticBliss/ps4_module_loader, commit `657f9d380abfec9097bc4bddbc63551b3cd5e47b` (2026-02-14),
GPL-3.0, cloned to `~/Applications/third-party/ps4_module_loader` and installed only in an isolated `IDAUSR`
(`private-reference/ida-bench/idausr-ps4`: `ida.reg`, `loaders/ps4_module.py` + `aerolib.csv`,
`til/pc/ps4_errno_700.til`). Not copied into this repo. Reviewed before use: no network or subprocess calls; it
calls `import_module` in `libida.dylib` through ctypes (works on 9.5). Local patch, 3 changes
(`private-reference/ida-bench/ps4_loader_local.patch`): `PS4_LOADER_BASE=original` skips the base-address dialog
(keeps ELF vaddrs, image base 0, the same as the PS4 Ghidra project); `aerolib.csv` read from the loader's own
directory; `SCE_DYNLIBDATA` placed at file offset + 0x10000000 instead of + 0x1000000, because the original put it
at 0x59BA580, inside DATA's `.bss` (to 0x5C2ECA4): 2.5 MB of `.bss` became read-only dynlib bytes, under 101,310
code references to 35,189 globals, which Hex-Rays would have folded as constants. Found by the segment check
below, which now fails the import. Things the loader does not do: its `.eh_frame` code is commented out
(function starts come from byte-pattern prologue scans, "Pablo's scripts"), and it sets `ANALYSIS=0xDFFFFFDF`.

**Import.** `src/tools/ida_import_ps4.py`: loader with no autoanalysis, `ANALYSIS`/`ANALYSIS2` reset to the metapc
defaults used for Windows, every `.eh_frame_hdr` FDE start queued as a function (169,340 FDEs, parsed here, every
FDE's own pc_begin agrees with the table), FLIRT `elf64` and `glibc_amd64` planned (the only plausible signatures;
none exist for the PS4 SDK or clang's runtime). 1,193 s (load 367, analysis 822), 1.2 GB `.i64`,
`private-reference/ps4/ida-native/eboot.i64`. Input ELF digest `d71d00c1...` unchanged; the ELF is only read.

**Independent checks** (`private-reference/ps4-assess/ps4_dyn_check.py`, `ps4_post.py`; nothing taken from the loader):
- segments: CODE 0x0, SCE_RELRO 0x4800000, DATA 0x4A00000-0x5C2ECA4 match the program headers; every file-backed
  byte equals the ELF.
- relocations: all 230,264 `R_X86_64_RELATIVE` values in the database equal their addends.
- imports: 972 imported symbols, all resolved by an independent NID parse (`aerolib.csv`), all 972 present as IDA names.
- FLIRT: `elf64` 0, `glibc_amd64` 89 matches (90 library functions). PS4 libc is not glibc: treat as false
  positives until shown otherwise.

**Function discovery and boundaries, arbitrated by `.eh_frame`:**

| | IDA (PS4) | Ghidra (existing PS4 project, flawed options) |
|---|---|---|
| functions | 169,609 | 119,129 |
| FDE functions missing (of 169,340) | 797 | 51,135 (30 %) |
| end equals FDE end | 118,884 | 72,194 |
| end 2 bytes short: trailing `ud2` after a no-return call | 48,342 | 44,600 |
| other end differences | 1,317 | 1,411 |
| functions without an FDE | 1,066 | 924 |

The `ud2` case is benign (the trap after `call __stack_chk_fail` is unreachable). The Ghidra project's gap is the
import options (switch analysis and others off) plus no FDE seeding; a corrected Ghidra re-import was not run.

**Representative functions** (10, chosen from the ELF before either decompiler ran,
`private-reference/ps4-assess/bench_vas.txt`: the 3 earlier T7/B10b candidates, 4 functions of 1-4 KB containing
`jmp reg`, 3 with the highest packed-single density; `cmp_ps4.tsv`):
- call coverage: distinct direct call targets in the instructions vs targets shown in the pseudocode are equal
  for both decompilers on 9 of 10 functions; IDA shows one more on 0xFB79D0.
- SIMD (0x2EB33F0, 0x1E4210, 0x1DF7E10): IDA prints AVX intrinsics one to one with the instructions (for example
  32 `vmulps`, 24 `vaddps`, 32 permutes -> 32 `_mm256_mul_ps`, 24 `_mm256_add_ps`, 32 permutes); Ghidra expands
  every lane into scalar float statements (256 multiplies for the 32 `vmulps`). Tokens: IDA 947 vs Ghidra 7,842,
  1,884 vs 5,639, 2,570 vs 5,521. This is a material readability gain, checked against the instructions.
- ordinary code (7 functions): no consistent winner. Tokens IDA 21,518 vs Ghidra 22,458; switches equal except
  0x2DB6E80 (Ghidra 2, IDA 1; Ghidra 13 goto vs IDA 2); IDA has more goto on 0xEC4BD0 (10 vs 3) and 0x10B4730
  (15 vs 9). Ghidra's decompiler recovers switches even though the project's switch analyser was off.
- warnings: IDA's are guessed types and possibly undefined variables; Ghidra's are overlapping globals, no-return
  notes, one switch normalisation failure and one non-settling type propagation.
An initial comparison of 10 functions, not a ranking.

**Itanium RTTI** (independent parse of the dynamic tables): no `__cxxabiv1` typeinfo vtable is imported or
present, no `_ZTI` symbol is imported, no typeinfo name string exists (not even `St9type_info`/`St9exception`),
and neither `__cxa_throw` nor `__dynamic_cast` is imported. The build has no RTTI (and likely no C++ exceptions);
this is absence, not stripping (type-name strings are data and survive stripping) and not a different representation.

**Tooling.** `ida_query.py --platform ps4` works on the database and refuses the Windows platform for it (and
vice versa); records carry `{platform, va, rva}`, image base 0x0 and the ELF digest; output goes to
`<out>/ps4/`. db/ names are Windows addresses and are never applied to the PS4 database. Address bases differ
between loaders (Ghidra and this database use 0; the loader's dialog suggests 0x400000), so PS4 addresses are
always quoted with the database's image base and as RVAs.

**What it is good for now.** It closes the loader question: a native PS4 IDA database with verified segments,
relocations, imports and FDE-complete function discovery exists, so Diaphora on both sides is possible later. It
does not map anything to Windows. The concrete S1b candidate for a PS4 reading is
`MLUser_Training_DefaultKindHelper` (Windows body ineligible, section 19); finding its PS4 twin is a mapping
task and stays out of scope until approved. Any PS4 reading stays `guess` until a Windows reading or a capture
confirms it.

## 21. Promotion and safeguards (user approval 2026-12-06)

- Canonical IDA: `private-reference/pc/ida/PES2021.i64` = the fresh native database (sha256 `881ad672...`, input
  `58964c5a...`, the 1.01.00 exe); the Gemini database moved to `pc/ida-gemini-2026-12-05/` (sha256 `54c82259...`),
  kept as historical evidence. Canonical Ghidra: `pc/ghidra-project` = corrected v2 (input `58964c5a...`); the
  original moved to `pc/ghidra-project-v1-original/` (tracked, pure rename). PS4: `ps4/ida-native/eboot.i64`
  (sha256 `9b1082d3...`) is the preferred PS4 static source. Hashes: `private-reference/db_hashes_2026-12-06.txt`.
  Canonical databases are regenerable and excluded from LFS; historical copies are backed up.
- Tool defaults follow the paths (`ida_apply_names.py`, `ghidra_apply_names.py`, `ghidra_batch.py`, `rebuild_names.sh`).
- After promotion: canonical hash as recorded; `ida_query --platform win` answers ordinary code and an eligible
  body, and refuses the entry point, an ineligible body and `MLUser_Training_DefaultKindHelper`'s body 0x144AE1BB0.
- MCP: `ida-pro` (local scope) and REA's `~/Applications/ida-mcp/ida-mcp.json` start `src/tools/ida_mcp_guard.py`,
  a stdio proxy in front of `idalib-mcp`: isolated `IDAUSR` (`ida-bench/idausr-clean`), `idb_open` only for `.i64`
  files whose real path is in `private-reference/ida-bench/db/`, `run_auto_analysis` forced false and
  `force_headless`, `idb_save`/`patch`/`patch_asm` refused and hidden, `idb_close` without save. Negative tests
  (`private-reference/ida-bench/mcp_guard_test.py`, 11/11): exe, canonical `.i64`, PS4 ELF and a symlink out of the
  directory refused; save and patch refused; an open asking for autoanalysis and GUI mode gets neither; decompile
  works; an ineligible body has no code; the server process carries the isolated `IDAUSR`.
- Limitations kept, not investigated further: 59 RTTI classes only in the Gemini database and 11 only in the native
  one (section 19); IDA FLIRT names on folded helpers; the 2.2 GB unpacked `.i64`. Deferred unless a concrete need
  appears: packing the database, a corrected PS4 Ghidra import, Diaphora.
