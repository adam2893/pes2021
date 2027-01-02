# Emulation oracle (research tooling)

Runs single functions of the pinned PES2021.exe under Unicorn on captured game state, and compares them with our C++ on the same state.
Nothing here is linked by `src/engine`, `src/game` or the host. Outputs and captures stay in `private-reference/` (never committed).
Results and measurements: `docs/oracle-poc-2026-11-24.md`.

Build the driver with `cmake -S . -B build -DPES_RESEARCH_TOOLS=ON && cmake --build build -j2 --target oracle_prod`. It is off by
default, so ordinary builds and ctest never compile `research/`. Run a spec with `python3 -I src/tools/oracle/<spec>.py <exe> build/oracle_prod`.

Use it for functions whose inputs are EditData, owner objects and the generator: pure or nearly pure logic. It is not a replacement
for VM captures. Chain-level questions (what state a function actually saw in the game) need a capture at that point.

| File | Role |
|---|---|
| `pesemu.py` | The runner: exe image, captures, defined values with their evidence, import models, allocator replacement, ABI calls, footprint |
| `state.py` | Captured states (EditData at its captured base, owner objects) and values known from reading static initialisers |
| `prod_driver.cpp` (`oracle_prod`) | Production and research C++ on a dump-loaded state, through the production EditData adapter |
| `spec_club_strength.py` | `Team_ComputeStrength` vs `club_strength` (+ adapter check through the game's `Player_GetField`), mutations |
| `spec_autoselect.py` | `Team_AutoSelectLineup` on the probe 56 snapshot; `--old` compares with `src/tools/oracles/emu_autoselect.py` |
| `spec_contract_remap.py` | K7 function level: remap loop 1 and `MLSetup_NormalizeLoanEnds` vs `research/k7`, mutations |
| `spec_contract_capture.py` | K7 chain level on probe 64's own captures (remap entry, loop 1 exit, return, normalisation entry and return) |
| `spec_date_days.py` | `Date_DaysBetween` vs production `ml::days_between` on synthetic date pairs (valid, Date_Invalid, other year-0xFFFF words, out-of-range months and days) |
| `oracle_prod deps` / `typed` | K7 stage 3: the remap's dependency answers vs typed World queries (`research/k7/remap_queries`), and the port run on those queries alone |
| `spec_team_importance.py` | K7b: `Player_TeamImportance` and `Player_AgeCurveClass` vs production `ml::team_importance` / `age_curve_class` (`oracle_prod importance`), every squad player of every club on probe 64 A |
| `oracle_prod seed` | Recovers the generator's seed word at the contract remap from a dump taken after the setup (all 2^32 words against the drawn contract years); research only, production takes the seed as a parameter |
| `oracle_prod fieldscan` | Player.bin bit fields equal to, or determining, a player-record field (used for +0x14C and +0x150) |
| `spec_contract_chain.py` | K7 chain level: the port on the setup's own inputs vs the probe 61 BuildSeason-entry capture |
| `spec_ml_settings.py` | The ML General Settings (stops, first window, negotiation 0..4) in `Calendar_TransferWindowStatus`, `ComAgent_DailyWorkGate`, `UserClub_RenewalScore` and the two accept bases vs `settings_port.cpp` on EditData dumps; about 25 s per dump; build line in the header of `settings_port.cpp` |
| `spec_club_ranking.py` | The club ranking's rebuild and what it reads (complete flags, tables, place codes, user points) vs production (`oracle_prod ranking`) on EditData captures; probe 77 states 1, 2, 5, 6 |
| `spec_condition_boost.py` | `ML_UserClub_ConditionBoost` vs production `boost_user_club` (`oracle_prod boost`): levels, bit 23 and generator state |
| `spec_national_knockouts.py` | Who goes through to regs 35, 42, 43 and 45, their bracket order and match days vs production (`oracle_prod nations`) on random group tables |
| `spec_msvc_sort.py` | `Sort_RankingEntries` vs production `std_sort` (`oracle_prod sort`), including inputs that reach the heap sort |
| `spec_popularity.py` | The popularity awards of a day (`ML_FameAwards_OnEvent`, all event types) vs production `popularity_awards_day` (`oracle_prod popularity`) on EditData captures with the runtime block (probe 77), as captured and with every player at 1,000 |
| `spec_helper_bones.py` | The rules of the helper bones of a player on the real `body.skl`, random poses vs `scene::HelperBones` (`helper_bones_golden`) |
| `spec_player_joints.py` | Build of a body, places of the joints and lifting of the soles vs `scene::figure_of` and `scene::Rig::stand` (`player_joints_golden`) |

## Rules the runner enforces

- Memory comes from the exe file, from captures, or from `define(..., evidence)`. Reading anything else stops the run. This covers
  uncaptured `.bss`, undefined bytes of a synthetic object, and unmapped memory. No default is invented.
- Imports are stubs. `memset`, `memcpy`, `memmove`, `memcmp` and `ceilf` are carried out. `powf` is carried out only where C17 F.10.4.4 fixes the
  result (an exponent of ±0, or a base of 1); other arguments are refused and counted. Any other import stops the run unless a spec
  supplies a justified handler (for example `qsort` with one comparator whose order is total).
- Relocated `.impdata` code: the section is mapped without execute permission. Only the ordinary relocated bodies listed in
  `db/relocated_ordinary.tsv` are executable (user decision 2026-11-28). `src/tools/classify_relocated.py` writes that list; it bounds each
  body by recursive descent and excludes protector-mutated code. The list is opened only when the exe SHA-256 equals the pinned value
  and the list's header, and every body's bytes match its sha256; otherwise nothing in `.impdata` runs. Each block run there must start
  on an instruction start of one listed body and stay inside its decoded instructions. A body is re-hashed the first time it is entered
  in each call. A write into a listed body stops the run. Every refusal stops the run with its reason. `Footprint.relocated` lists the
  bodies entered, and `Emu.relocated_note` says what was opened. Protector material is never executed (CLAUDE.md hard rule).
- `call(..., timeout_us=N)` adds a wall-clock limit (Unicorn's timeout, in microseconds). The default 0 means no limit, as before.
- Test: `ctest -R pesemu_relocated` (`tests/tools/pesemu_relocated_test.py`).
- MXCSR is Unicorn's 0x1F80. That is the Windows x64 ABI default, not a captured value, and every result states it.
- `.data` read from the file image (initial values, no runtime capture over them) is counted in the footprint as an assumption.
- `footprint=False` (fast mode) keeps the same stop rules. It does this with hooks on the unknown ranges only.

## Adding a function

Write a spec. It should map the capture (`state.py`), define each value the run stops on together with its evidence, call the function,
and compare it with the production or research C++ through `oracle_prod`. Validate the adapter separately: either through the game's
own accessors under emulation, or with a decode/encode round trip.
