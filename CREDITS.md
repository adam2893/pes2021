# Credits

- FootballLife-new-leagues (Matozanato), MIT licence, Copyright (c) 2026 Matozanato. Field layouts for the pesdb tables
  (Player bit fields, Team, Competition, CompetitionEntry record sizes and offsets) are taken from its
  `docs/research/player-record.md` and `tools/pesdb.py`; `src/tools/oracles/pesdb_oracle.py` imports that `pesdb.py` at run time.
  No code is copied; the C++ readers are written from the layouts.
- win-libm (Advanced Micro Devices, Inc., github.com/amd/win-libm), MIT licence, Copyright (c) 2002-2019 Advanced Micro Devices, Inc.
  `src/game/math/crt_math.cpp` and its tables follow the algorithms and constants of this published source of the Windows maths library.
  The notice is in `src/game/math/crt_math.h`. The power function is not in that source and is written from our own reading.
