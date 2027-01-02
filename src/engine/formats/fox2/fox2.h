// FOX2 scene files (Fox Engine, format 53): what stands where in a stadium, its lamps, and the settings of its light. A list of entities with named properties.
// Format note: docs/formats/fox2.md. Checked on every stadium of the game (tests/engine/stadium_golden_test.cpp).
#pragma once
#include <array>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace pes::fox2 {

struct Error : std::runtime_error {
  using std::runtime_error::runtime_error;
};

// One value. Which member counts follows from the property: numbers and switches `number`, texts and paths `text`, points, turns and colours `four`,
// a pointer to another entity `entity`. A text the file does not spell out is empty. A link to an entity of another file has that file in `text`.
struct Value {
  double number = 0;
  std::string text;
  std::array<float, 4> four{};
  uint64_t entity = 0;  // 0: none
  std::string key;      // in a map
};
struct Property {
  std::string name;
  std::vector<Value> values;
};
struct Entity {
  std::string type;     // the class, e.g. StadiumModel
  uint64_t address = 0; // by which others point at it
  std::vector<Property> properties;

  const Property* find(std::string_view name) const;
  // The first value of a property; an empty one when it is not there.
  const Value& operator[](std::string_view name) const;
};
struct File {
  std::vector<Entity> entities;
  const Entity* at(uint64_t address) const;  // null when there is none
};

// Throws Error on anything out of range or unknown.
File parse(std::span<const uint8_t> file);

}  // namespace pes::fox2
