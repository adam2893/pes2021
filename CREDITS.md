# Credits

- FootballLife-new-leagues (Matozanato), MIT licence, Copyright (c) 2026 Matozanato. Field layouts for the pesdb tables
  (Player bit fields, Team, Competition, CompetitionEntry record sizes and offsets) are taken from its
  `docs/research/player-record.md` and `tools/pesdb.py`; `src/tools/oracles/pesdb_oracle.py` imports that `pesdb.py` at run time.
  No code is copied; the C++ readers are written from the layouts.
