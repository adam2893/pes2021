#include "ml/venue_table.h"

#include "competition/club_ranking.h"

namespace pes::ml {

pes::competition::VenueData build_venue_table(const std::vector<uint8_t>& stadium, const std::vector<uint8_t>& weight,
                                              const std::optional<std::set<uint16_t>>& available) {
  constexpr size_t kStadium = 0x188, kWeight = 8, kMaxPairs = 500;
  pes::competition::VenueData v;
  for (size_t o = 0; o + kStadium <= stadium.size(); o += kStadium) {
    const uint16_t id = uint16_t(stadium[o + 4] | stadium[o + 5] << 8);
    // shortcut: the available-stadium set (0x1414FEB50) comes from an unread resource; nullopt keeps every row (52 of 52 on vanilla)
    if (!available || available->count(id)) v.stadiums.push_back(id);
  }
  pes::competition::msvc_sort(v.stadiums, [](uint16_t a, uint16_t b) { return a < b; });
  for (size_t o = 0; o + kWeight <= weight.size() && v.pairs.size() < kMaxPairs; o += kWeight)
    v.pairs.push_back({uint16_t(weight[o] | weight[o + 1] << 8), weight[o + 4], weight[o + 5] & 0x7F});
  return v;
}

}  // namespace pes::ml
