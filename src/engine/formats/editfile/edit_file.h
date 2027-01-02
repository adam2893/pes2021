// The original's edit file (EDIT00000000 in its folder of saves): what was changed in the menu "Edit". Read only; ours is never written in this form.
// Two steps: open() takes off the encryption that all saves of the original have, EditFile::read() finds the lists in the contents. The container follows
// the description of pes21-ml-editor (MIT or Apache-2.0, see CREDITS.md), written from it, not copied. The lists and fields were read in the game's
// program and checked against two real files (FINDINGS 2027-01-03).
// Players and kits stand in the file once they were edited; of the other lists it holds every record from the day it is made.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

namespace pes::editfile {

struct Error : std::runtime_error {
  using std::runtime_error::runtime_error;
};

using Key = std::array<uint8_t, 64>;

struct Container {
  std::string kind, game;  // "EDIT", "eFootball PES 2021 SEASON UPDATE"
  std::vector<uint8_t> description, picture, contents, serial;
};
// Throws Error for a file that is no save of the game, is cut short, or belongs to another key.
Container open(std::span<const uint8_t> file, const Key& key);

// One number of a record: its place in bits from the start, and the bounds outside of which the game does not take it.
struct Field {
  uint16_t bit;
  uint8_t width;
  uint8_t least;
  uint32_t most;
};

enum class List : uint8_t { players, teams, managers, competitions, stadiums, kits, squads, plans };
inline constexpr size_t kLists = 8;

// Numbers of fields whose meaning is known. The others keep the game's number.
namespace player_field {
inline constexpr size_t id = 0, settings_edited = 2, nationality = 12, age = 13, position = 14, foot = 15, height = 16, weight = 17, abilities = 18, style = 64;
}
// The number under which the game's own player record answers for the same value (pesdb::player_getters and the skills from 64 on); -1 when there is none
// or it is not known. The playing style is stored under a code of the file: see player_style.
int player_record_field(size_t field);
uint32_t player_style(uint32_t code);  // 0 for a code that is not known
namespace team_field { inline constexpr size_t id = 0, stadium = 16, country = 30, manager = 37; }
namespace manager_field { inline constexpr size_t id = 0, made_new = 8, country = 9; }

class Record {
 public:
  Record(List list, std::span<const uint8_t> bytes) : list_(list), bytes_(bytes) {}
  // nullopt when the value lies outside its bounds. Throws Error for a field the list does not have.
  std::optional<uint32_t> value(size_t field) const;
  // Players: full name, name on the shirt, third name. Teams: name, short name. Managers, stadiums: name. Competitions: six forms of the name.
  std::string text(size_t which) const;
  std::span<const uint8_t> bytes() const { return bytes_; }

 private:
  List list_;
  std::span<const uint8_t> bytes_;
};
std::span<const Field> fields(List list);  // empty for kits, squads and plans

struct Squad {
  static constexpr size_t kPlaces = 40;
  uint32_t team = 0;
  std::array<uint32_t, kPlaces> players{};  // 0 = nobody
  std::array<uint16_t, kPlaces> shirts{};
  std::array<uint8_t, kPlaces> marks{};     // one bit each; its meaning is not known, 0 in all real records
};
struct Plan {
  uint32_t team = 0;
  std::array<std::span<const uint8_t>, 3> tactics;  // 160 bytes each, the form of team::TacticBlock
  std::array<uint8_t, Squad::kPlaces> order{};      // of the places of the squad
  std::array<uint8_t, 6> takers{};
  uint8_t captain = 0;                              // place in the squad
};
struct League {
  int competition = 0;  // number of the league; 0 = one of the three lists of teams without a league
  std::vector<uint32_t> teams;
};

class EditFile {
 public:
  // Takes Container::contents. Throws Error when its size, its version or a count does not fit.
  static EditFile read(std::vector<uint8_t> contents);
  size_t count(List list) const;
  Record record(List list, size_t i) const;  // i below count(list)
  Squad squad(size_t i) const;
  Plan plan(size_t i) const;
  std::vector<League> leagues() const;  // the 27 leagues, then the lists of other teams of Europe, of South America, and a third one

 private:
  std::vector<uint8_t> contents_;
};

}  // namespace pes::editfile
