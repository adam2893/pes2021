// The weather of the manager's next match, drawn on the way into its day (ML_UserMatch_WeatherRoll 0x14154F670 and the season 0x14154F4F0, both read
// 2 January 2027). Evidence: FINDINGS 2027-01-02 (matches outside the career).
#pragma once
#include <cstdint>
#include <optional>

#include "ml/ml_day.h"
#include "ml/ml_tables.h"

namespace pes::ml {

// `roll`: 0 to 99. What the tables do not say (no game data) is fine weather.
World::MatchWeather match_weather(const World& w, const MlTables& t, const Match& m, uint32_t date, int roll);

// Whether the day's season is winter. Empty: a South American July or August, where a number from 0 to 8 decides; below kWintersOfNine it is.
std::optional<bool> match_in_winter(const World& w, const Match& m, uint32_t date);
inline constexpr uint32_t kSouthernWinters = 9, kWintersOfNine = 4;

// The page "Stadium" of his match (0x140AB8500). Day or night is fixed in competitions of the kinds 2 to 4 (0x14154F8F0); grass and pitch are his to choose
// at home, unless the match is on neutral ground, and the next home match begins with them (0x140C4F0F0).
bool hour_is_fixed(const World& w, const Match& m);
bool on_own_ground(const World& w, const Match& m);
void keep_own_ground(World& w, const Match& m, World::OwnGround chosen);

}  // namespace pes::ml
