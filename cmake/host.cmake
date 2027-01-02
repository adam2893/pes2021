# The program pes_host. The window needs SDL3; without it (or with -DPES_WINDOW=OFF) everything that runs in a terminal is still built.
option(PES_WINDOW "build the window of pes_host (SDL3)" ON)
if(PES_WINDOW AND CMAKE_SYSTEM_NAME STREQUAL "iOS")
  # No system SDL3 for iOS: build the same release brew ships on macOS, statically.
  include(FetchContent)
  set(SDL_SHARED OFF CACHE BOOL "" FORCE)
  set(SDL_STATIC ON CACHE BOOL "" FORCE)
  set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(SDL3 GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
                            GIT_TAG release-3.4.18 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(SDL3)
elseif(PES_WINDOW)
  find_package(SDL3 CONFIG)
endif()

if(PES_WINDOW AND TARGET SDL3::SDL3)   # the menus' window by itself, for the program and for its tests
  add_library(menu_drawing STATIC src/platform/sdl/menu_input.cpp src/platform/sdl/menu_renderer.cpp src/platform/sdl/menu_window.cpp)
  target_include_directories(menu_drawing PUBLIC src/platform)
  target_link_libraries(menu_drawing PUBLIC pes_platform SDL3::SDL3)
endif()

# The menus with the career behind them, without a window.
add_library(menu_program STATIC src/platform/friendly_pages.cpp src/platform/match_menu_page.cpp src/platform/choices_page.cpp src/platform/competition_start_pages.cpp src/platform/mode_page.cpp src/platform/side_choice_page.cpp src/platform/career_match_page.cpp src/platform/loading_page.cpp src/platform/random_selection_pages.cpp src/platform/full_time_page.cpp src/platform/match_menu_pages.cpp src/platform/option_pages.cpp src/platform/setting_pages.cpp src/platform/start_pages.cpp src/platform/calendar_page.cpp src/platform/season_pages.cpp src/platform/deadline_page.cpp src/platform/help_page.cpp src/platform/letter_page.cpp src/platform/career_pages.cpp src/platform/club_pages.cpp src/platform/money_pages.cpp src/platform/manager_pages.cpp src/platform/offers_pages.cpp src/platform/team_info_pages.cpp src/platform/career_start_pages.cpp src/platform/settings_page.cpp src/platform/text_page.cpp src/platform/wheel_page.cpp src/platform/scouting_pages.cpp src/platform/search_pages.cpp src/platform/career_screens.cpp src/platform/career_session.cpp src/platform/competition_page.cpp src/platform/mail_page.cpp src/platform/negotiation_actions.cpp src/platform/negotiation_pages.cpp src/platform/offer_page.cpp src/platform/menu_app.cpp src/platform/menu_pages.cpp src/platform/menu_sound.cpp src/platform/mods_report.cpp src/platform/player_screens.cpp src/platform/save_pages.cpp src/platform/round_pages.cpp src/platform/knockout_pages.cpp src/platform/list_page.cpp src/platform/award_pages.cpp src/platform/rules_page.cpp src/platform/database_pages.cpp src/platform/schedule_page.cpp src/platform/squad_page.cpp src/platform/game_plan_desk.cpp src/platform/game_plan_help.cpp src/platform/game_plan_message.cpp src/platform/game_plan_pages.cpp src/platform/team_sheet_page.cpp src/platform/training_pages.cpp src/platform/sort_page.cpp src/platform/negotiation_screens.cpp src/platform/profile.cpp src/platform/system_pages.cpp src/platform/submenu_page.cpp src/platform/nation_pages.cpp)
target_include_directories(menu_program PUBLIC src/platform)
target_link_libraries(menu_program PUBLIC pes_platform pes_screens)

add_executable(pes_host MACOSX_BUNDLE
  src/platform/main.cpp
  src/platform/career_cli.cpp
  src/platform/construct_cli.cpp
  src/platform/group_cli.cpp
  src/platform/match_cli.cpp
  src/platform/match_view.cpp
  src/platform/menu_cli.cpp
  src/platform/ml_cli.cpp
  src/platform/practice.cpp
  src/platform/season_cli.cpp
  src/platform/session_log.cpp)
target_link_libraries(pes_host PRIVATE menu_program line_input)
if(WIN32)
  enable_language(RC)
  target_sources(pes_host PRIVATE src/platform/windows/pes_host.rc)
endif()
if(PES_WINDOW AND TARGET SDL3::SDL3)
  target_sources(pes_host PRIVATE src/platform/sdl/audio_output.cpp src/platform/sdl/window.cpp src/platform/sdl/practice_view.cpp)
  target_compile_definitions(pes_host PRIVATE PES_WINDOW)
  target_link_libraries(pes_host PRIVATE menu_drawing)
else()
  message(STATUS "pes_host without a window: SDL3 not found or PES_WINDOW is off")
  target_sources(pes_host PRIVATE src/platform/audio_output_none.cpp src/platform/no_window.cpp)
  target_link_libraries(pes_host PRIVATE pes_platform)
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "iOS")
  set_target_properties(pes_host PROPERTIES
    MACOSX_BUNDLE_GUI_IDENTIFIER "local.pes.host"
    MACOSX_BUNDLE_BUNDLE_NAME "pes host"
    MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
    XCODE_ATTRIBUTE_TARGETED_DEVICE_FAMILY "1,2")
else()
  set_target_properties(pes_host PROPERTIES MACOSX_BUNDLE OFF)
endif()

# Version and commit for the log of a typed career session; asked anew at every build, written only when they change.
set(BUILD_INFO_DIR ${CMAKE_BINARY_DIR}/build_info)
add_custom_target(build_info BYPRODUCTS ${BUILD_INFO_DIR}/build_info.h
  COMMAND ${CMAKE_COMMAND} -DSOURCE=${CMAKE_SOURCE_DIR} -DVERSION=${PROJECT_VERSION} -DOUT=${BUILD_INFO_DIR}/build_info.h -P ${CMAKE_SOURCE_DIR}/src/platform/build_info.cmake)
add_dependencies(pes_host build_info)
target_include_directories(pes_host PRIVATE ${BUILD_INFO_DIR})
