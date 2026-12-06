# IDA Pro / Hex-Rays versus Ghidra for PES 2021: assessment (2026-12-06)

Status: assessment only. No production code, database, baseline, roadmap or T7 state was changed. Track B tooling.
Raw results (derived material) live in `private-reference/ida-bench/`; this file holds counts and conclusions only.

## 1. Summary

- **Recommendation: B now (Ghidra primary, IDA selectively through idalib), moving to a thin D (one shared query
  interface over both backends) before ME.** Not C: Ghidra is not the weak link we assumed. Most of the defects
  attributed to "Ghidra" are defects of our 2026-11 import configuration, and they are fixable in a few hours.
- **Fix the Ghidra import first (highest value, lowest cost).** The stored program options show
  `Decompiler Switch Analysis = False` and `Function ID = False` (the import script's option writes failed with
  `NoTransactionException`), and the import deliberately disabled `Decompiler Parameter ID`. Benchmark evidence:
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
| Ghidra import options | Disabled: Decompiler Parameter ID, Aggressive Instruction Finder, PDB MSDIA. Not set (failed writes, stored False): Decompiler Switch Analysis, Function ID; also failed: ASCII Strings, Create Address Tables, Apply Data Archives, PDB Universal (state of those not re-checked) |
| IDA | 9.5 Professional + Hex-Rays (arm64 macOS), idalib venv `~/Applications/ida-mcp/venv`, `ida-pro-mcp` 2.0.0 headless config `~/Applications/ida-mcp/ida-mcp.json` (not registered in this Claude Code session) |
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
- **Protected code:** both backends must keep the fail-closed rule: only `db/relocated_ordinary.tsv` bodies above
  0x144000000 are analysed. `ida_apply_names.py` already creates functions only for eligible bodies.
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
