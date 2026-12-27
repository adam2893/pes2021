pes_test(foul_severity tests/game/foul_severity_test.cpp ARGS ${CMAKE_SOURCE_DIR}/tests/behaviour/referee/p1_thresholds_2026-11-03.tsv)
pes_command_test(foul_severity_ml2 COMMAND foul_severity_test ${CMAKE_SOURCE_DIR}/tests/behaviour/referee/p1_thresholds_2026-11-03b.tsv)
# The game's memory image as a reusable laboratory (skips with 77 without the exe, an image, the library image or the venv).
pes_command_test(match_image DATA TIMEOUT 300 COMMAND sh -c "${VENV_PYTHON}" ${CMAKE_SOURCE_DIR}/tests/tools/match_image_test.py)
pes_command_test(match_frames DATA TIMEOUT 600 COMMAND sh -c "${VENV_PYTHON}" ${CMAKE_SOURCE_DIR}/tests/tools/match_frames_test.py)
pes_command_test(me_tools SKIPS COMMAND sh -c "\"$@\" -I \"$0/kick_experiment.py\" selftest && \"$@\" -I \"$0/match_report.py\" selftest" ${CMAKE_SOURCE_DIR}/src/tools/me ${PYTHON})
pes_command_test(me_record SKIPS TIMEOUT 300 COMMAND ${PYTHON} -I ${CMAKE_SOURCE_DIR}/tests/tools/me_record_test.py)
pes_test(match_sim tests/game/match_sim_test.cpp)
pes_test(match_day tests/game/match_day_test.cpp DATA)
# The ball between two contacts: made-up constants, and the original functions' recorded results (skips without PES_PRIVATE).
pes_test(ball_motion tests/game/ball_motion_test.cpp)
pes_test(match_state tests/game/match_state_test.cpp)
pes_test(player_body tests/game/player_body_test.cpp)
pes_test(player_command tests/game/player_command_test.cpp)
# The steered player of the test view: snapshot, other moves, put back, the same bits.
pes_test(practice tests/platform/practice_test.cpp src/platform/match_cli.cpp src/platform/practice.cpp DATA)
pes_test(match_view tests/platform/match_view_test.cpp src/platform/match_view.cpp src/platform/practice.cpp)
# The animation data against the original's own readers, and a changed table in a later archive.
pes_test(motion_data tests/game/motion_data_test.cpp DATA)
pes_test(ball_motion_replay tests/game/ball_motion_replay_test.cpp DATA)
pes_command_test(crt_math TIMEOUT 300 COMMAND crt_check verify ${CMAKE_SOURCE_DIR}/tests/game/crt_math.txt)
pes_command_test(ball_capture DATA COMMAND ball_capture_check)
pes_test(match_port tests/game/match_port_test.cpp LIBS match_port DATA)
pes_command_test(ball_follow DATA COMMAND ${PYTHON} ${CMAKE_SOURCE_DIR}/src/tools/me/ball_follow.py $<TARGET_FILE:match_port>)
pes_test(ball_collision tests/game/ball_collision_test.cpp DATA)
# What a career takes from a match: wrong reports, the text of a report in a session's log, the injury draw; then in a built career.
pes_test(match_report tests/game/match_report_test.cpp)
pes_test(played_match tests/game/played_match_test.cpp DATA)
pes_test(match_day_career tests/game/match_day_career_test.cpp DATA)
