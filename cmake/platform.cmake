# What reads the player's own files: tables and data of an installed game, save files on a disk. Portable C++, no window.
add_library(pes_platform STATIC
  src/platform/file_storage.cpp
  src/platform/match_log.cpp
  src/platform/menu_window.cpp
  src/platform/pc/career_budgets.cpp
  src/platform/pc/career_files.cpp
  src/platform/pc/career_names.cpp
  src/platform/pc/construct_world.cpp
  src/platform/pc/construct_competition.cpp
  src/platform/pc/editdata.cpp
  src/platform/pc/exe_tables.cpp
  src/platform/pc/languages.cpp
  src/platform/pc/team_keys.cpp)
target_include_directories(pes_platform PUBLIC src/platform)
target_link_libraries(pes_platform PUBLIC pes_game pes_engine)

# Arrow keys, history and Tab completion in the typed career program: only for the terminal, only with the system's libedit (macOS ships it; on Linux
# the package libedit-dev). Without it, or with -DPES_LINE_EDITING=OFF, the program reads plain lines.
option(PES_LINE_EDITING "line editing in the career program when libedit is there" ON)
find_path(EDITLINE_INCLUDE editline/readline.h)
find_library(EDITLINE_LIBRARY edit)
add_library(line_input STATIC src/platform/line_input.cpp)
target_include_directories(line_input PUBLIC src/platform)
if(PES_LINE_EDITING AND EDITLINE_INCLUDE AND EDITLINE_LIBRARY)
  target_compile_definitions(line_input PRIVATE PES_LINE_EDITING)
  target_include_directories(line_input PRIVATE ${EDITLINE_INCLUDE})
  target_link_libraries(line_input PRIVATE ${EDITLINE_LIBRARY})
endif()
