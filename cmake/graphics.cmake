# The match in three dimensions: readers of the original models, the scene, and its renderer. Plan and criteria: docs/gfx/plan.md.
target_sources(pes_engine PRIVATE
  src/engine/formats/fmdl/fmdl.cpp
  src/engine/formats/fpk/fpk.cpp
  src/engine/formats/skl/skl.cpp)
pes_test(model_unit tests/engine/model_unit_test.cpp LIBS pes_engine)
pes_test(model_golden tests/engine/model_golden_test.cpp LIBS pes_engine DATA TIMEOUT 600)
pes_command_test(model_stadiums_golden DATA TIMEOUT 600 COMMAND model_golden_test stadiums)
