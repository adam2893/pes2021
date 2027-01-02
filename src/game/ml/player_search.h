// "Advanced Search": which players of the career meet the conditions of the original's search page. Read from the Windows binary (FINDINGS 2026-12-30,
// Advanced Search: the 18 checks of 0x140EB59C0 over the conditions 0x1414D8E90 begins with). The conditions belong to the page: the original keeps them, and
// its three presets, only until another career is started or loaded, and never writes them into a save.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "ml/career_view.h"
#include "ml/ml_tables.h"
#include "ml/player_card.h"

namespace pes::ml::view {

enum class SearchMethod : uint8_t { all, any };                                       // "And", "Or"
enum class SpecialSearch : uint8_t { none, transfer_list, loan_list, free_agents, other, created };
struct SearchRange { int64_t low = 0, high = 0; bool operator==(const SearchRange&) const = default; };

inline constexpr SearchRange kSearchedHeights{100, 250}, kSearchedAges{15, 50}, kSearchedRatings{40, 109}, kSearchedMoney{0, 99'999'900'000};
inline constexpr size_t kPlayingStyles = 22, kPlayerSkills = 41, kTeamRoles = 23;     // the first style and the first role are "none"
inline constexpr size_t kSearchedName = 60;                                           // bytes

struct SearchConditions {
  std::string name;                                                                   // a part of what the lists call him
  uint32_t club = kNoTeam;
  std::optional<int> country;                                                         // of his nationality
  std::array<bool, 13> positions{};                                                   // by Position: he can play there
  SearchMethod positions_by = SearchMethod::all;
  std::optional<SearchRange> height, age, rating;
  std::optional<SearchRange> value, salary;                                           // as the career's settings show them
  std::array<std::optional<SearchRange>, size_t(Field::Count)> abilities;             // the values as the career keeps them
  size_t style = 0;                                                                   // of kPlayingStyles (style_key_text); 0: any
  std::array<int, 3> inspires{};                                                      // by Inspires: 1 or 2 stars, 0 any
  SearchMethod inspires_by = SearchMethod::all;
  std::array<bool, kPlayerSkills> skills{};                                           // by DevTables::skill_ids
  SearchMethod skills_by = SearchMethod::all;
  std::array<bool, kTeamRoles> roles{};                                               // one of them
  SpecialSearch special = SpecialSearch::none;

  bool operator==(const SearchConditions&) const = default;
};

// What the page keeps while the career is open. A preset without a name of the user's has "".
struct SearchMemory {
  struct Preset { std::string name; SearchConditions conditions; };
  SearchConditions now;
  std::array<Preset, 3> presets;
};

// The bounds between which an ability (by Field) can be asked for, as the career keeps the values, and what the page adds to show one (0x140B9BDA0).
struct AbilityBounds { SearchRange range; int shown_from = 0; };
AbilityBounds ability_bounds(Field f);
// One end of a range goes to `value`, within `bounds`; it takes the other one along when it passes it (0x140CDBDA0, 0x140DE18E0, 0x140CBD230).
void set_end(SearchRange& r, bool most, int64_t value, SearchRange bounds);

// In the order of the career's own numbers. name_of: what the lists call a player; asked for only when the name counts.
std::vector<uint32_t> search_players(const World& w, const MlTables& t, const SearchConditions& c,
                                     const std::function<std::string(uint32_t player)>& name_of);

// "Select Team": the clubs in the groups the original gives them, its leagues and then the clubs of a part of the world without one of their own.
struct ClubGroup {
  int key = -1;                                                                       // the files' entry list; the nations have 0 to 4, the classic teams 5
  int regulation = -1;                                                                // the league; -1: another group, its name is `text`
  bool league = false;                                                                // not the Asian champions' cup, which stands among them
  uint32_t text = 0;
  enum class Part : uint8_t { europe, latin_america, africa, asia } part = Part::europe;   // of the groups without a league
  std::optional<int> country;
  std::vector<uint32_t> clubs;                                                        // never empty
};
std::vector<ClubGroup> club_groups(const World& w, const MlTables& t);                // of a career: by the league its clubs are in
std::vector<ClubGroup> match_groups(const World& w, const MlTables& t);               // outside one: by the files' entry lists (World::entry_keys)
bool in_match_groups(int key);                                                        // whether match_groups or the classic teams are made from this list
std::vector<uint32_t> classic_teams(const World& w);
std::vector<uint32_t> listed_squad(const World& w, uint32_t club);                    // in the order of its line-up, the first eleven first
std::vector<uint32_t> best_of_country(const World& w, const MlTables& t, int country, size_t most);
// "Nationality/Region": the wheel's five parts by a country's confederation (Country.bin); none for one it leaves out.
inline constexpr size_t kWorldParts = 5;                                              // Europe, Africa, North & Central America, South America, Asia & Oceania
std::optional<size_t> world_part(int confederation);
uint32_t world_part_text(size_t part);
std::vector<uint32_t> national_teams(const World& w, size_t part);                    // of a part of the world, as the pages list them

uint32_t special_search_text(SpecialSearch s);                                        // a text of the game; that of free_agents takes the two words it is made of
// What the page says about an ability (by DevTables::ability_ids), a skill (by DevTables::skill_ids) and a team role.
uint32_t ability_help_text(size_t i);
uint32_t skill_help_text(size_t i);
uint32_t team_role_help_text(size_t role);
// The roles as the page lists them (0x14269DDE0).
inline constexpr std::array<uint8_t, 22> kListedRoles{1, 2, 6, 5, 3, 8, 20, 21, 22, 7, 10, 12, 4, 9, 11, 13, 15, 14, 17, 16, 18, 19};

}  // namespace pes::ml::view
