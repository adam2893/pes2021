// What a career's records are called: names from the user's own game files, and the game's texts with their values filled in.
// Nothing is kept here of the files' content beyond the running program.
#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "formats/strtab/strtab.h"
#include "ml/career_texts.h"
#include "ml/career_view.h"
#include "vfs/vfs.h"

namespace pes::platform {

std::string date_text(pes::ml::view::Day day);  // "2021-08-31", "-" for none
std::string date_text(uint32_t date);
std::string grouped(int64_t number);       // "184,075,000"
std::string money_text(int64_t hundreds);  // the game's money counts in units of 100: "1,234,500"

class CareerNames {
 public:
  // language: the folder of the game's texts ("eng", "use", ...). Throws when a file is missing.
  CareerNames(const pes::vfs::Vfs& vfs, const std::string& language);

  std::string player(const pes::ml::World& w, uint32_t index) const;
  std::string player_by_id(uint32_t id) const;  // Player.bin id; a manager is one too
  std::string listed_player(const pes::ml::World& w, uint32_t index) const;  // as the original's menus and lists write him: "M. VLAP"
  std::string listed_player_by_id(uint32_t id) const;
  bool knows_player(uint32_t id) const { return players_.count(id) != 0; }
  std::string team(uint32_t handle) const;
  std::string competition(int reg) const;
  std::string country(int id) const;
  struct Country { int id = 0, confederation = 0; };
  const std::vector<Country>& countries() const { return country_list_; }   // in the original's order
  std::string stadium(int id) const;
  struct Coach { std::string name; int country = 0; };   // a manager by his number in the files
  Coach coach(uint32_t id) const;
  uint32_t competition_picture(int reg) const;  // the number its emblem has; 0 = none
  // The name of the whole competition that a phase ("Regular Season") belongs to: that of its first regulation.
  std::string whole_competition(int reg) const;
  // A text of the game by its number with its places filled; "" for a number it does not have.
  std::string days_out(int days) const;   // 0x14150F630, how long a player is out: days, whole weeks, or months of 31 days, rounded; nothing for 0
  std::string text(uint32_t number, const std::vector<std::string>& values = {}) const;
  // An amount of the game (units of 100) as its pages and letters write it, in the career's currency: "¥ 184,075,000"; with a sign what comes in or goes out:
  // "¥ +925,000", "¥ +0".
  std::string amount(const pes::ml::World& w, int64_t hundreds) const;
  std::string signed_amount(const pes::ml::World& w, int64_t hundreds) const;
  std::string money_sign(const pes::ml::World& w) const;   // "¥"
  // The clubs whose number is `part` or whose name contains it, by name; one that is called exactly so stands alone.
  std::vector<std::pair<uint32_t, std::string>> find_clubs(const std::string& part) const;

  // A text of the game with its values; `players`: what a place for several players lists. manager: his name.
  std::string line(const pes::ml::World& w, const pes::ml::TextLine& l, const std::string& manager, const std::vector<uint64_t>& players = {}) const;

 private:
  std::optional<std::string> game_text(uint32_t number) const;   // with the names of the four cups that a text may hold a code for (0x11, "n", "a" to "d")
  std::string value(const pes::ml::World& w, const pes::ml::TextValue& v, const std::string& manager, const std::vector<uint64_t>& players) const;
  std::unordered_map<uint32_t, std::string> players_, listed_players_, teams_, competitions_, countries_;
  std::unordered_map<uint32_t, uint32_t> competition_pictures_;
  std::unordered_map<uint32_t, Coach> coaches_;
  std::array<std::string, 4> cups_;
  std::vector<Country> country_list_;
  std::map<int, std::string> stadiums_;
  std::vector<std::pair<uint32_t, std::string>> clubs_;
  pes::strtab::TextTable texts_;
};

// `text` with its places filled: "%s" and "%d" take the values in order, "%2$s|" the second (the bar ends the place); "%02d" and "%2$02d|" fill up to
// that width; "%%" is a percent sign. A place
// without a value stays empty.
std::string fill_places(std::string_view text, const std::vector<std::string>& values);
// A name (UTF-8) as a person types it: small letters, Latin letters without their accents ("FÁBIO" and "fabio" are the same).
std::string fold_name(std::string_view name);

}  // namespace pes::platform
