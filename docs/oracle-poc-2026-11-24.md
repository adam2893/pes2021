# Methodology proof of concept, phases 1 and 2 (2026-11-24/25)

Track C. Research tooling only: nothing here changes `src/engine`, `src/game`, the host or a C2 baseline. Tooling is described in
`src/tools/oracle/README.md`. Raw outputs are in `private-reference/oracle/`.

## What was built

| Part | Lines | Role |
|---|---|---|
| `src/tools/oracle/pesemu.py` | 420 | Generic runner. Exe image, captures, defined values with evidence, strict stop rules, import models, allocator replacement, ABI calls, footprint |
| `src/tools/oracle/state.py` | 60 | Captured states (EditData at its captured base, owner objects) and values read from static initialisers |
| `src/tools/oracle/prod_driver.cpp` (`oracle_prod`) | 169 | Production and research C++ on a dump-loaded state, through the production EditData adapter |
| `spec_club_strength.py` | 157 | `Team_ComputeStrength` (0x1413225D0) vs `club_strength`, adapter check, mutations |
| `spec_autoselect.py` | 97 | `Team_AutoSelectLineup` (0x1414FF0E0) under the generic runner, vs the old `emu_autoselect.py` |
| `spec_contract_remap.py` | 233 | K7 function level: remap loop 1 (0x14156B980) and `MLSetup_NormalizeLoanEnds` vs `research/k7`, mutations |
| `spec_contract_chain.py` | 88 | K7 chain level: the port on the setup's own inputs vs the probe 61 BuildSeason-entry capture |
| `research/k7/contract_remap.{h,cpp}` | 199 | Typed C++ port of the K7 remap loop 1 and the loan-end normalisation |
| `research/k7/record_io.{h,cpp}` | 83 | Raw record decode and encode for the port (research only) |

The only change outside these new files is in `CMakeLists.txt`: one `oracle_prod` tool target. No new dependency. Unicorn 2.1.4 was
already used by `src/tools/oracles/`.

## Cost

These are agent wall-clock times taken from file timestamps. Human review time is not included.

| Item | Time | Note |
|---|---|---|
| Infrastructure: runner, state loader, driver, first spec (club strength) | about 18 min (22:19 to the first equal run, 22:37) | One-off |
| AutoSelect spec on the generic runner | about 2 min of writing | Reuses the probe 56 snapshot and the old tool's knowledge |
| K7: locate the writer, read, port, first byte-identical run | about 10 min | Finding the writer took about 1 min with the existing scan and call-graph tools |
| Runner fixes found by K7 (owner+0x78 and +0x50 captures, `Date_Invalid`, `powf` standard cases, fast mode) | included above | Each stop named the missing value; none was guessed |

The marginal cost of one more function is dominated by reading and porting, not by the harness. Machine time is a separate cost. The
Python hooks are slow: a full-table K7 state takes 77 s, so the 300 + 40 mutation runs took 37 min and 52 min of CPU.

Caveat on cost: K7 was not a cold start. S1a had already read `MLSetup_NormalizeLoanEnds` (commit dae0680) and the plan named the
writer's area. Club strength and AutoSelect already had production or tool counterparts. A function with no prior reading will cost more.

## Fidelity

Each result falls into one of four buckets: equal, mismatch, invalid input (a mutation outside the valid domain), or unsupported
execution (a stopped run or a refused `powf`). MXCSR is 0x1F80 in every run. That is the Windows x64 ABI default, not a captured value.

### club_strength (production `club_strength` vs `Team_ComputeStrength`)

- Adapter: production EditData decode vs the game's own `Player_GetField` (0x1414C66C0) under emulation, fields 0..0x28 and 0x30,
  15,963 players: 0 mismatches.
- Captured state (probe 61): 555/555 clubs equal.
- Mutations (ability, position flags, field 0x30 at boundaries): 300/300 equal. 0 invalid, 0 unsupported.
- Footprint: 17 functions, 0 imports. 3 bytes of `.data` file-initial (the invalid-ref constant): an assumption, not a runtime capture.

### K7, function level (`research/k7` vs remap loop 1 and normalisation, same input, dependency answers from the game)

- Adapter: decode and encode round trip, 0 bytes differ. Age and field 0x30 come through the production `load_dev_players`, which
  the club strength adapter check covers.
- Captured state (probe 61), all 17,289 players: remap byte-identical, including the generator state after the loop. Normalisation
  with drop 0 and with drop 1 is byte-identical.
- Mutations, 2,000-player window: 300 states. Remap 301/301 equal; normalisation 602/602 equal.
- Mutations, full table: 40 states. Remap 41/41 equal; normalisation 82/82 equal.
- Mutations cover contract dates (random valid dates plus the rule boundaries around 2020-08-01 and the window dates, and
  `Date_Invalid`), contract states 0..5, ages at the rule boundaries (16, 23..25, 29, 30, 34, 35, 38), field 0x30 values 0..7, loans
  to real clubs, to `Team_InvalidHandle` or to the player's own team, loan ends, players without a club, setup setting values 0..3, the
  user ref, and the generator state.
- Invalid inputs: 0. Mutations are valid by construction, so this bucket does not test the validity filter.
- Unsupported execution: 0 stopped runs, 0 refused `powf` calls. `powf` was called with standard-case arguments only.
- Footprint (400-player run): 45 functions, 26 bytes of `.data` file-initial.
- The port was written once and matched on its first run. Nothing was tuned.

### K7, chain level (port on reconstructed inputs vs the probe 61 BuildSeason-entry capture, no emulation of the remap)

The remap's input state is not captured. The MLSetup_Run-entry dump is not that state: it holds 18,452 file records (17,289 at
BuildSeason), team0 is 0xFFFFFFFF throughout, no loan flag is set, and +0x160 holds a slotless club handle. The first version of the
chain spec restored loans from it and cleared all 145 loans. That was a defect in the reconstruction, not in the port. It was found
by inspecting the dump and fixed: only the contract (+0x138) is now restored.

| Category | Equal / total | Reading |
|---|---|---|
| Contract, kept years, not on loan | 7385/7441 | All 56 differences are file-loan players (+0x160 set in the file record). The port gives yyyy+1-01-31 and the game gives yyyy-08-31 with the same year count: a different calendar team at the remap. Probable cause: their loan state at the remap, which cannot be reconstructed from the captures |
| Contract, kept years, on loan at BuildSeason | 128/128 | |
| Contract, drawn years | 3899/9703, 7/17 on loan | The generator at the remap is not captured. Not counted |
| +0x168 | 17213/17289 | Not classified; probably the same calendar cause |
| Player 117642 | contract, loan end and flag equal | The loan end moved by normalisation, as in S1a commit dae0680 |
| Player 61470 | contract differs (port 2021-01-31, game 2020-08-31) | The same file-loan pattern as the 56 |

Chain-level equivalence was therefore not established from probe 61. Every difference was explained only as probable. Settling it
needed a capture at the remap entry; probe 64 (below) did that.

### K7, chain level on independent captures (probe 64, 2026-11-25)

Probe 64 dumped the game at five points of one new career (Chelsea, Club Team Lineup, vanilla data, default settings), on one thread:
remap entry (A), loop 1 exit (B), remap return (C), `MLSetup_NormalizeLoanEnds` entry (D) and return (E). Each point has the full
EditData and the generator. A also has the runtime block, the system data, the whole `.data` and `.bss`, MXCSR and the x87 control
word. Spec: `spec_contract_capture.py`; output `private-reference/oracle/k7_probe64.txt`.

| Check | Result |
|---|---|
| Port loop 1 on A vs the game's B | **Byte-identical over all of EditData; generator equal** |
| Emulated game loop 1 on A vs B | Byte-identical; generator equal. The dependency answers the port was given (wage, confederation, regulation, calendar, window dates) therefore led to the game's own output |
| Loop 2 (B vs C) | The game writes one entry per user-squad player (30 here) into each of two tables of the container at +0x1674D90: the squad meter (+0x1674D98, 40 entries of 0x18, filled from the last free slot down: slots 10 to 39) and the user-squad stats table (+0x1675158, 69 entries of 0x2C, first free slot up). The 2,003-byte range is these 60 entries; the earlier "84 entries" was a miscount (corrected 2026-11-25). The emulated full remap differs from C in 60 bytes, all at meter entry +0xA and +0xB: uninitialised padding of a stack-built entry (+8 value and +9, +0xC..+0x17 are written). Every ref and value byte, including the float `Player_TeamImportance` branch, equals the game. Loop 2 draws nothing (B and C generators equal) |
| C vs D | Identical |
| Port and emulated normalisation on D (drop flag `byte [r13+0x1B0]` = 0 at the call 0x141269B4D) vs E | Both identical. 98 loan ends move |
| `.data` read from the file image (26 bytes) vs runtime `.data` at A | 20 equal. 6 differ, all in the MSVC security cookie at 0x14350B340 (file value 0x00002B992DDFA232, the MSVC default, and its complement at +8). The remap only XORs the cookie into its frame and checks it in its epilogue, so the value does not reach any result |
| MXCSR and x87 control word at A and B | MXCSR 0x1FA0: control bits equal the assumed 0x1F80; bit 5 is the sticky precision-exception status flag. x87 control word 0x27F (default) |

The probe 61 residuals, rechecked against probe 64's real remap output by player id (kept years are generator-independent): all 7,569
kept-year contracts and every +0x168 equal probe 61's BuildSeason values. The 56 and 76 differences came from the reconstructed input
(loan state), not from the port. At remap entry 1,021 players are on loan (flag set, team0 the borrowing club, +0x160 the owner).
The drop-0 normalisation keeps them; by BuildSeason entry (probe 61) the loans that ended on 2020-06-30 are returned. The step is
`MLTransfer_LoanReturns_Run` (0x140F17730), the first pass of `MLSetup_TransferSteps_Run`, after BuildRankings; it returns every
record whose normalised +0x16C is before the season start +0x178946C (Stage 3, `docs/k7-stage3-2026-11-25.md`).

Status: remap loop 1 and the normalisation are **confirmed equal at chain level on one independent session**. Loop 2 is equal under
emulation; it is not ported.

### Team_AutoSelectLineup (generic runner vs the old tool)

- Probe 56 snapshot, 154 clubs (kinds 13 14 15 17 18 70 73). All 154 returned, and 0 runs stopped.
- The generic runner's output is identical to the old `src/tools/oracles/emu_autoselect.py --snapshot --reset` for 154/154 clubs.
  The generic runner therefore reproduces the old tool independently. The old tool is kept, not removed.
- 114/154 clubs have all 40 slots equal to the snapshot. The other 40 give the same output in both tools, so the runner is not
  the cause. Why they differ from the snapshot was not re-examined in this PoC.
- Footprint: 89 functions. Imports: `memset` 100 calls, `memmove` 37 calls; `qsort` runs through the `Lineup_BenchEntryLess` handler.
  0 bytes of `.data` file-initial. 8 bytes are read from a mapped snapshot region that the footprint does not label (`?`).
- Time: 377 s for the generic runner and 264 s for the old tool.

## Remaining limitations

- Function level only, for K7. The dependency answers come from the game under emulation, not from ports: confederation
  (0x1415111C0), league regulation (0x141510280), calendar type (0x1415762A0), wage (0x1415683B0), event date (0x141575680).
  Complete contract-remapping equivalence needs those ported too, or validated against the production equivalents where they exist.
- Loop 2 of the remap (user-squad importance list, float `Player_TeamImportance`) is not in scope.
- MXCSR is assumed. Probe 64 confirmed the control bits during the ML setup (0x1FA0 = 0x1F80 plus a sticky status flag).
  `powf` is modelled only for C17 F.10.4.4 fixed cases; any other argument stops the run.
- `.data` file-initial values are not runtime-captured for probe 61. Probe 64 checked the remap's 26 bytes: all equal except the
  security cookie, which cannot reach a result.
- Speed: 77 s per full-table K7 state. Wide mutation campaigns take hours. A C harness or a smaller footprint would be needed for the
  match engine.
- ARM64: this Mac is arm64, so `oracle_prod` and the ports were already built and run natively on ARM64 against the x86-64 oracle.
  Only one build configuration was used, so Debug vs Release floating-point reproducibility is not measured.
- Not measured in phases 1 and 2: float or SIMD-heavy functions (only one standard-case `powf` was reached), the match-engine survey, and a function with no prior
  reading.
- Production gaps observed by reading, if K7 is integrated: production `World` lacks the contract day, +0x168, the +0x140
  confederation bits and +0x144 bit 30. Production `renew_days_between` treats only year 0xFFFF as "none", while the game compares the
  whole `Date_Invalid` word. This differs only for invalid dates.

## Code quality

- The port is typed (`ContractRecord`, `RemapEnv`, `DateWord`), reuses `pes::ml::renew_days_between` and `Xorshift128`, has no raw
  addresses in logic, and documents each rule with the address it was read from. It contains no lifted or generated code.
- Its dependencies are passed in as `std::function` queries. That is fine for research. For production they should become the
  production `World` lookups.
- The runner never invents a value. Every stop in this PoC named a missing value, and each was resolved from a capture or a static
  initialiser, with the evidence recorded.

## Assessment

Compared with the existing process (read Ghidra C, port, then check against dumps and C2 metrics):

- Better: a ported function can be checked against the game's own code on any valid state, not only on the few states captured. Club
  strength and K7 were each checked on hundreds of mutated states at rule boundaries, which dumps cannot provide. The strict runner
  names every missing input instead of hiding it, and adapter errors are checked separately from the logic.
- Better: one generic runner now replaces the per-function oracle scripts. AutoSelect moved onto it without changing a result.
- Not better on its own: chain-level fidelity still depends on captures at the right point. K7's chain gap (the 56 file-loan players
  and the drawn values) cannot be settled without a probe at the remap entry.
- Cost: once the infrastructure existed (about 18 min), one more function cost about 10 min of reading and porting plus machine time.
  K7 had prior reading, so no cold-start function has been measured yet. The 10 min is a lower bound, not a benchmark.

Recommendation: adopt the method for ML functions that are pure or nearly pure functions of EditData plus generator state. Use
function-level emulation for logic, and probes for chain-level gaps. Before relying on it for float-heavy or match-engine code, run
the deferred checks: a float/SIMD function, a function with no prior reading, an ARM64 build, and a faster harness.
