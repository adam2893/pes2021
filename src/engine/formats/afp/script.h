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

struct Script {
  std::map<uint16_t, std::string> classes;                             // character id -> class, without its package
  std::map<std::string, std::map<std::string, Settings>> children;     // class -> child name -> settings
  // Settings of the child `name` inside the clip `char_id` (0 = the movie's root); nullptr if it has none.
  const Settings* of(uint16_t char_id, const std::string& name) const;
};
// Throws Error on malformed data. Names that the format stores as a number of the player's built-in list, and that are
// not in the short list known here, come out as "#<hex>".
Script load_script(const Package& pkg, const Movie& m);

}  // namespace pes::afp
