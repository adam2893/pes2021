#pragma once
// A text of the installed game with what fills its places: the number of the text (formats/strtab) and plain values. Whoever shows it writes the names.
#include <cstdint>
#include <vector>

namespace pes::ml {

struct TextValue {
  enum class Kind : uint8_t {
    None, Coach,   // the manager, or another one by his number in the files
    Player,        // a squad ref
    Team,          // a team handle
    Competition,   // a regulation
    Number, Money, Month, Date,
    Salary,        // a yearly one, shown as the career's settings have it
    Country,       // its number in the files
    Text,          // the number of another text; in the upper half the number that text names, if it has a place for one; it may be below 0
    Round,         // a competition and after it a text, in the upper half: the name of its round
    DaysOut,       // how long a player is out, in days
    Names,         // the number of a text whose place another text takes, that one's number in the upper half
    Group,         // a group of a competition, its regulation
  };
  Kind kind = Kind::None;
  uint64_t value = 0;
  bool operator==(const TextValue&) const = default;
};

struct TextLine {
  uint32_t text = 0;
  std::vector<TextValue> values;  // in the order of the text's places; a list of players is one place: Mail::players
  bool operator==(const TextLine&) const = default;
};

}  // namespace pes::ml
