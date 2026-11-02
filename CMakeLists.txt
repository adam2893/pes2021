cmake_minimum_required(VERSION 3.24)
project(pes_host LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(SDL3 REQUIRED CONFIG)

add_executable(pes_host src/platform/sdl/main.cpp)
target_link_libraries(pes_host PRIVATE SDL3::SDL3)
