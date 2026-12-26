# Writes build_info.h: the program's version and the commit it was built from ("-dirty" with changes that are not committed, "unknown" without git).
execute_process(COMMAND git -C ${SOURCE} describe --always --dirty --abbrev=12 --exclude=* OUTPUT_VARIABLE COMMIT OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET RESULT_VARIABLE FAILED)
if(NOT FAILED EQUAL 0)
  set(COMMIT unknown)
endif()
file(CONFIGURE OUTPUT ${OUT} CONTENT "#pragma once
inline constexpr const char* kProgramVersion = \"@VERSION@\";
inline constexpr const char* kProgramCommit = \"@COMMIT@\";
" @ONLY)
