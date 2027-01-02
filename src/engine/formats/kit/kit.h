// How a team's shirt is made up: which collar, sleeves and shorts it has, and where name and numbers stand on it. The game keeps one record for each kit in
// UniformParameter.bin. Layout, and how the original turns the small numbers into places: docs/formats/kit.md.
#pragma once
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace pes::kit {

enum class SleeveKind { short_one, long_one, half, inner };  // inner: a short sleeve with the long one of a shirt below it
struct Sleeve { SleeveKind kind = SleeveKind::short_one; int number = 1; };

struct Number { float size = 1, x = 0.5f, y = 0.5f; };
struct Name { float y = 0.8f, size = 1, stretch = 1; int shape = 0; };  // shape: 0 straight, 1 to 3 bent more and more, above: none is printed

struct Colour { uint8_t red = 0, green = 0, blue = 0; };
struct Layer { std::string picture; Colour colour; };  // a white picture of the folder uniform/edit, shown in this colour where it is opaque
struct Paint {
  std::vector<Layer> cloth;           // from the lowest to the highest: shirt, shorts, socks, collar; each begins with its whole area
  Layer back, chest, leg, name;       // digits and letters
};

struct Kit {
  Sleeve short_sleeve, long_sleeve;
  int short_collar = 1, long_collar = 1, shorts = 1, pattern = 0;
  bool tight = false;
  bool two_digits = false;            // 7 is printed as 07
  float spacing = 0;                  // between the digits, 0 to 1
  Number back, chest, leg;            // of the back only size and y count
  Name name;
  std::optional<Paint> paint;         // painted from patterns; the names below are then empty
  std::string colours, back_file, chest_file, leg_file, name_file;  // names of textures, without an ending; empty: none
};

// A kit with textures of its own (120 bytes) or one that is painted from patterns and colours (96 bytes). Nothing for any other length.
std::optional<Kit> parse(std::span<const uint8_t> record);

// UniformParameter.bin: all records by name, such as "101_DEF_1st_realUni.bin". Throws std::runtime_error when it is damaged.
class Records {
 public:
  explicit Records(std::vector<uint8_t> bytes);
  std::span<const uint8_t> find(std::string_view name) const;  // empty: there is none
  const std::map<std::string, std::span<const uint8_t>, std::less<>>& all() const { return by_name_; }

 private:
  std::vector<uint8_t> bytes_;
  std::map<std::string, std::span<const uint8_t>, std::less<>> by_name_;
};

}  // namespace pes::kit
