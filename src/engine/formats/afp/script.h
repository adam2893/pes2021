// The settings an AFP movie carries for its menu components: which class each character has (uirText, uirPlateHelpBox,
// ...) and which attribute values the authors gave each named child (Font, FontScale, TextID, SwfName, ...). They lie
// in the movie's compiled ActionScript block as methods named __setProp_...: straight runs of "this.child.attribute =
// constant". Only those runs are read; no script is executed and any other operation in one of them is an error.
// Layout confirmed as data on all 805 menu movies (5,382 of 5,382 settings methods decode; 2026-12-28, FINDINGS).
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <variant>

#include "formats/afp/afp.h"

namespace pes::afp {

using Value = std::variant<double, bool, std::string>;
using Settings = std::map<std::string, Value>;   // attribute -> value

double number(const Settings& s, const char* name, double fallback);
std::string text(const Settings& s, const char* name);   // "" if absent or not a string

// What a clip does when it comes to a frame: stop there, or go on from a label at once. `repeat` goes back to the label it is in.
struct FrameScript {
  enum class Do : uint8_t { stop, jump, repeat, other };   // other = a script that this reader does not know
  Do what = Do::other;
  std::string label;                                       // of a jump
};
using FrameScripts = std::map<uint32_t, FrameScript>;      // frame (0-based, like the labels) -> script

struct Script {
  std::map<uint16_t, std::string> classes;                             // character id -> class, without its package
  std::map<std::string, std::map<std::string, Settings>> children;     // class -> child name -> settings
  std::map<std::string, FrameScripts> frames;                          // class -> its frames with a script
  const FrameScripts& frames_of(uint16_t char_id) const;               // empty if it has none (0 = the movie's root)
  // Settings of the child `name` inside the clip `char_id` (0 = the movie's root); nullptr if it has none.
  const Settings* of(uint16_t char_id, const std::string& name) const;
};
// Throws Error on malformed data. Names that the format stores as a number of the player's built-in list, and that are
// not in the short list known here, come out as "#<hex>".
Script load_script(const Package& pkg, const Movie& m);

}  // namespace pes::afp
