# The translators of the original's shaders (src/platform/sdl/shader_translation.h), at the versions tried on all 1,219 shaders (ui-renderer-comparison.md).
# Downloaded once at the first configuration; -DFETCHCONTENT_SOURCE_DIR_<NAME>=<folder> takes a copy from the disk.
include(FetchContent)
FetchContent_Declare(dxbc_spirv GIT_REPOSITORY https://github.com/doitsujin/dxbc-spirv.git GIT_TAG 2ecf5bc90a18faf8ed54d2e54f5bb973fdfc445f)  # MIT; brings SPIRV-Headers
FetchContent_MakeAvailable(dxbc_spirv)  # has no CMakeLists.txt: only its files
file(GLOB_RECURSE DXBC_SPIRV_FILES ${dxbc_spirv_SOURCE_DIR}/dxbc/*.cpp ${dxbc_spirv_SOURCE_DIR}/spirv/*.cpp ${dxbc_spirv_SOURCE_DIR}/ir/*.cpp ${dxbc_spirv_SOURCE_DIR}/util/*.cpp)
add_library(shader_translators STATIC ${DXBC_SPIRV_FILES})
target_include_directories(shader_translators SYSTEM PUBLIC ${dxbc_spirv_SOURCE_DIR})
target_compile_definitions(shader_translators PUBLIC DXBC_SPV_ENABLE_SM5 DXBC_SPV_ENABLE_SPIRV)
target_compile_options(shader_translators PRIVATE -w)
if(APPLE)
  foreach(off CLI ENABLE_TESTS ENABLE_HLSL ENABLE_CPP ENABLE_REFLECT ENABLE_C_API ENABLE_UTIL SKIP_INSTALL)
    set(SPIRV_CROSS_${off} OFF CACHE BOOL "" FORCE)
  endforeach()
  set(SPIRV_CROSS_SKIP_INSTALL ON CACHE BOOL "" FORCE)
  FetchContent_Declare(spirv_cross GIT_REPOSITORY https://github.com/KhronosGroup/SPIRV-Cross.git GIT_TAG 41c2648c7d1d45b9c97922af2f6ad75e26802c29)  # Apache 2.0
  FetchContent_MakeAvailable(spirv_cross)
  target_link_libraries(shader_translators PUBLIC spirv-cross-msl)
endif()
