// The help of the original's "Game Plan": its lines, of which some open a list of further lines, some a text and three an explanation with the page itself.
// Numbers of texts only. Evidence: FINDINGS 2027-01-01 (the game plan's help).
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace pes::menu::plan_help {

struct Line {
  uint32_t title;
  uint32_t text = 0, more = 0;           // more: a second paragraph
  uint8_t first = 0, last = 0;           // the lines of its list
  bool list() const { return last != 0; }
};

// The lines that the pages open the help at.
enum Topic : size_t {
  all = 0, preset_tactics = 1, team_sheet = 2, player_settings = 3, support = 4, data = 5, styles = 7, skills = 8, abilities = 9,
  tutorial_presets = 11, tutorial_team_sheet = 12, tutorial_advanced = 13, advanced = 16, formation = 17, attack = 18, defence = 19, mark = 20, copy_preset = 21,
  select_position = 24, simple_menu = 27, simple_tactics = 34, simple_lineup = 35
};

inline constexpr std::array<Line, 38> kLines{{   // 0x14262D9F0
    {7077936, 0, 0, 1, 13}, {1048622, 0, 0, 14, 21}, {1048626, 0, 0, 22, 26}, {1048625, 13762620}, {3276825, 0, 0, 27, 30}, {4128772, 0, 0, 31, 32}, {1376290, 13762599},
    {1376350, 0, 0, 36, 37}, {1376321, 13762712}, {1376340, 13762727}, {1376334, 13762734}, {1048627}, {1048628}, {1048631},
    {1376314, 13762655}, {1376331, 13762708}, {1376342, 17236012}, {1376326, 13762619}, {1376338, 13762723}, {1376339, 13762724}, {1376295, 13762604}, {1376332, 13762714},
    {1376348, 13762700, 17236000}, {1376324, 13762702, 17236005}, {1376325, 13762601}, {1376294, 13762729}, {1376329, 13762740},
    {3932169, 0, 0, 33, 35}, {1376329, 13762706}, {1376335, 13762717}, {1376312, 13762653}, {1376336, 13762615}, {1376337, 13762718},
    {1048626, 0, 0, 22, 26}, {1376341, 13762716}, {1376329, 13762706}, {1376349, 13762741}, {1376293, 13762652}}};

// The lines of a list as a career shows them (0x14091B290): marking only with the opponent beside the plan, copying only while all
// three presets are used, one never.
inline std::vector<size_t> lines_of(size_t line, bool opponent, bool presets) {
  std::vector<size_t> out;
  for (size_t i = kLines[line].first; i <= kLines[line].last; ++i)
    if (i != simple_lineup && (i != mark || opponent) && (i != copy_preset || presets)) out.push_back(i);
  return out;
}

// The explanations with the page itself: 28 steps, one text each.
struct Steps { size_t first, last; };
inline constexpr Steps steps_of(size_t line) { return line == tutorial_presets ? Steps{0, 21} : line == tutorial_team_sheet ? Steps{22, 23} : Steps{25, 27}; }
inline constexpr std::array<uint32_t, 28> kStepTexts{   // 0x142627D20
    17235970, 17235971, 17235972, 17235973, 17235974, 17235975, 17235977, 17235979, 17235980, 17235981, 17235982, 17235984, 17235985, 17235986,
    17235987, 17235988, 17235989, 17235990, 17235991, 17235992, 17235993, 17235994, 17235996, 17235997, 17236015, 17236011, 17236008, 17236009};

}  // namespace pes::menu::plan_help
