#include "team/tactics.h"

namespace pes::team {

TacticBlock first_block() {
  constexpr std::array<uint8_t, 11> kCodes = {0, 1, 1, 3, 2, 4, 4, 7, 6, 8, 12};
  constexpr std::array<std::array<uint8_t, 2>, 11> kPlaces = {
      {{3, 52}, {10, 63}, {10, 41}, {12, 89}, {12, 15}, {18, 64}, {18, 40}, {30, 86}, {30, 18}, {32, 52}, {43, 52}}};
  TacticBlock b;
  for (size_t f = 0; f < TacticBlock::kFormations; ++f)
    for (size_t s = 0; s < kCodes.size(); ++s) b.set_slot(f, s, kCodes[s], kPlaces[s][0], kPlaces[s][1]);
  for (size_t i = 0; i < TacticBlock::kSliders; ++i) b.slider(i) = i == 1 || i == 4 ? 2 : 5;
  std::fill_n(b.bytes.begin() + 0x91, 11, uint8_t{0xFF});
  return b;
}

bool option_allowed(const TacticBlock& block, uint8_t code) {
  const auto count = [&](size_t formation, auto is) {
    const auto p = block.positions(formation);
    return std::count_if(p.begin(), p.end(), is);
  };
  const auto wide = [](uint8_t p) { return p == 6 || p == 7 || p == 9 || p == 10; };
  if (code == 3 || code == 4) return count(1, [](uint8_t p) { return p == 2 || p == 3; }) > 0;
  if (code == 9) return count(1, wide) > 0;
  if (code == 16) return count(2, wide) > 0 && count(2, [](uint8_t p) { return p >= 1 && p <= 3; }) < 5;
  return true;
}

}  // namespace pes::team
