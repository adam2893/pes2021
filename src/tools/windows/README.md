# Checks of our own program on Windows

The early check of 2 January 2027 (`docs/windows-check.md`) as scripts that can be run again. They start only our own program. Everything on the Windows machine lies in `C:\games\pes_native` (tools, sources, build, results); `src/tools/vm.sh` reaches it. Ask the other sessions before using its desktop.

| Step | Command | Equal or right when |
|---|---|---|
| Send | `send.sh <folder with recordings>` | |
| Prepare once | `config.bat` | needs llvm-mingw, CMake, Ninja, SDL3 in `tools`, zlib and dxbc-spirv in `deps` |
| Build | `build.bat pes_host match_states library_maths match_speed file_storage_windows_test ...` | no line with `error:` |
| Matches, every frame | `matches.bat` there, `match_states <Data> <recordings by name>` here, then `states_diff.py` on both outputs | `EQUAL` |
| Library against the ports | `library_maths` on both | shows which functions of a library differ; information, no verdict |
| Career and saves | `career.bat`; the same scripts here with `pes_host --career --script` | outputs equal line by line, fingerprints too |
| Ended while it saves | `tests.bat file_storage_windows` | 60 whole files of 60 |
| Names of folders outside ASCII | `name.ps1` | code 0, the career goes on |
| Tests | `tests.bat fp_policy scene_golden match_scene_golden model_golden gestures_golden scene_renderer practice` | each 0 (77: data missing, count it as skipped) |
| Pictures | `pics.bat`, then `picdiff.py` | on average below 1 of 255; above 40 in at most 0.04 % of the points |
| Speed | `speed.bat` | see below |
| Window by keys | `desk.sh <commands> <name> <folder>` (task `pes_native_desk`) | look at the pictures |

Measured on 2 January 2027 with Ryzen 5 3600 and Arc B580, 2560 x 1440, demonstration B: 60 pictures a second without a slow part, 84 when free; card 6.4 ms, orders 3.5 ms, scene 0.8 ms, match 1.3 ms; about 1,000 MB, at most 1,590 MB while it loads. Other machines need their own numbers; compare only with the same one.
