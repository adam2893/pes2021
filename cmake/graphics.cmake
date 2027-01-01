# The match in three dimensions: readers of the original models, the scene, and its renderer. Plan and criteria: docs/gfx/plan.md.
target_sources(pes_engine PRIVATE
  src/engine/formats/fmdl/fmdl.cpp
  src/engine/formats/fox2/fox2.cpp
  src/engine/formats/fpk/fpk.cpp
  src/engine/formats/kit/kit.cpp
  src/engine/formats/skl/skl.cpp
  src/engine/scene/assets.cpp
  src/engine/scene/letters.cpp
  src/engine/scene/marking.cpp
  src/engine/scene/player.cpp
  src/engine/scene/scene.cpp
  src/engine/scene/stadium.cpp)
if(TARGET menu_drawing)   # with SDL3
  add_library(scene_drawing STATIC src/platform/sdl/scene_renderer.cpp)
  target_link_libraries(scene_drawing PUBLIC menu_drawing)
  target_sources(pes_host PRIVATE src/platform/match_scene.cpp src/platform/sdl/match_picture.cpp src/platform/sdl/scene_view.cpp)
  target_link_libraries(pes_host PRIVATE scene_drawing)
  pes_test(scene_renderer tests/platform/scene_renderer_test.cpp LIBS scene_drawing)
endif()
pes_test(model_unit tests/engine/model_unit_test.cpp LIBS pes_engine)
pes_test(model_golden tests/engine/model_golden_test.cpp LIBS pes_engine DATA TIMEOUT 600)
pes_command_test(model_stadiums_golden DATA TIMEOUT 600 COMMAND model_golden_test stadiums)
pes_test(kit_unit tests/engine/kit_unit_test.cpp LIBS pes_engine)
pes_test(kit_golden tests/engine/kit_golden_test.cpp LIBS pes_engine DATA TIMEOUT 120)
pes_test(fox2_unit tests/engine/fox2_unit_test.cpp LIBS pes_engine)
pes_test(stadium_golden tests/engine/stadium_golden_test.cpp LIBS pes_engine DATA TIMEOUT 300)
pes_test(scene_unit tests/engine/scene_unit_test.cpp LIBS pes_engine)
pes_test(scene_golden tests/platform/scene_golden_test.cpp DATA TIMEOUT 600)
pes_test(match_scene_golden tests/platform/match_scene_golden_test.cpp src/platform/match_scene.cpp src/platform/match_cli.cpp src/platform/practice.cpp DATA TIMEOUT 600)
