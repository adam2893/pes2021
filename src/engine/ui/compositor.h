// Software compositor for one AFP movie frame (portable, no GPU). Draws plates (TXDT texture crops), GE2D shapes
// and nested clips in depth order with the accumulated 2x3 matrix and colour transform. Rules and labels:
// - matrix: x' = sx*u + rc*v + x, y' = rb*u + sy*v + y, child matrix applied first (probable, SWF analogy);
// - colour: c' = c*mul/255 + add, alpha' = alpha*mul_a/255; nesting composes child first (probable);
// - plate: plate units are half texels with a one-unit border; the sprite is the texel rectangle
//   ((x0-1)/2, (y0-1)/2)-((x1+1)/2, (y1+1)/2) drawn 1 texel = 1 stage px from the local origin (probable: the six
//   areafillBg tiles then tile their 24x12 texture exactly and scale 320 x 6 px = 1920; units past the texture width
//   rule out plain texels; the night-1/2 prototype drew plates at twice this size);
// - a character id resolves to a clip of the movie, else to a plate whose name matches the 0x83 name ('-' read as '_')
//   in the package or an external package (confirmed 32 of 32 for topModeSelectDMMBg), else to a GE2D shape;
// - shapes with colour alpha 0 are invisible layout rectangles (probable) and are not drawn;
// - every clip has its own playhead: a child's age = its parent's age - its birth frame; looped, or clamped to the
//   last frame (guess, SWF behaviour) unless label stops apply (see RenderOptions::label_stops).
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "formats/afp/afp.h"
#include "formats/afp/movie.h"

namespace pes::ui {

struct Canvas {
  int w = 0, h = 0;
  std::vector<float> rgba;   // straight alpha, 0..1
  std::vector<uint8_t> rgba8() const;
};

struct RenderStats {
  int plates = 0, shapes = 0, clips = 0, hidden_shapes = 0, unresolved = 0, slots = 0;
};

// A movie drawn in place of a named instance (bit 5 name). The menus place named 100x100 hidden-rectangle clips
// whose scale x 100 equals a sub-movie's stage size (topMenuIcon 1.26 -> 126x126, tileSubChoice 4.86 x 0.6 ->
// 486x60); which movie fills which name is not in the file (`dmmFooter` -> `topModeSelectDMM_footer`, `bg_vi` ->
// another package), so the caller supplies the binding (guess: the game's C++ menu node does it).
struct Slot {
  const afp::Package* pkg = nullptr;
  std::string movie;
  std::vector<const afp::Package*> external;
};

struct RenderOptions {
  uint32_t frame = 0;
  bool loop = true;          // clips without a stop rule loop (true) or hold their last frame
  // Label stops. The frame scripts are AS3 methods registered by addFrameScript in each clip class's constructor; in
  // 944 of 1,022 dt11 constructors the script frames are exactly {label frame - 1 for every label > 0} plus the last
  // frame (confirmed 2026-11-29). What each script does is not decoded; the rule assumes each one is stop() (probable:
  // the commonest frame body is a single zero-argument call, and labels name states such as topMenu_wait). So a
  // labelled clip holds the segment it plays: from its start frame to the frame before the next label (or its last
  // frame). With label_stops, a clip that has a label listed in `play` plays that label's segment; any other labelled
  // clip holds the segment that starts at frame 0 (the frame-0 script stops it before the first label).
  // Read 2026-11-29 (UI fork 3): the frame script bodies resolve, through the movie's ABC string pool (u16 entries: AS3
  // builtin ids or name-blob offsets) and multiname table (0x10 | ns << 14 | string index), to two builtins: a zero-argument
  // call of builtin 0x440 (418 bodies in 54 movies) and a one-string-argument call of builtin 0x442 (63 bodies in 48 movies);
  // no other builtin appears in a frame script of those movies. 0x440 is read as stop() and 0x442 as a goto with a label
  // (probable: the id -> name table is built at run time and was not found in the file). The goto form is not modelled:
  // a clip whose frame-0 script jumps to a label (e.g. cmnIconRegistered frame1 -> "iconRegister_squad") needs that label
  // in `play`.
  bool label_stops = false;
  std::vector<std::string> play;
  double scale = 1;          // output pixels per stage pixel
  std::vector<const afp::Package*> external;   // packages searched for plates by name
  std::map<std::string, Slot> slots;   // instance name -> movie
  bool stage_background = false;   // fill with the authoring stage colour (+0x1c, ARGB) instead of transparent
};

// The label-stop rule on one clip: the local frame after `age` ticks when the first label of `c` listed in `play` is
// played (frame 0's segment when none is listed), held at the frame before the next label or at the last frame.
uint32_t label_segment_frame(const afp::Clip& c, uint32_t age, const std::vector<std::string>& play);

// Throws afp::Error on malformed data. The canvas starts transparent (or the stage colour, see RenderOptions).
Canvas render_movie(const afp::Package& pkg, const afp::Movie& movie, const RenderOptions& opt, RenderStats* stats = nullptr);

}  // namespace pes::ui
