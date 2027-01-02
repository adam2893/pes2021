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

## Left open

Rows WIN-1 to WIN-5 in `docs/s1b-obligations.md`, section 11.
