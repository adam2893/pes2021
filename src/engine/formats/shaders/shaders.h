// The original's shaders and the tables that say which material uses which: containers of compiled Direct3D 11 programs (.fsop) and, beside them, tables in the
// form of Lua text (_dx11.lua). Format note: docs/formats/shaders.md. Checked on all files of the game (tests/engine/shaders_golden_test.cpp).
#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "formats/fmdl/fmdl.h"

namespace pes::shaders {

struct Error : std::runtime_error {
  using std::runtime_error::runtime_error;
};

using Code = std::vector<uint8_t>;  // a DXBC file
struct Program {
  Code vertex, pixel;
};
// Adds the programs of a container; names in small letters, as they are compared. A name that is there already stays.
void read_programs(std::span<const uint8_t> file, std::map<std::string, Program>& programs);

// What a compiled program asks for. Numbers are Direct3D's: of a semantic's register, of a slot.
struct Input { std::string semantic; uint32_t index = 0, place = 0; bool whole = false; uint8_t parts = 15; };  // whole: integers; parts: which of its four numbers, as bits
enum class Shape { flat, layers, cube, solid, other };
struct Slots {
  std::vector<uint32_t> textures, samplers, constants, buffers;  // ascending; buffers: structured ones
  std::vector<Shape> shapes;                                     // of the textures
};
struct Needs { std::vector<Input> inputs, outputs; Slots slots; };
Needs needs(std::span<const uint8_t> code);

// How the materials of one technique hand over their numbers and pictures.
struct Technique {
  std::vector<std::string> parameters;  // four numbers each
  std::vector<uint8_t> places;          // for each number the pixel program reads (block 4, rows of four): which parameter * 4 + which of its numbers
  std::vector<std::string> textures;    // roles, in the order of the slots
};
struct Exchange {                       // a technique gives way to a plainer one when some of its parameters are not used
  struct Test { std::string parameter; size_t number = 0; float value = 0; };
  std::vector<Test> tests;                                // bit n of the key: test n holds
  std::vector<std::pair<uint32_t, std::string>> instead;  // key, technique
};
struct Tables {
  std::map<std::string, Technique> techniques;
  std::map<std::pair<std::string, std::string>, std::string> programs;  // technique and pass (Deferred, Deferred_Decal, Forward, ShadowMap, Deferred_Depth) to program, in small letters
  std::map<std::string, Exchange> exchanges;

  // The technique a material really uses.
  const std::string& used(const fmdl::Material& material) const;
  const std::string* program(const std::string& technique, const std::string& pass) const;  // null when the technique is not drawn in that pass
};
// Adds what a table file says. Throws Error on text of another form.
void read_tables(std::string_view text, Tables& tables);

// The numbers of a material in the order its pixel program reads them: a whole number of rows of four, at most 32 rows.
std::vector<float> numbers(const Technique& technique, const fmdl::Material& material);

}  // namespace pes::shaders
