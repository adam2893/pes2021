# The match in three dimensions: readers of the original models, the scene, and its renderer. Plan and criteria: docs/gfx/plan.md.
target_sources(pes_engine PRIVATE
  src/engine/formats/anim/part_clip.cpp
  src/engine/formats/fmdl/fmdl.cpp
  src/engine/formats/fox2/fox2.cpp
  src/engine/formats/fpk/fpk.cpp
  src/engine/formats/kit/kit.cpp
  src/engine/formats/shaders/shaders.cpp
  src/engine/formats/montage/montage.cpp
  src/engine/formats/skl/skl.cpp
  src/engine/scene/assets.cpp
  src/engine/scene/body_build.cpp
  src/engine/scene/faces.cpp
  src/engine/scene/gestures.cpp
  src/engine/scene/hands.cpp
  src/engine/scene/helper_bones.cpp
  src/engine/scene/letters.cpp
  src/engine/scene/marking.cpp
  src/engine/scene/built_face.cpp
  src/engine/scene/face_picture.cpp
  src/engine/scene/built_head.cpp
  src/engine/scene/painted_kit.cpp
  src/engine/scene/player.cpp
  src/engine/scene/scene.cpp
  src/engine/scene/stadium.cpp
  src/engine/scene/television_camera.cpp)
if(TARGET menu_drawing)   # with SDL3
  include(${CMAKE_CURRENT_LIST_DIR}/shader_translation.cmake)
  add_library(scene_drawing STATIC src/platform/sdl/material_ways.cpp src/platform/sdl/scene_renderer.cpp src/platform/sdl/shader_translation.cpp)
  target_link_libraries(scene_drawing PUBLIC menu_drawing PRIVATE shader_translators)
  target_link_libraries(menu_drawing PUBLIC scene_drawing)   # its window draws what stands behind a page; each needs the other
  target_sources(pes_host PRIVATE src/platform/match_demonstration.cpp src/platform/match_scene.cpp src/platform/sdl/match_picture.cpp src/platform/sdl/scene_view.cpp)
  target_link_libraries(pes_host PRIVATE scene_drawing)
  pes_test(shader_translation tests/platform/shader_translation_test.cpp LIBS scene_drawing DATA ARGS 0 6 TIMEOUT 300)
  foreach(part 1 2 3 4 5)
    pes_command_test(shader_translation_${part} DATA TIMEOUT 300 COMMAND shader_translation_test ${part} 6)
  endforeach()
  pes_test(shader_replay tests/platform/shader_replay_test.cpp LIBS scene_drawing DATA TIMEOUT 120)
  pes_test(scene_renderer tests/platform/scene_renderer_test.cpp LIBS scene_drawing)
endif()
pes_test(model_unit tests/engine/model_unit_test.cpp LIBS pes_engine)
pes_test(model_golden tests/engine/model_golden_test.cpp LIBS pes_engine DATA TIMEOUT 600)
pes_command_test(model_stadiums_golden DATA TIMEOUT 600 COMMAND model_golden_test stadiums)
pes_test(helper_bones_golden tests/engine/helper_bones_golden_test.cpp LIBS pes_engine DATA TIMEOUT 60)
pes_test(player_joints_golden tests/engine/player_joints_golden_test.cpp LIBS pes_engine DATA TIMEOUT 60)
pes_test(gestures_unit tests/engine/gestures_unit_test.cpp LIBS pes_engine)
pes_test(gestures_golden tests/engine/gestures_golden_test.cpp LIBS pes_engine DATA TIMEOUT 60)
pes_test(kit_unit tests/engine/kit_unit_test.cpp LIBS pes_engine)
pes_test(montage_unit tests/engine/montage_unit_test.cpp LIBS pes_engine)
pes_command_test(montage_golden DATA TIMEOUT 120 COMMAND $<TARGET_FILE:montage_unit_test> files)
pes_test(built_face_unit tests/engine/built_face_unit_test.cpp LIBS pes_engine)
pes_command_test(built_face_golden DATA TIMEOUT 120 COMMAND $<TARGET_FILE:built_face_unit_test> files)
pes_test(face_picture tests/engine/face_picture_test.cpp LIBS pes_engine)
pes_command_test(face_picture_golden DATA TIMEOUT 300 COMMAND $<TARGET_FILE:face_picture_test> files)
pes_test(built_head_unit tests/engine/built_head_unit_test.cpp LIBS pes_engine)
pes_command_test(built_head_golden DATA TIMEOUT 120 COMMAND $<TARGET_FILE:built_head_unit_test> files)
pes_test(kit_golden tests/engine/kit_golden_test.cpp LIBS pes_engine DATA TIMEOUT 120)
pes_test(fox2_unit tests/engine/fox2_unit_test.cpp LIBS pes_engine)
pes_test(shaders_unit tests/engine/shaders_unit_test.cpp LIBS pes_engine)
pes_test(shaders_golden tests/engine/shaders_golden_test.cpp LIBS pes_engine DATA TIMEOUT 120)
pes_test(stadium_golden tests/engine/stadium_golden_test.cpp LIBS pes_engine DATA TIMEOUT 300)
pes_test(scene_unit tests/engine/scene_unit_test.cpp LIBS pes_engine)
pes_test(television_camera_unit tests/engine/television_camera_unit_test.cpp LIBS pes_engine)
pes_test(scene_golden tests/platform/scene_golden_test.cpp DATA TIMEOUT 600)
pes_test(match_scene_golden tests/platform/match_scene_golden_test.cpp src/platform/match_scene.cpp src/platform/match_cli.cpp src/platform/practice.cpp DATA TIMEOUT 600)

# Measures for two systems (src/tools/windows/README.md); built only by name.
add_executable(match_states EXCLUDE_FROM_ALL tests/platform/match_states.cpp src/platform/match_cli.cpp src/platform/practice.cpp)
target_link_libraries(match_states PRIVATE pes_platform)
add_executable(library_maths EXCLUDE_FROM_ALL src/tools/windows/library_maths.cpp)
target_link_libraries(library_maths PRIVATE pes_platform)
if(TARGET scene_drawing)
  add_executable(match_demonstration_test tests/platform/match_demonstration_golden_test.cpp src/platform/match_demonstration.cpp src/platform/match_scene.cpp src/platform/practice.cpp)
  target_link_libraries(match_demonstration_test PRIVATE menu_program menu_drawing)
  pes_command_test(match_demonstration_golden DATA TIMEOUT 300 COMMAND $<TARGET_FILE:match_demonstration_test> match_demonstration_files)
  add_executable(local_match_shown_test tests/platform/local_match_shown_test.cpp src/platform/match_demonstration.cpp src/platform/match_scene.cpp src/platform/practice.cpp)
  target_link_libraries(local_match_shown_test PRIVATE menu_program menu_drawing)
  pes_command_test(local_match_shown DATA TIMEOUT 300 COMMAND $<TARGET_FILE:local_match_shown_test> local_match_shown_files)
  add_executable(match_speed EXCLUDE_FROM_ALL src/tools/windows/match_speed.cpp src/platform/match_scene.cpp src/platform/match_cli.cpp src/platform/practice.cpp)
  target_link_libraries(match_speed PRIVATE scene_drawing menu_drawing pes_platform)
endif()
