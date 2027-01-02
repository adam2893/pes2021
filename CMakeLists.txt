# The areas are in cmake/, one file each; add a source, a test or a tool there. How to build and test: docs/build.md.
cmake_minimum_required(VERSION 3.24)
project(pes_host VERSION 0.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)  # the libraries also go into the shared match_port

# Numerical fidelity policy (guide v5 section 18.14, session 108): every float step rounds as the game's separate scalar SSE instructions
# do, so the compiler must never fuse a multiply and an add. The original executable's game code has no FMA (one vectorised library kernel
# aside, 0x14237F570..0x142387C30); clang on arm64 and GCC fuse by default. Enforced by tests/engine/fp_policy_test.cpp.
if(MSVC)
  # shortcut: assumes MSVC contracts only with an explicit /fp:contract (not verified here; no MSVC build yet); check before a Windows build.
  add_compile_options(/fp:precise)
else()
  add_compile_options(-ffp-contract=off)
endif()

find_package(ZLIB REQUIRED)  # system libz (macOS and iOS SDKs ship it); nothing is downloaded

include(cmake/engine.cmake)
include(cmake/game.cmake)
include(cmake/platform.cmake)
include(cmake/host.cmake)
include(cmake/tools.cmake)

enable_testing()
include(cmake/pes_test.cmake)
include(cmake/tests_engine.cmake)
include(cmake/tests_match.cmake)
include(cmake/tests_competition.cmake)
include(cmake/tests_squad.cmake)
include(cmake/tests_transfer.cmake)
include(cmake/tests_career.cmake)
include(cmake/tests_tools.cmake)
include(cmake/graphics.cmake)
