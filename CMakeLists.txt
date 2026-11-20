cmake_minimum_required(VERSION 3.24)
project(pes_host LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Portable game logic: no SDL, no platform headers; builds headless.
add_library(pes_game STATIC src/game/referee/foul_severity.cpp src/game/competition/season_select.cpp src/game/competition/fixtures.cpp src/game/competition/league_order.cpp src/game/competition/group_draw.cpp src/game/team/rating.cpp src/game/team/condition.cpp src/game/team/condition_boost.cpp src/game/team/weekly_roll.cpp src/game/team/dev_sample.cpp src/game/team/development.cpp src/game/team/regen.cpp src/game/team/youth_intake.cpp src/game/team/ml_squads.cpp src/game/competition/club_ranking.cpp src/game/competition/filing.cpp src/game/competition/knockout_draw.cpp src/game/competition/worldcup_draw.cpp src/game/competition/reg106_pick.cpp src/game/competition/continental_draw.cpp src/game/competition/match_sim.cpp src/game/match/match_day.cpp src/game/competition/standings.cpp src/game/ml/ml_day.cpp src/game/ml/user_finance.cpp src/game/ml/world_calendar.cpp src/game/ml/season_switch.cpp src/game/ml/winter_switch.cpp src/game/ml/player_moves.cpp src/game/ml/competition_rules.cpp src/game/ml/day_competitions.cpp src/game/ml/player_event.cpp src/game/ml/continental_next.cpp src/game/ml/season_build.cpp src/game/ml/finance.cpp src/game/ml/renewal.cpp src/game/ml/season_run.cpp src/game/transfer/transfer_model.cpp src/game/transfer/club_money.cpp src/game/ml/transfer_metrics.cpp src/game/ml/rating_metrics.cpp src/game/ml/initial_budgets.cpp src/game/ml/career_values.cpp src/game/ml/career_budgets.cpp src/game/ml/world_diff.cpp src/game/ml/career_players.cpp src/game/ml/career_teams.cpp)
target_include_directories(pes_game PUBLIC src/game src/engine)
enable_testing()

# Portable engine: file formats. No SDL, no platform headers.
add_library(pes_engine STATIC
  src/engine/formats/cpk/cpk.cpp
  src/engine/formats/cpk/crilayla.cpp
  src/engine/formats/cpk/utf_table.cpp
  src/engine/formats/ftex/ftex.cpp
  src/engine/formats/pesdb/pesdb.cpp
  src/engine/vfs/vfs.cpp)
target_include_directories(pes_engine PUBLIC src/engine)
find_package(ZLIB REQUIRED)  # system libz (macOS and iOS SDKs ship it); nothing is downloaded
target_link_libraries(pes_engine PUBLIC ZLIB::ZLIB)
add_executable(cpk_unit_test tests/engine/cpk_unit_test.cpp)
target_link_libraries(cpk_unit_test PRIVATE pes_engine)
add_test(NAME cpk_unit COMMAND cpk_unit_test)
add_executable(cpk_golden_test tests/engine/cpk_golden_test.cpp)
target_link_libraries(cpk_golden_test PRIVATE pes_engine)
add_test(NAME cpk_golden COMMAND cpk_golden_test ${CMAKE_SOURCE_DIR}/tests/golden/cpk)
set_tests_properties(cpk_golden PROPERTIES SKIP_RETURN_CODE 77)
add_executable(ftex_unit_test tests/engine/ftex_unit_test.cpp)
target_link_libraries(ftex_unit_test PRIVATE pes_engine)
add_test(NAME ftex_unit COMMAND ftex_unit_test)
add_executable(ftex_golden_test tests/engine/ftex_golden_test.cpp)
target_link_libraries(ftex_golden_test PRIVATE pes_engine)
add_test(NAME ftex_golden COMMAND ftex_golden_test ${CMAKE_SOURCE_DIR}/tests/golden/ftex)
set_tests_properties(ftex_golden PROPERTIES SKIP_RETURN_CODE 77)
add_executable(vfs_unit_test tests/engine/vfs_unit_test.cpp)
target_include_directories(vfs_unit_test PRIVATE tests/engine)
target_link_libraries(vfs_unit_test PRIVATE pes_engine)
add_test(NAME vfs_unit COMMAND vfs_unit_test)
add_executable(pesdb_unit_test tests/engine/pesdb_unit_test.cpp)
target_link_libraries(pesdb_unit_test PRIVATE pes_engine)
add_test(NAME pesdb_unit COMMAND pesdb_unit_test)
add_executable(pesdb_golden_test tests/engine/pesdb_golden_test.cpp)
target_include_directories(pesdb_golden_test PRIVATE tests/engine)
target_link_libraries(pesdb_golden_test PRIVATE pes_engine)
add_test(NAME pesdb_golden COMMAND pesdb_golden_test ${CMAKE_SOURCE_DIR}/tests/golden/pesdb)
set_tests_properties(pesdb_golden PROPERTIES SKIP_RETURN_CODE 77)
add_executable(foul_severity_test tests/game/foul_severity_test.cpp)
target_link_libraries(foul_severity_test PRIVATE pes_game)
add_test(NAME foul_severity COMMAND foul_severity_test ${CMAKE_SOURCE_DIR}/tests/behaviour/referee/p1_thresholds_2026-11-03.tsv)
add_test(NAME foul_severity_ml2 COMMAND foul_severity_test ${CMAKE_SOURCE_DIR}/tests/behaviour/referee/p1_thresholds_2026-11-03b.tsv)
add_executable(season_select_test tests/game/season_select_test.cpp)
target_link_libraries(season_select_test PRIVATE pes_game pes_engine)
target_compile_definitions(season_select_test PRIVATE SOURCE_DIR="${CMAKE_SOURCE_DIR}")
add_test(NAME season_select COMMAND season_select_test)
add_executable(fixtures_test tests/game/fixtures_test.cpp)
target_link_libraries(fixtures_test PRIVATE pes_game pes_engine)
target_compile_definitions(fixtures_test PRIVATE SOURCE_DIR="${CMAKE_SOURCE_DIR}")
add_test(NAME fixtures COMMAND fixtures_test ${CMAKE_SOURCE_DIR}/tests/behaviour/competition/fixtures_2026-11-03.txt)
# Every address cited in FINDINGS.md has a name or a skip reason (skips with 77 when the db is not built).
add_test(NAME names_cover_findings COMMAND python3 -I ${CMAKE_SOURCE_DIR}/src/tools/check_names.py ${CMAKE_SOURCE_DIR})
set_tests_properties(names_cover_findings PROPERTIES SKIP_RETURN_CODE 77)

if(CMAKE_SYSTEM_NAME STREQUAL "iOS")
  # No system SDL3 for iOS: build the same release brew ships on macOS, statically.
  include(FetchContent)
  set(SDL_SHARED OFF CACHE BOOL "" FORCE)
  set(SDL_STATIC ON CACHE BOOL "" FORCE)
  set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(SDL3 GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
                            GIT_TAG release-3.4.18 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(SDL3)
else()
  find_package(SDL3 REQUIRED CONFIG)
endif()

add_executable(pes_host MACOSX_BUNDLE src/platform/sdl/main.cpp src/platform/season_cli.cpp src/platform/group_cli.cpp src/platform/ml_cli.cpp src/platform/pc/exe_tables.cpp src/platform/pc/editdata.cpp src/platform/pc/team_keys.cpp)
target_include_directories(pes_host PRIVATE src/platform)
target_link_libraries(pes_host PRIVATE SDL3::SDL3 pes_engine pes_game)
if(CMAKE_SYSTEM_NAME STREQUAL "iOS")
  set_target_properties(pes_host PROPERTIES
    MACOSX_BUNDLE_GUI_IDENTIFIER "local.pes.host"
    MACOSX_BUNDLE_BUNDLE_NAME "pes host"
    MACOSX_BUNDLE_BUNDLE_VERSION "0.1"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "0.1"
    XCODE_ATTRIBUTE_TARGETED_DEVICE_FAMILY "1,2")
else()
  set_target_properties(pes_host PROPERTIES MACOSX_BUNDLE OFF)
endif()
add_executable(league_order_test tests/game/league_order_test.cpp)
target_link_libraries(league_order_test PRIVATE pes_game pes_engine)
target_compile_definitions(league_order_test PRIVATE SOURCE_DIR="${CMAKE_SOURCE_DIR}")
add_test(NAME league_order COMMAND league_order_test)

# Headless season-build draw chain through pes_host (skips without PES_DATA).
add_test(NAME season_host COMMAND sh -c "[ -n \"$PES_DATA\" ] || exit 77; exec \"$0\" --data \"$PES_DATA\" --season ${CMAKE_SOURCE_DIR}/tests/behaviour/competition/season_run19_2026-11-05.txt" $<TARGET_FILE:pes_host>)
set_tests_properties(season_host PROPERTIES SKIP_RETURN_CODE 77)

add_executable(team_rating_test tests/game/team_rating_test.cpp src/platform/pc/exe_tables.cpp src/platform/pc/team_keys.cpp)
target_include_directories(team_rating_test PRIVATE src/platform)
target_link_libraries(team_rating_test PRIVATE pes_game pes_engine)
target_compile_definitions(team_rating_test PRIVATE SOURCE_DIR="${CMAKE_SOURCE_DIR}")
add_test(NAME team_rating COMMAND team_rating_test)

add_executable(ml_squads_test tests/game/ml_squads_test.cpp)
target_link_libraries(ml_squads_test PRIVATE pes_game)
add_test(NAME ml_squads COMMAND ml_squads_test)

add_executable(group_draw_test tests/game/group_draw_test.cpp)
target_link_libraries(group_draw_test PRIVATE pes_game)
target_compile_definitions(group_draw_test PRIVATE SOURCE_DIR="${CMAKE_SOURCE_DIR}")
add_test(NAME group_draw COMMAND group_draw_test)

add_executable(club_ranking_test tests/game/club_ranking_test.cpp src/platform/pc/exe_tables.cpp src/platform/pc/team_keys.cpp)
target_include_directories(club_ranking_test PRIVATE src/platform)
target_link_libraries(club_ranking_test PRIVATE pes_game pes_engine)
target_compile_definitions(club_ranking_test PRIVATE SOURCE_DIR="${CMAKE_SOURCE_DIR}")
add_test(NAME club_ranking COMMAND club_ranking_test)

# Headless ML days through pes_host and the season driver: 80 day steps from probe 38 dump 1 (16 March 2021) cross 1 July with one switch
# and build and keep going (skips without PES_DATA / PES_PRIVATE or the dump).
add_test(NAME ml_days_host COMMAND sh -c "[ -n \"$PES_DATA\" ] && [ -n \"$PES_PRIVATE\" ] && [ -f \"$PES_PRIVATE/probe38/edit38_1.bin\" ] || exit 77; \"$0\" --data \"$PES_DATA\" --ml-days \"$PES_PRIVATE/probe38/edit38_1.bin\" 80 > ml_days_host.txt || exit 1; grep -q 'season switch 2021-07-01' ml_days_host.txt && grep -q '1 July window day: deals' ml_days_host.txt && grep -q 'ml-days: 80 day steps, 1 season switches' ml_days_host.txt" $<TARGET_FILE:pes_host>)
set_tests_properties(ml_days_host PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 1200)
# Headless continental group draw through pes_host (skips without PES_DATA).
add_test(NAME groups_host COMMAND sh -c "[ -n \"$PES_DATA\" ] || exit 77; exec \"$0\" --data \"$PES_DATA\" --groups ${CMAKE_SOURCE_DIR}/tests/behaviour/competition/contdraw_run27_2026-11-05.txt " $<TARGET_FILE:pes_host>)
set_tests_properties(groups_host PROPERTIES SKIP_RETURN_CODE 77)

add_executable(knockout_draw_test tests/game/knockout_draw_test.cpp)
target_link_libraries(knockout_draw_test PRIVATE pes_game)
target_compile_definitions(knockout_draw_test PRIVATE SOURCE_DIR="${CMAKE_SOURCE_DIR}")
add_test(NAME knockout_draw COMMAND knockout_draw_test)
add_executable(worldcup_draw_test tests/game/worldcup_draw_test.cpp)
target_link_libraries(worldcup_draw_test PRIVATE pes_game)
add_test(NAME worldcup_draw COMMAND worldcup_draw_test)

# Headless continental knockout pairing through pes_host (skips without PES_DATA).
add_test(NAME knockouts_host COMMAND sh -c "[ -n \"$PES_DATA\" ] || exit 77; \"$0\" --data \"$PES_DATA\" --knockouts ${CMAKE_SOURCE_DIR}/tests/behaviour/competition/knockout_run24_2026-11-05.txt && exec \"$0\" --data \"$PES_DATA\" --knockouts ${CMAKE_SOURCE_DIR}/tests/behaviour/competition/knockout_run28_2026-11-06.txt" $<TARGET_FILE:pes_host>)
set_tests_properties(knockouts_host PROPERTIES SKIP_RETURN_CODE 77)

# Headless Libertadores and AFC draws through pes_host (skips without PES_DATA).
add_test(NAME continental_host COMMAND sh -c "[ -n \"$PES_DATA\" ] || exit 77; exec \"$0\" --data \"$PES_DATA\" --continental ${CMAKE_SOURCE_DIR}/tests/behaviour/competition/libafc_run24_2026-11-06.txt " $<TARGET_FILE:pes_host>)
set_tests_properties(continental_host PROPERTIES SKIP_RETURN_CODE 77)

add_executable(match_sim_test tests/game/match_sim_test.cpp src/platform/pc/exe_tables.cpp src/platform/pc/team_keys.cpp)
target_include_directories(match_sim_test PRIVATE src/platform)
target_link_libraries(match_sim_test PRIVATE pes_game pes_engine)
target_compile_definitions(match_sim_test PRIVATE SOURCE_DIR="${CMAKE_SOURCE_DIR}")
add_test(NAME match_sim COMMAND match_sim_test)

add_executable(filing_test tests/game/filing_test.cpp)
target_link_libraries(filing_test PRIVATE pes_game)
add_test(NAME filing COMMAND filing_test)

add_executable(match_day_test tests/game/match_day_test.cpp src/platform/pc/exe_tables.cpp src/platform/pc/editdata.cpp)
target_include_directories(match_day_test PRIVATE src/platform)
target_link_libraries(match_day_test PRIVATE pes_game pes_engine)
add_test(NAME match_day COMMAND match_day_test)
set_tests_properties(match_day PROPERTIES SKIP_RETURN_CODE 77)

add_executable(condition_test tests/game/condition_test.cpp)
target_link_libraries(condition_test PRIVATE pes_game pes_engine)
target_compile_definitions(condition_test PRIVATE SOURCE_DIR="${CMAKE_SOURCE_DIR}")
add_test(NAME condition COMMAND condition_test)

add_executable(transfer_model_test tests/game/transfer_model_test.cpp)
target_link_libraries(transfer_model_test PRIVATE pes_game pes_engine)
add_test(NAME transfer_model COMMAND transfer_model_test ${CMAKE_SOURCE_DIR}/tests/behaviour/competition/transfers_run42_2026-11-07.txt)

add_executable(condition_boost_test tests/game/condition_boost_test.cpp)
target_link_libraries(condition_boost_test PRIVATE pes_game pes_engine)
add_test(NAME condition_boost COMMAND condition_boost_test ${CMAKE_SOURCE_DIR}/tests/behaviour/competition/boost_run39_2026-11-07.txt)

add_executable(development_test tests/game/development_test.cpp)
target_link_libraries(development_test PRIVATE pes_game pes_engine)
add_test(NAME development COMMAND development_test ${CMAKE_SOURCE_DIR}/tests/behaviour/competition/development_run42_2026-11-07.txt)

foreach(t weekly_roll dev_sample season_development winter_development regen renewal youth_intake)
  add_executable(${t}_test tests/game/${t}_test.cpp src/platform/pc/exe_tables.cpp src/platform/pc/editdata.cpp)
  target_include_directories(${t}_test PRIVATE src/platform)
  target_link_libraries(${t}_test PRIVATE pes_game pes_engine)
  add_test(NAME ${t} COMMAND ${t}_test)
  set_tests_properties(${t} PROPERTIES SKIP_RETURN_CODE 77)
endforeach()

add_executable(career_players_test tests/game/career_players_test.cpp src/platform/pc/career_files.cpp src/platform/pc/editdata.cpp src/platform/pc/exe_tables.cpp src/platform/pc/team_keys.cpp)
target_include_directories(career_players_test PRIVATE src/platform)
target_link_libraries(career_players_test PRIVATE pes_game pes_engine)
add_test(NAME career_players COMMAND career_players_test)
set_tests_properties(career_players PROPERTIES SKIP_RETURN_CODE 77)

add_executable(career_teams_test tests/game/career_teams_test.cpp src/platform/pc/career_files.cpp src/platform/pc/editdata.cpp src/platform/pc/exe_tables.cpp src/platform/pc/team_keys.cpp)
target_include_directories(career_teams_test PRIVATE src/platform)
target_link_libraries(career_teams_test PRIVATE pes_game pes_engine)
add_test(NAME career_teams COMMAND career_teams_test)
set_tests_properties(career_teams PROPERTIES SKIP_RETURN_CODE 77)

add_executable(audit_entry_test tests/game/audit_entry_test.cpp tests/game/audit_core.cpp src/platform/pc/exe_tables.cpp src/platform/pc/editdata.cpp)
target_include_directories(audit_entry_test PRIVATE src/platform)
target_link_libraries(audit_entry_test PRIVATE pes_game pes_engine)
add_test(NAME audit_entry COMMAND audit_entry_test)
set_tests_properties(audit_entry PROPERTIES SKIP_RETURN_CODE 77)

add_executable(world_diff_test tests/game/world_diff_test.cpp src/platform/pc/editdata.cpp)
target_include_directories(world_diff_test PRIVATE src/platform)
target_link_libraries(world_diff_test PRIVATE pes_game pes_engine)
add_test(NAME world_diff COMMAND world_diff_test)
set_tests_properties(world_diff PROPERTIES SKIP_RETURN_CODE 77)

add_executable(career_budgets_test tests/game/career_budgets_test.cpp src/platform/pc/career_budgets.cpp src/platform/pc/career_files.cpp src/platform/pc/exe_tables.cpp src/platform/pc/team_keys.cpp)
target_include_directories(career_budgets_test PRIVATE src/platform)
target_link_libraries(career_budgets_test PRIVATE pes_game pes_engine)
add_test(NAME career_budgets COMMAND career_budgets_test)
set_tests_properties(career_budgets PROPERTIES SKIP_RETURN_CODE 77)

add_executable(career_values_test tests/game/career_values_test.cpp src/platform/pc/exe_tables.cpp src/platform/pc/team_keys.cpp)
target_include_directories(career_values_test PRIVATE src/platform)
target_link_libraries(career_values_test PRIVATE pes_game pes_engine)
add_test(NAME career_values COMMAND career_values_test)
set_tests_properties(career_values PROPERTIES SKIP_RETURN_CODE 77)

add_executable(initial_budgets_test tests/game/initial_budgets_test.cpp)
target_link_libraries(initial_budgets_test PRIVATE pes_game pes_engine)
add_test(NAME initial_budgets COMMAND initial_budgets_test)

add_executable(ml_calendar_test tests/game/ml_calendar_test.cpp)
target_link_libraries(ml_calendar_test PRIVATE pes_game pes_engine)
add_test(NAME ml_calendar COMMAND ml_calendar_test)

add_executable(injury_countdown_test tests/game/injury_countdown_test.cpp)
target_link_libraries(injury_countdown_test PRIVATE pes_game pes_engine)
add_test(NAME injury_countdown COMMAND injury_countdown_test)

add_executable(ml_day_replay_test tests/game/ml_day_replay_test.cpp src/platform/pc/exe_tables.cpp src/platform/pc/editdata.cpp)
target_include_directories(ml_day_replay_test PRIVATE src/platform)
target_link_libraries(ml_day_replay_test PRIVATE pes_game pes_engine)
add_test(NAME ml_day_replay COMMAND ml_day_replay_test)
add_executable(ml_italy_test tests/game/ml_italy_test.cpp src/platform/pc/exe_tables.cpp src/platform/pc/editdata.cpp)
target_include_directories(ml_italy_test PRIVATE src/platform)
target_link_libraries(ml_italy_test PRIVATE pes_game pes_engine)
add_test(NAME ml_italy COMMAND ml_italy_test)
add_executable(ml_season_test tests/game/ml_season_test.cpp src/platform/pc/exe_tables.cpp src/platform/pc/editdata.cpp)
target_include_directories(ml_season_test PRIVATE src/platform)
target_link_libraries(ml_season_test PRIVATE pes_game pes_engine)
add_test(NAME ml_season COMMAND ml_season_test)
set_tests_properties(ml_season PROPERTIES SKIP_RETURN_CODE 77)
add_executable(ml_knockouts_test tests/game/ml_knockouts_test.cpp src/platform/pc/exe_tables.cpp src/platform/pc/editdata.cpp)
target_include_directories(ml_knockouts_test PRIVATE src/platform)
target_link_libraries(ml_knockouts_test PRIVATE pes_game pes_engine)
add_test(NAME ml_knockouts COMMAND ml_knockouts_test)
set_tests_properties(ml_knockouts PROPERTIES SKIP_RETURN_CODE 77)
add_executable(ml_libafc_test tests/game/ml_libafc_test.cpp src/platform/pc/exe_tables.cpp src/platform/pc/editdata.cpp)
target_include_directories(ml_libafc_test PRIVATE src/platform)
target_link_libraries(ml_libafc_test PRIVATE pes_game pes_engine)
add_test(NAME ml_libafc COMMAND ml_libafc_test)
set_tests_properties(ml_libafc PROPERTIES SKIP_RETURN_CODE 77)
add_executable(ml_continental_test tests/game/ml_continental_test.cpp src/platform/pc/exe_tables.cpp src/platform/pc/editdata.cpp)
target_include_directories(ml_continental_test PRIVATE src/platform)
target_link_libraries(ml_continental_test PRIVATE pes_game pes_engine)
add_test(NAME ml_continental COMMAND ml_continental_test)
set_tests_properties(ml_continental PROPERTIES SKIP_RETURN_CODE 77)
add_executable(standings_icc_test tests/game/standings_icc_test.cpp src/platform/pc/exe_tables.cpp src/platform/pc/editdata.cpp)
target_include_directories(standings_icc_test PRIVATE src/platform)
target_link_libraries(standings_icc_test PRIVATE pes_game pes_engine)
add_test(NAME standings_icc COMMAND standings_icc_test)
set_tests_properties(standings_icc PROPERTIES SKIP_RETURN_CODE 77)
set_tests_properties(ml_day_replay PROPERTIES SKIP_RETURN_CODE 77)
add_executable(ml_consistency_test tests/game/ml_consistency_test.cpp src/platform/pc/exe_tables.cpp src/platform/pc/editdata.cpp)
target_include_directories(ml_consistency_test PRIVATE src/platform)
target_link_libraries(ml_consistency_test PRIVATE pes_game pes_engine)
add_test(NAME ml_consistency COMMAND ml_consistency_test)
set_tests_properties(ml_consistency PROPERTIES SKIP_RETURN_CODE 77)
add_executable(ml_year_build_test tests/game/ml_year_build_test.cpp src/platform/pc/exe_tables.cpp src/platform/pc/editdata.cpp)
target_include_directories(ml_year_build_test PRIVATE src/platform)
target_link_libraries(ml_year_build_test PRIVATE pes_game pes_engine)
add_test(NAME ml_year_build COMMAND ml_year_build_test)
set_tests_properties(ml_year_build PROPERTIES SKIP_RETURN_CODE 77)
add_executable(ml_wc_qual_test tests/game/ml_wc_qual_test.cpp src/platform/pc/exe_tables.cpp src/platform/pc/editdata.cpp)
target_include_directories(ml_wc_qual_test PRIVATE src/platform)
target_link_libraries(ml_wc_qual_test PRIVATE pes_game pes_engine)
add_test(NAME ml_wc_qual COMMAND ml_wc_qual_test)
set_tests_properties(ml_wc_qual PROPERTIES SKIP_RETURN_CODE 77)
add_executable(ml_finance_test tests/game/ml_finance_test.cpp src/platform/pc/exe_tables.cpp src/platform/pc/editdata.cpp)
target_include_directories(ml_finance_test PRIVATE src/platform)
target_link_libraries(ml_finance_test PRIVATE pes_game pes_engine)
add_test(NAME ml_finance COMMAND ml_finance_test)
set_tests_properties(ml_finance PROPERTIES SKIP_RETURN_CODE 77)
add_executable(ml_continental_next_test tests/game/ml_continental_next_test.cpp src/platform/pc/exe_tables.cpp src/platform/pc/editdata.cpp)
target_include_directories(ml_continental_next_test PRIVATE src/platform)
target_link_libraries(ml_continental_next_test PRIVATE pes_game pes_engine)
add_test(NAME ml_continental_next COMMAND ml_continental_next_test)
set_tests_properties(ml_continental_next PROPERTIES SKIP_RETURN_CODE 77)
add_executable(ml_continental_records_test tests/game/ml_continental_records_test.cpp src/platform/pc/exe_tables.cpp src/platform/pc/editdata.cpp)
target_include_directories(ml_continental_records_test PRIVATE src/platform)
target_link_libraries(ml_continental_records_test PRIVATE pes_game pes_engine)
add_test(NAME ml_continental_records COMMAND ml_continental_records_test)
set_tests_properties(ml_continental_records PROPERTIES SKIP_RETURN_CODE 77)
add_executable(player_event_test tests/game/player_event_test.cpp src/platform/pc/exe_tables.cpp src/platform/pc/editdata.cpp)
target_include_directories(player_event_test PRIVATE src/platform)
target_link_libraries(player_event_test PRIVATE pes_game pes_engine)
add_test(NAME player_event COMMAND player_event_test)
# Transfer metrics of the game's dumps (aggregates; prints a TSV). Not a test.
add_executable(transfer_metrics src/tools/transfer_metrics.cpp src/platform/pc/exe_tables.cpp src/platform/pc/editdata.cpp)
target_include_directories(transfer_metrics PRIVATE src/platform)
target_link_libraries(transfer_metrics PRIVATE pes_game pes_engine)

# Rating-drift metrics of the game's dumps (aggregates; prints a TSV). Not a test.
add_executable(rating_drift src/tools/rating_drift.cpp src/platform/pc/exe_tables.cpp src/platform/pc/editdata.cpp)
target_include_directories(rating_drift PRIVATE src/platform)
target_link_libraries(rating_drift PRIVATE pes_game pes_engine)

# Five-season gap audit of the ML model (audit only; separate from the exact replay tests; skips without PES_DATA / PES_PRIVATE).
add_executable(ml_audit_test tests/game/ml_audit_test.cpp tests/game/audit_core.cpp src/platform/pc/exe_tables.cpp src/platform/pc/editdata.cpp)
target_include_directories(ml_audit_test PRIVATE src/platform)
target_link_libraries(ml_audit_test PRIVATE pes_game pes_engine)
add_test(NAME audit_five_seasons COMMAND ml_audit_test)
set_tests_properties(audit_five_seasons PROPERTIES SKIP_RETURN_CODE 77 LABELS audit TIMEOUT 3000)
# The same audit with the dump's user club kept as the user club (nobody drives it), through the first season switch: an aborted or stalled run (exit 3) or a broken structural invariant (exit 4) fails it.
add_test(NAME audit_idle_one_season COMMAND ml_audit_test)
set_tests_properties(audit_idle_one_season PROPERTIES SKIP_RETURN_CODE 77 LABELS audit TIMEOUT 3000 ENVIRONMENT "PES_AUDIT_USER=idle;PES_AUDIT_SEASONS=1")
# Preseason deal records on a non-2021 season (loans, contracts, free signings; skips without PES_DATA / PES_PRIVATE).
add_executable(ml_deals_test tests/game/ml_deals_test.cpp src/platform/pc/exe_tables.cpp src/platform/pc/editdata.cpp)
target_include_directories(ml_deals_test PRIVATE src/platform)
target_link_libraries(ml_deals_test PRIVATE pes_game pes_engine)
add_test(NAME ml_deals COMMAND ml_deals_test)
set_tests_properties(ml_deals PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600)
# The CPU transfer model against the game's observed distributions (free-run statistics on the audit's start dump).
add_executable(transfer_behaviour_test tests/game/transfer_behaviour_test.cpp src/platform/pc/exe_tables.cpp src/platform/pc/editdata.cpp)
target_include_directories(transfer_behaviour_test PRIVATE src/platform)
target_link_libraries(transfer_behaviour_test PRIVATE pes_game pes_engine)
add_test(NAME transfer_behaviour COMMAND transfer_behaviour_test)
set_tests_properties(transfer_behaviour PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600)
add_executable(club_money_test tests/game/club_money_test.cpp)
target_link_libraries(club_money_test PRIVATE pes_game pes_engine)
add_test(NAME club_money COMMAND club_money_test)

add_executable(squad_test tests/game/squad_test.cpp)
target_link_libraries(squad_test PRIVATE pes_game pes_engine)
add_test(NAME squad COMMAND squad_test)
add_executable(mover_wage_test tests/game/mover_wage_test.cpp src/platform/pc/exe_tables.cpp src/platform/pc/editdata.cpp)
target_include_directories(mover_wage_test PRIVATE src/platform)
target_link_libraries(mover_wage_test PRIVATE pes_game pes_engine)
add_test(NAME mover_wage COMMAND mover_wage_test)
set_tests_properties(mover_wage PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 300)
# The production season driver (run_until) against the audit's own season sequence, three seasons, every stage (skips without PES_DATA / PES_PRIVATE).
add_executable(season_run_test tests/game/season_run_test.cpp src/platform/pc/exe_tables.cpp src/platform/pc/editdata.cpp)
target_include_directories(season_run_test PRIVATE src/platform tests/game)
target_link_libraries(season_run_test PRIVATE pes_game pes_engine)
add_test(NAME season_run COMMAND season_run_test)
set_tests_properties(season_run PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 3000)

# Labels (ctest -L): unit = runs in full without the game install (some compare with game-derived logs committed under tests/);
# game = needs PES_DATA / PES_PRIVATE and reports Skipped (77) without them; audit = long report runs; naming = FINDINGS name coverage.
set_tests_properties(season_select league_order team_rating club_ranking injury_countdown ml_italy player_event PROPERTIES SKIP_RETURN_CODE 77)
set_tests_properties(cpk_golden ftex_golden pesdb_golden season_host groups_host knockouts_host continental_host match_day weekly_roll dev_sample
                     season_development winter_development regen renewal youth_intake ml_day_replay ml_season ml_knockouts ml_libafc ml_continental
                     standings_icc ml_consistency ml_year_build ml_wc_qual ml_finance ml_continental_next ml_continental_records ml_deals
                     transfer_behaviour mover_wage season_run ml_days_host season_select league_order team_rating club_ranking injury_countdown ml_italy player_event
                     PROPERTIES LABELS game)
set_tests_properties(cpk_unit ftex_unit vfs_unit pesdb_unit foul_severity foul_severity_ml2 fixtures ml_squads group_draw knockout_draw worldcup_draw
                     match_sim filing condition transfer_model condition_boost development ml_calendar club_money squad PROPERTIES LABELS unit)
set_tests_properties(names_cover_findings PROPERTIES LABELS naming)
