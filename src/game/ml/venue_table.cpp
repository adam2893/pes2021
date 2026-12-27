#include "ml/venue_table.h"

#include "competition/club_ranking.h"

namespace pes::ml {

namespace {
constexpr size_t kStadium = 0x188;
}

std::map<int, uint32_t> ground_capacities(const std::vector<uint8_t>& stadium) {
  std::map<int, uint32_t> seats;
  for (size_t o = 0; o + kStadium <= stadium.size(); o += kStadium)
    seats[stadium[o + 4] | stadium[o + 5] << 8] = stadium[o] | uint32_t(stadium[o + 1]) << 8 | uint32_t(stadium[o + 2] & 0xF) << 16;
  return seats;
}

pes::competition::VenueData build_venue_table(const std::vector<uint8_t>& stadium, const std::vector<uint8_t>& weight,
                                              const std::optional<std::set<uint16_t>>& available) {
  constexpr size_t kWeight = 8, kMaxPairs = 500;
  pes::competition::VenueData v;
  for (size_t o = 0; o + kStadium <= stadium.size(); o += kStadium) {
    const uint16_t id = uint16_t(stadium[o + 4] | stadium[o + 5] << 8);
    // `available`: the Stadium_BuildAvailableSet (0x1414FEB50) set from common/etc/data_st_list.bin (platform::stadium_list); nullopt keeps every row
    if (!available || available->count(id)) v.stadiums.push_back(id);
  }
  pes::competition::msvc_sort(v.stadiums, [](uint16_t a, uint16_t b) { return a < b; });
  for (size_t o = 0; o + kWeight <= weight.size() && v.pairs.size() < kMaxPairs; o += kWeight)
    v.pairs.push_back({uint16_t(weight[o] | weight[o + 1] << 8), weight[o + 4], weight[o + 5] & 0x7F});
  return v;
}

}  // namespace pes::ml
