# Build and test

A fresh copy of the repository builds and runs its tests without the game, without a screen and without sound.

## Needed

- CMake 3.24 or later, a C++20 compiler, zlib; Python 3.10 or later for some tests, which are skipped without it. Checked with Apple clang on macOS; Linux and Windows builds have not been tried.
- Optional: SDL3 (the window of `pes_host`; without it, or with `-DPES_WINDOW=OFF`, everything that runs in a terminal is built), libedit (history and Tab
  in the career program), PowerShell (`pwsh`, one test of the input replayer).

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build -j2
ctest --test-dir build -j2
```

The window was tried with SDL 3.4.22. It draws with Metal on macOS and with Vulkan elsewhere. Its shader has one source, `src/platform/sdl/shaders/`; `build.py` there makes the
form that is compiled in, and is needed only when the source changes.

`pes_host --data <Data folder> --menu` shows the original's main menu (arrow keys or controller; Enter confirms, Escape goes back). `--language <folder>` chooses the texts, `--frames <n>`
closes it after so many pictures and prints the times, `--snapshot <file.bmp>` keeps the last one.

## Tests with the game

Two variables say where the game and the recordings are. Without them the tests that need them are reported as **Skipped**, never as passed; a test that can
check a part without them does so first, and fails if that part fails.

| Variable | Folder |
|---|---|
| `PES_DATA` | `Data` of the installed game; the program file is looked for beside it |
| `PES_PRIVATE` | the recordings (`private-reference/`), not part of the repository |

`ctest -L <label>` chooses: `unit` checks something without game files, `game` checks nothing without them, `audit` are the long careers, `naming` the names
of the addresses cited in FINDINGS. `naming` needs the name database, which `src/tools/rebuild_names.sh` builds from the seeds and the game's program file.

## Where to add something

| What | File |
|---|---|
| a source of the engine, the game, the platform | `cmake/engine.cmake`, `cmake/game.cmake`, `cmake/platform.cmake` |
| a mode of the program | `cmake/host.cmake` |
| a research tool | `cmake/tools.cmake` |
| a test | one line in `cmake/tests_<area>.cmake`; the words are explained in `cmake/pes_test.cmake` |

The libraries: `pes_engine` (formats, archives) and `pes_game` (the rules) know no platform; `pes_platform` reads an installed game and keeps files; `audit`
carries whole careers on for the tests.

The research tools find the game and the recordings from their own place, also in a worktree (`src/tools/paths.py`, `src/tools/paths.sh`); `PES_MAIN`,
`PES_PRIVATE` and `PES_EXE` override.
