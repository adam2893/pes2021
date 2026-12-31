// AFP movie timeline: the 0x7f placement command, 0x79 clips, 0x83 character names, GE2D shapes and the
// display list of a clip at a frame. Format notes: private-reference/ui/afp-format-2026-11-28.md section 12 and
// private-reference/ui/night2_2026-11-28/report.md sections 1-2 (labels confirmed/probable/guess are given there;
// the label of each rule is repeated below). Big-endian.
#pragma once
#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <vector>

#include "formats/afp/afp.h"

namespace pes::afp {

// One 0x7f payload: u32 flags, u16 depth (A), u16 end (B), then fields in ascending bit order.
// Field table (sizes confirmed on every dt11 command; meanings as labelled):
//   bit 1  4 bytes  u16 char id, u16 name offset into the movie's name blob (probable; the name is valid with bit 5)
//   bits 4, 6, 17  one shared 4-byte word, present only when bit 5 is also set (size rule confirmed on
//                  267,868 of 267,868 dt11 root and clip commands, 2026-11-29); with bit 6 its upper half is the last masked
//                  depth (mask_until), the rest is unknown
//   bit 8  8  i32 sx, sy, Q10 (value/1024; confirmed by the 1920x1080 background)
//   bit 9  8  i32 rb, rc (matrix b and c terms), Q10 (probable)
//   bit 10 8  i32 x, y in twentieths of a pixel (confirmed: rectangles of the career start screen against a capture of the original, 2026-12-28)
//   bit 12 8  unknown raw
//   bit 13 4  colour multiply R, G, B, A bytes (probable)
//   bit 14 4  colour add R, G, B, (A) bytes (probable)
//   bit 18 4  i16 sx, sy, Q15 (confirmed ratio 31.995 = 32768/1024)
//   bit 19 4  i16 rb, rc, Q15 (confirmed)
//   bit 3  no bytes: colour transform present; a missing multiply or add term is identity (probable)
//   bit 21 no bytes: layout or mask rectangle marker (probable)
struct Command {
  uint32_t flags = 0;
  uint16_t depth = 0, end = 0;          // end = absolute exclusive end frame in clip time (confirmed)
  uint16_t char_id = 0, name_off = 0;
  double sx = 1, sy = 1, rb = 0, rc = 0, x = 0, y = 0;   // x' = sx*u + rc*v + x ; y' = rb*u + sy*v + y (px)
  uint8_t mul[4] = {255, 255, 255, 255}, add[4] = {0, 0, 0, 0};
  uint32_t raw_word = 0;                // bits 4/6/17 shared word
  uint32_t raw12[2] = {};
  size_t trailing = 0;                  // payload bytes after the last field (0 on every dt11 command)
  bool has(uint32_t bit) const { return flags >> bit & 1; }
  bool place() const { return has(1); }
  bool layout_rect() const { return has(21); }
  // Bit 6: this placement is a mask for every depth above its own up to this one (0 = no mask). All 478 dt11 placements with the bit name a
  // later depth: 45 beside their name, 433 without a name (bit 5) in the place of the name's offset. Both confirmed against the stencil
  // draws of captures: the original's main menu (28 December 2026) and the career's main menu (29 December 2026).
  uint16_t mask_until() const { return !has(6) ? 0 : has(5) ? uint16_t(raw_word >> 16) : name_off; }
};
// Throws Error if the gated fields overrun the payload.
Command parse_command(std::span<const uint8_t> payload);

struct Clip {                           // tag 0x79
  uint16_t id = 0;
  uint32_t frame_count = 0;
  struct Frame { uint16_t word = 0, first_child = 0; };   // word = 16 x children owned (confirmed)
  // Table 1: frame labels (frame, name-blob offset of the label). Every one of the 7,296 clip and 490 root entries is a
  // string start in the decoded name blob, and the names are timeline labels (topMenu_wait, footer_fadeIn,
  // scroll_0_1, ...): confirmed 2026-11-29 (replaces the night-2 reading "action script offsets"). Frames are 0-based
  // (9 labels at frame 0).
  struct Label { uint16_t frame = 0, offset = 0; std::string name; };
  std::vector<Frame> frames;
  std::vector<Label> labels;
  struct Child { uint32_t tag = 0; std::span<const uint8_t> payload; };
  std::vector<Child> children;          // 0x7f and 0x80 tags
};

struct Timeline {
  uint32_t root_frames = 0;             // pre-A word [1] at tag_begin + 4 (confirmed: the root frame table length)
  std::map<uint16_t, Clip> clips;
  std::map<uint16_t, std::string> char_names;   // tag 0x83: u32, u16 char id, u16 name offset
  std::vector<Command> root;            // top-level 0x7f commands in order
  // The root timeline as a clip: children = every top-level tag, frames from the pre-A frame table
  // (tag_begin + be32(tag_begin + 0x10), root_frames entries of (u16 16 x owned commands, u16 first top-level tag)),
  // the same layout as a 0x79 frame table (confirmed: monotone, in range, and word == 16 x owned tags on 6,525 of
  // 6,525 dt11 root frames, 2026-11-29).
  Clip root_clip;
  std::string name_at(uint16_t off) const;      // decoded name blob string, "" if none
  std::vector<uint8_t> names;           // decoded name blob
};
Timeline load_timeline(const Package& pkg, const Movie& m);   // throws Error

struct Placed {
  Command state;                        // place command with later modify commands merged
  uint16_t born = 0;                    // local frame of the place command
};
// Display list of a clip at local frame f (clamped to the last frame): depth -> object. A place command (bit 1)
// replaces the depth; a modify command overwrites only the fields it carries. Objects with f >= end are removed.
std::map<uint16_t, Placed> display_list(const Clip& c, uint32_t f);
// Merge rule shared by clips and the root.
void merge_modify(Command& into, const Command& mod);

struct ShapeGeom {                      // GE2D shape (night-1/2 prototype layout, probable)
  std::vector<float> xy;                // vertex x, y pairs (shape units, a quad is 100 x 100)
  std::vector<uint16_t> index;          // triangle list
  uint32_t colour = 0;                  // RGBA, alpha in the low byte (alpha 0 = invisible layout shape)
  std::vector<uint32_t> vertex_colour;  // RGBA per vertex, empty if none
};
// Character id -> geometry for the shapes of one movie, which are named "<movie>_shape<id>". Every movie numbers its own:
// 2026-12-28; the reading before took the number for one of the package and mixed the movies' shapes up.
std::map<uint32_t, ShapeGeom> decode_shapes(const Package& pkg, const std::string& movie);

// Plate index by name, '-' replaced by '_' (0x83 names use '_'; confirmed 32 of 32 for external packages).
std::map<std::string, size_t> plate_index(const Package& pkg);

}  // namespace pes::afp
