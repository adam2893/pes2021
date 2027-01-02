// The strips of the teams, and which two stand ready for a match. Evidence: FINDINGS 2027-01-02 (matches outside the career).
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <span>
#include <vector>

namespace pes::menu {

struct Strip {
  using Rgb = std::array<uint8_t, 3>;
  uint8_t order = 0;       // 0: the first, 1: the second, ...
  uint8_t pattern = 0;     // how much of it is in which of the two colours
  Rgb first{}, second{};
};

// UniColor.bin without its wrapping: by Team.bin id those of the players on the pitch, in their order; the goalkeepers' are left out.
std::map<uint32_t, std::vector<Strip>> team_strips(std::span<const uint8_t> file);
std::vector<Strip> usual_strips();   // of a team that the file does not have

// The places in both lists of two that can be told apart: the first such pair, or else the best one. `one_team`: it plays against itself.
std::array<size_t, 2> strips_apart(std::span<const Strip> home, std::span<const Strip> away, bool one_team);

// What both sides of a match can wear, and what they have chosen of it: home, away.
struct MatchStrips {
  std::array<std::vector<Strip>, 2> lists;
  std::array<size_t, 2> chosen{};
};

}  // namespace pes::menu
