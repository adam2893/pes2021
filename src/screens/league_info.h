// What the pages a league is chosen on tell about the one with the focus: its cups, and the two divisions it is one of.
#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace pes::screens {

struct LeagueInfo {
  struct Division { uint32_t competition = 0; std::string name; };   // competition: its emblem's number
  std::vector<uint32_t> cups;                         // emblems, six at most
  std::optional<std::array<Division, 2>> divisions;   // the upper and the lower one
};

inline constexpr size_t kLeagueInfoCups = 6;
inline constexpr uint32_t kLeagueInfoTitle = 45875211, kPromotionOn = 7077898, kPromotionOff = 7077899;   // texts of the game

}  // namespace pes::screens
