# Tests, one line each. A test ends with 0 (passed), 77 (skipped, something is missing; it says what) or anything else (failed).
#
#   pes_test(<name> <source> [more sources] [LIBS lib ...] [ARGS arg ...] [options])   a program of its own, named after its first source
#   pes_command_test(<name> [options] COMMAND program [arg ...])                       a further run of a program, or a script
#
# Options: DATA         needs files of the installed game (PES_DATA) or captures (PES_PRIVATE) and is skipped without them
#          SKIPS        is skipped when a tool is missing
#          LABEL <l>    unit = checks something without game files; game = nothing without them; audit = long runs; naming = names of FINDINGS.
#                       Left out: game with DATA, else unit. Choose with `ctest -L <label>`.
#          TIMEOUT <s>  1800 when left out: a hung test once ran for nine hours
#          ENV <list>   environment of the run
# A program links pes_platform, and with it the game and the engine, unless LIBS names pes_engine: then it sees the engine alone.
# For `sh -c "${VENV_PYTHON}" script.py`: the Python with capstone and unicorn in PES_PRIVATE, looked for when the test runs; skipped without it.
set(VENV_PYTHON "p=$PES_PRIVATE/pesrecomp/.venv/bin/python; [ -n \"$PES_PRIVATE\" ] && [ -x \"$p\" ] || { echo \"skipped: no $p\"; exit 77; }; exec \"$p\" -I \"$0\"")

# For `COMMAND ${PYTHON} -I script.py`: the first Python on the path that is new enough; without one the test is skipped.
set(Python3_FIND_STRATEGY LOCATION)
find_package(Python3 3.10 COMPONENTS Interpreter)
set(PYTHON ${Python3_EXECUTABLE})
if(NOT Python3_FOUND)
  set(PYTHON sh -c "echo 'skipped: no Python 3.10 or later' && exit 77")
endif()

set(PES_TEST_OPTIONS DATA SKIPS)
set(PES_TEST_VALUES LABEL TIMEOUT ENV)

function(pes_test_properties name data skips label timeout env)
  if(NOT label)
    set(label unit)
    if(data)
      set(label game)
    endif()
  endif()
  if(NOT timeout)
    set(timeout 1800)
  endif()
  set_tests_properties(${name} PROPERTIES LABELS ${label} TIMEOUT ${timeout})
  if(data OR skips)
    set_tests_properties(${name} PROPERTIES SKIP_RETURN_CODE 77)
  endif()
  if(env)
    set_tests_properties(${name} PROPERTIES ENVIRONMENT "${env}")
  endif()
endfunction()

function(pes_test name)
  cmake_parse_arguments(PARSE_ARGV 1 T "${PES_TEST_OPTIONS}" "${PES_TEST_VALUES}" "LIBS;ARGS")
  list(GET T_UNPARSED_ARGUMENTS 0 first)
  get_filename_component(program ${first} NAME_WE)
  add_executable(${program} ${T_UNPARSED_ARGUMENTS})
  if(NOT "pes_engine" IN_LIST T_LIBS)
    list(APPEND T_LIBS pes_platform)
  endif()
  target_link_libraries(${program} PRIVATE ${T_LIBS})
  target_compile_definitions(${program} PRIVATE SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_test(NAME ${name} COMMAND ${program} ${T_ARGS})
  pes_test_properties(${name} "${T_DATA}" "${T_SKIPS}" "${T_LABEL}" "${T_TIMEOUT}" "${T_ENV}")
endfunction()

function(pes_command_test name)
  cmake_parse_arguments(PARSE_ARGV 1 T "${PES_TEST_OPTIONS}" "${PES_TEST_VALUES}" "COMMAND")
  add_test(NAME ${name} COMMAND ${T_COMMAND})
  pes_test_properties(${name} "${T_DATA}" "${T_SKIPS}" "${T_LABEL}" "${T_TIMEOUT}" "${T_ENV}")
endfunction()
