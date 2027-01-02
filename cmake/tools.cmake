# Research tools: they read the game's memory images and captures. Nothing of the program links them.
add_executable(ui_screen src/tools/ui_screen.cpp)
target_link_libraries(ui_screen PRIVATE menu_program)

# Our layer pass against a probe 71 capture; transfers and rating drift of the game's dumps (aggregates, printed as TSV).
foreach(t agents_diff transfer_metrics rating_drift)
  add_executable(${t} src/tools/${t}.cpp)
  target_link_libraries(${t} PRIVATE pes_platform)
endforeach()

# The match engine: checks against recordings, and its ports behind the original's memory layout as a library for the emulator
# (src/tools/me/port_check.py) and for a test.
foreach(t crt_check ball_capture_check body_check)
  add_executable(${t} src/tools/me/${t}.cpp)
  target_link_libraries(${t} PRIVATE pes_platform)
endforeach()
add_library(match_port SHARED src/tools/me/match_port.cpp src/tools/me/get_ball_port.cpp src/tools/me/wait_port.cpp src/tools/me/bend_port.cpp src/tools/me/hands_port.cpp src/tools/me/holder_port.cpp src/tools/me/marking_port.cpp src/tools/me/move_port.cpp src/tools/me/shape_port.cpp src/tools/me/view_port.cpp src/tools/me/walk_port.cpp)
target_link_libraries(match_port PRIVATE pes_platform)

# Research oracle driver (src/tools/oracle): production functions on dump-loaded state, for the emulation oracle's comparisons.
option(PES_RESEARCH_TOOLS "Build research-only tools (oracle_prod, research/)" OFF)
if(PES_RESEARCH_TOOLS)
  add_executable(oracle_prod src/tools/oracle/prod_driver.cpp research/k7/contract_remap.cpp research/k7/record_io.cpp research/k7/remap_queries.cpp)
  target_include_directories(oracle_prod PRIVATE research/k7)
  target_link_libraries(oracle_prod PRIVATE pes_platform)
endif()
