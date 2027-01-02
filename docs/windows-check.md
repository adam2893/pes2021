# Early check of our own program on Windows (2 January 2027)

A bounded early test, not the acceptance of Windows. Our own program, built natively for Windows x86-64, ran on the project's Windows machine: menus, Master League, saving and loading, demonstration A (one player) and demonstration B (eleven against eleven). Nothing of the original program was started.

**Result: everything that was tried runs. One fault has to be settled before the match engine can be called equal on both systems (WIN-1): it is understood, and a trial removed it.**

## What was built and where

- Branch `windows-check`: graphics `f15764a7`, match engine `44d9831f`, interface `69600327` (save version 52). Not for master.
- Windows 10 (19045), Ryzen 5 3600 with 6 threads, 8 GB, Intel Arc B580; SDL 3.4.22 with Vulkan; clang 23.1.8 with libc++ and the Universal C Runtime (llvm-mingw); CMake 4.5.2, Ninja. Line editing off.
- The other side of every comparison: the same sources on the owner's MacBook Air (M1, Metal).

## Results

| Subject | Result |
|---|---|
| Compiling | 19 files used functions of the standard library without naming the header; Apple's library had brought it along. Saving used POSIX calls and has a Windows version now. Nothing else |
| Career, 60 days by commands (`new 101`, all messages answered) | every line and all 60 fingerprints equal to the Mac's |
| Saves | a file from the Mac loaded on Windows and the other way round: the days after it are equal, fingerprint by fingerprint. Files of the same career differ only in the time of saving and its checksum |
| Ending the program while it saves | 60 times, 58 of them in the middle of a write: the file was whole every time (new test `file_storage_windows_test`) |
| Folder names with Russian, French and Japanese letters | saved and loaded |
| Match engine, nine recordings of matches | **other end states than on the Mac**, WIN-1. With the trial change all nine are equal bit for bit |
| Loading the original's files, translating its shaders (Vulkan takes SPIR-V), textures, clips, fingers, stadiums st002 and st016 by night | as on the Mac; `scene_golden`, `match_scene_golden`, `model_golden`, `gestures_golden` and `scene_renderer` pass |
| The same picture on both systems | plain match view equal in every point; models and stadiums differ on average by less than 1 of 255, and by more than 40 in at most 0.04 % of the points, all at edges. The menu was compared by eye only, since the Mac draws it at twice the size |
| Menus in a window | first start, home page, Master League, loading the career, club menu by keyboard; drawn at the rate of the screen; our own work for a picture 0.7 to 2.6 ms |
| Tests of menus and career | `menu_career`, `menu_match_day`, `menu_local_match`, `menu_movements`, `career_start`, `practice` pass |
| Demonstration A | 60 pictures a second |
| Demonstration B, 2560 x 1440 | 60 a second without a slow part; without waiting for the screen 84. Card 6.4 ms, giving the orders 3.5 ms, scene 0.8 ms, match 1.3 ms. First picture after 1.5 s the first time, 0.7 s later; reading the models 2.5 s |
| Changing the window | smaller, taller, full size and back. Found: beside the match picture old contents of the memory showed, because the bars were never cleared. Repaired; the fault was ours, the Mac hid it |
| Memory of the program | menus 250 MB, with a career 370 MB, demonstration A 370 MB, demonstration B about 1,000 MB (at most 1,590 MB while it loads) |
| Crashes | none |

Not run: `shader_translation`, `helper_bones_golden` and `player_joints_golden` skipped themselves, since their data are not on that machine. The full set of tests was not run on Windows.

## WIN-1: why the matches differ

The ports of the Windows mathematics in `src/game/math/crt_math.h` exist so that every system calculates as the original does. Six files of the match's way still call the system's own `sin`, `cos`, `acos` and `atan2`. Over 4 million inputs for each, Apple's functions differ from the ports in 1 to 6 of 100 cases, those of this Windows build in none (`cos`: in 2 cases). `fmod`, `hypot`, `pow` and `log` in double precision are equal on both. The first difference is one unit in the last place; over a match it grows to other actions.

Trial, not committed: the ports in `player_body`, `body_push`, `body_parts` (match) and `limb`, `bends`, `clip` (engine, animation). All nine recordings then end equal on both systems. The change alters the end states that the tests expect, so it belongs to the match engine's session, which has the patch.

**Settled on 2 January 2027.** The match engine's session put the ports in for good (`89c06f52`; they are the original's own functions, so its behaviour decides, not only equality). Afterwards all nine recordings were run on both systems and the fingerprint of every frame compared (`src/tools/windows/matches.bat`, `states_diff.py`; joint state `29e809c7`): 80,461 frames, no difference.

## Other sources

Asked for by the project owner on 2 January 2027: sine and cosine need not be the only operations that depend on the system. The sources were searched, 1,218 files without `src/platform/sdl`; nothing of this was measured anew. "Seen" means that a comparison showed a difference.

| Operation | Where | Judgement |
|---|---|---|
| `sin`, `cos`, `acos`, `atan2` of the library | `player_body`, `body_push`, `body_parts`; `clip`, `limb`, `bends` | **seen**, WIN-1 |
| `hypot` of the library | `limb.cpp:57`, `bends.cpp:36`; both reach the match | equal in 4 million inputs, not guaranteed. The original has no such call there: what it calculates has to be read, not replaced by a port |
| `exp`, `log`, `pow` in double precision | match: `pitch_math.h:59`, `match_random.cpp:21`; career: `development.cpp:132`, `club_money.cpp:25`, `random_selection.cpp:52` | `pow` and `log` equal in 4 million inputs after rounding to single precision; `exp` not compared. The 60 days of the career did not reach the year's change of the players, which uses `exp` |
| `fmod`, `remainder`, `sqrt`, `floor`, `round` | many | exact by definition |
| Fused multiply and add | whole program | switched off for clang and GCC (`-ffp-contract=off`), held by `fp_policy`, which passed on both systems. Microsoft's compiler never tried (WIN-3) |
| Rounding, very small numbers | whole program | usual rounding, nothing set to zero, as in the original (F1-5 in `docs/me/f1-math-criteria.md`); nothing in the program changes that state |
| Level of optimisation | Mac `-O2`, Windows `-O3` in the check | no fast mathematics anywhere, so the level may not change a result; the nine recordings agree with it |
| A library function of a constant | `angle.cpp:18` and others | the compiler may calculate it with the library of the machine that builds. Goes away with the ports |
| `fmin`, `fmax` | 252 places in the match | with 0 and -0 the result is free and differs between processors; rule 3 of F1-6 asks for `a < b ? a : b`. Not seen |
| Number out of range, or no number, to an integer | more than 1,000 conversions in the match, most of them of small whole numbers | Intel gives 0x80000000, Apple Silicon the nearest limit; rule 2 of F1-6. Not seen |
| `std::sort` with equal entries | `match_day`, `player_frame`, `player_frame_kick`, career | both builds use the same library (libc++), so they agree. Another library sorts equal entries differently, and the original's is Microsoft's |
| Order of `unordered_map` | `ml_squads.cpp:41` | as above: same library, same order |
| Size of `long` | career and match | 4 bytes on Windows, used for positions in lists only |
| Order of files in a folder | `vfs.cpp`, `mods.cpp`, `file_storage.cpp` | free in every system, but all three sort by name afterwards: no difference |

Who settles them: WIN-6 in `docs/s1b-obligations.md`. The comparison of every frame (`src/tools/windows/README.md`) finds those that matter in the recordings; it proves nothing for matches that are not in them.

## Left open

Rows WIN-1 to WIN-7 in `docs/s1b-obligations.md`, section 11. The project owner accepted this check on 2 January 2027 as a preliminary one, not as the acceptance of Windows.
