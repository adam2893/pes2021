# Credits

- FootballLife-new-leagues (Matozanato), MIT licence, Copyright (c) 2026 Matozanato. Field layouts for the pesdb tables
  (Player bit fields, Team, Competition, CompetitionEntry record sizes and offsets) are taken from its
  `docs/research/player-record.md` and `tools/pesdb.py`; `src/tools/oracles/pesdb_oracle.py` imports that `pesdb.py` at run time.
  No code is copied; the C++ readers are written from the layouts.
- pes-gani (github.com/jhnzbdev/pes-gani), MIT licence, Copyright (c) 2026 pes-gani contributors. Layout of the body clip archives (.mtar, gani) in
  `src/engine/formats/anim/clip.cpp` and the seeds of the name keys in `src/engine/formats/strcode/`; written anew in C++.
- CityHash 1.0.3 (Google, Inc.), MIT licence, Copyright (c) 2011 Google, Inc. The hash in `src/engine/formats/strcode/strcode.cpp`.
- win-libm (Advanced Micro Devices, Inc., github.com/amd/win-libm), MIT licence, Copyright (c) 2002-2019 Advanced Micro Devices, Inc.
  `src/engine/math/crt_math.cpp` and its tables follow the algorithms and constants of this published source of the Windows maths library.
  The notice is in `src/engine/math/crt_math.h`. The power function is not in that source and is written from our own reading.
- pt-pc, MIT licence, Copyright (c) 2026 LoreanXavier. Table layout of the FMDL models in `src/engine/formats/fmdl/` after its format note (`docs/formats/fmdl.md`); written anew in C++, no code copied.
- dxbc-spirv (Philip Rebohle and contributors, github.com/doitsujin/dxbc-spirv), MIT licence. Downloaded by the build and linked (`cmake/shader_translation.cmake`); translates the
  original's shaders while the program runs.
- SPIRV-Cross (The Khronos Group and contributors, github.com/KhronosGroup/SPIRV-Cross), Apache licence 2.0. Downloaded by the build and linked on Apple systems only, for the same purpose.
