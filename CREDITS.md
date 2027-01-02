# Credits

- FootballLife-new-leagues (Matozanato), MIT licence, Copyright (c) 2026 Matozanato. Field layouts for the pesdb tables
  (Player bit fields, Team, Competition, CompetitionEntry record sizes and offsets) are taken from its
  `docs/research/player-record.md` and `tools/pesdb.py`; `src/tools/oracles/pesdb_oracle.py` imports that `pesdb.py` at run time.
  No code is copied; the C++ readers are written from the layouts.
- pes-gani (github.com/jhnzbdev/pes-gani), MIT licence, Copyright (c) 2026 pes-gani contributors. Layout of the body clip archives (.mtar, gani) in
  `src/engine/formats/anim/clip.cpp` and the seeds of the name keys in `src/engine/formats/strcode/`; written anew in C++.
- CityHash 1.0.3 (Google, Inc.), MIT licence, Copyright (c) 2011 Google, Inc. The hash in `src/engine/formats/strcode/strcode.cpp`.
- win-libm (Advanced Micro Devices, Inc., github.com/amd/win-libm), MIT licence, Copyright (c) 2002-2019 Advanced Micro Devices, Inc.
  `src/game/math/crt_math.cpp` and its tables follow the algorithms and constants of this published source of the Windows maths library.
  The notice is in `src/game/math/crt_math.h`. The power function is not in that source and is written from our own reading.
- pes21-ml-editor (felipemikeias), MIT or Apache-2.0 licence, whose description of the save container goes back to the public-domain pesXdecrypter.
  `src/engine/formats/editfile/edit_file.cpp` (function open) and `src/tools/save_crypt.py` are written from that description; no code is copied.
