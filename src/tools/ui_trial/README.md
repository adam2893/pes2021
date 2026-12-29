# The comparison of bgfx and SDL3 GPU: what it ran on and how to run it again

Programs behind `docs/ui-renderer-comparison.md`. They are not part of the game or of the normal build. SDL3 GPU was chosen on 29 December 2026; these stay so that the choice can be
looked at again. The build scripts and everything made from game files are private (`private-reference/ui2/`), as are copies of the sources marked "kept".

## Exact versions

| What | Version | From | SHA-256 of the download | Kept |
|---|---|---|---|---|
| SDL, Mac | 3.4.22 (Homebrew `sdl3`) | libsdl-org/SDL, `release-3.4.22`, `SDL3-3.4.22.tar.gz` | `60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427` | no |
| SDL, Windows | 3.4.22 | same release, `SDL3-devel-3.4.22-mingw.tar.gz` | `ae41d22d9ce52214e9d691415caaa1205d9e3eedd0a903a87b0202dba73975c0` | `deps/`, unpacked form |
| bgfx, Mac | interface 178, revision 9699 (`991098b5e9bd56d09c09c8d97ed144b098557d86`) | bkaradzic/bgfx.cmake, `v1.178.9699-627`, `bgfx.cmake.binary.macos.…tar.gz` | `e43e782cb9ec047194207a3f139668880e3530057e7d06ad3c653ea20551f995` | `bgfx-dl/` |
| bgfx, Windows, built from source | the same | same release, `bgfx.cmake.v1.178.9699-627.tar.gz` | `63bbf40b6ad155ea190bb56a4e871e90723fd47c2fb523be64dacbf9fea88aa3` | `deps/`, unpacked and packed again: `ea9f819c9b3db96297842770b866020e9ef65f7df7dcea74cd89327e330eb3fd` |
| Compiler for Windows | llvm-mingw 20261215, ucrt, macos-universal | mstorsjo/llvm-mingw, `20261215` | `b4351e7d29b9b0a706802a29e9006b0c617e06608d8d781d521d463c783bf46c` | no (125 MB, public) |
| dxbc-spirv (compiled shaders to Vulkan's form) | `2ecf5bc` | doitsujin/dxbc-spirv | `231c78fbc34644410f35c5454b43e8884aa543d92b8d3dcab6a9779ead3098c8` | `tr-dl/dx.tgz` |
| SPIRV-Cross (Vulkan's form to Metal's language) | `41c2648` | KhronosGroup/SPIRV-Cross | `895ceba3ff576d846d2176ca026310f7052bc9271d2d90f7ef70f665f277492b` | `tr-dl/sc.tgz` |
| SPIRV-Headers | `ce4f29c` | KhronosGroup/SPIRV-Headers | `ca30c0b4ac5e806e9f305b0d2768eba8a8151d666e39e92c4315e41815ef6344` | `tr-dl/sh.tgz` |

Machines: MacBook Air M1, macOS 15.4 (Darwin 24.4.0), Apple clang; Windows with an Intel Arc B580, whose own `d3dcompiler_47.dll` compiles the HLSL.

## Build

- **The game's library first:** `cmake -S . -B build-opt -DCMAKE_BUILD_TYPE=RelWithDebInfo && cmake --build build-opt -j2`.
- **Shader tools, Mac:** unpack the three archives (SPIRV-Headers into `dx/submodules/spirv_headers`). dxbc-spirv: every `.cpp` of `dxbc ir spirv sm3 util` and `tools/dxbc_compiler.cpp`
  with `clang++ -std=c++17 -O1 -DDXBC_SPV_ENABLE_SM5 -DDXBC_SPV_ENABLE_SPIRV -Idx -Idx/submodules/spirv_headers/include`. SPIRV-Cross: `spirv_cross spirv_cfg spirv_cross_parsed_ir
  spirv_parser spirv_glsl spirv_msl spirv_hlsl spirv_reflect spirv_cross_util spirv_cpp main` with `clang++ -std=c++17 -O1`.
- **Shaders:** `dxbc_compiler --no-colors --spv out.spv in.dxbc`, then `spirv-cross out.spv --msl --msl-version 20300 --output out.metal` (`ui2/translate.py`).
- **Menu trials** (`sdl_trial`, `bgfx_trial`): `ui2/build_mac.sh`, `ui2/build_win.sh`. The Windows build expects `build-ui2/llvm`, `build-ui2/sdl/SDL3-3.4.22` and
  `build-ui2/bgfxsrc/bgfx.cmake`, unpacked from the table.
- **Scene** (`scene_sdl`, `scene_bgfx`): `ui2/scene/build_mac.sh`, `build_win.sh`; shaders `sc_mac.sh`, `hlsl.sh`, `chain.py`; textures by `textures_export`.
- **Shader runs** (`shaders_d3d11`, `vertex_d3d11`, `shaders_sdl`, `shaders_bgfx`): `ui2/ext/`; the head of each source says how it is called.

## Run

`ui_screen main --list main.pul` writes a menu's list; `sdl_trial main.pul`, `bgfx_trial main.pul` draw and compare it. Scene: `ui2/scene/run_mac.sh`, `go_win.sh <pictures> "<rounds>"`;
`pics.py` compares pictures, `kinds.py` sorts the shaders' differences. Large outputs were deleted, all can be made again from the game's files.
