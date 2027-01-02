# The engine: file formats, archives, interface files. No platform headers, no SDL.
add_library(pes_engine STATIC
  src/engine/anim/animation_data.cpp
  src/engine/audio/mixer.cpp src/engine/audio/music.cpp
  src/engine/formats/acb/acb.cpp
  src/engine/formats/afp/afp.cpp
  src/engine/formats/afp/byte_order.cpp
  src/engine/formats/afp/movie.cpp src/engine/formats/afp/script.cpp
  src/engine/formats/anim/bends.cpp
  src/engine/formats/anim/clip.cpp
  src/engine/formats/anim/limb.cpp
  src/engine/formats/anim/motion_info.cpp
  src/engine/formats/anim/selection.cpp
  src/engine/formats/cpk/cpk.cpp
  src/engine/formats/cpk/crilayla.cpp
  src/engine/formats/cpk/utf_table.cpp
  src/engine/formats/editfile/edit_file.cpp
  src/engine/formats/ftex/ftex.cpp
  src/engine/formats/geom/geom.cpp
  src/engine/formats/hca/clhca.c src/engine/formats/hca/hca.cpp
  src/engine/formats/pesdb/pesdb.cpp
  src/engine/formats/dds/dds.cpp
  src/engine/formats/png/png.cpp
  src/engine/formats/strcode/strcode.cpp
  src/engine/formats/playlist/playlist.cpp
  src/engine/formats/strtab/strtab.cpp
  src/engine/formats/wfnt/wfnt.cpp
  src/engine/ui/focus.cpp
  src/engine/ui/library.cpp
  src/engine/ui/raster.cpp
  src/engine/ui/scene.cpp
  src/engine/ui/shared_parts.cpp
  src/engine/ui/text.cpp
  src/engine/vfs/mods.cpp
  src/engine/vfs/vfs.cpp)
target_include_directories(pes_engine PUBLIC src/engine)
target_link_libraries(pes_engine PUBLIC ZLIB::ZLIB)
