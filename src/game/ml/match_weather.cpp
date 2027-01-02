#include "ml/match_weather.h"

#include <algorithm>
#include <iterator>

#include "ml/date.h"
#include "ml/match_exchange.h"
#include "ml/regulation_queries.h"

namespace pes::ml {
namespace {

using Weather = World::MatchWeather;

// The matches whose weather is fine whatever was drawn: those of some kinds of competition and of nations, some rounds of a knockout by their codes, and a
// league's first and last round.
bool always_fine(const World& w, const Match& m) {
  const int id = regulation_parent_or_self(w, m.reg);
  const World::RegWords* reg = reg_of(w, id);
  if (!reg) return true;
  const int kind = reg->kind;
  if ((kind >= 2 && kind <= 8) || kind == 48 || kind == 91 || kind == 97 || reg->w230 == 1) return true;
  constexpr int kSecondLeg = 1, kFinal = 0x35;
  if (reg->type == 3) return m.round == 0x2E ? m.rules.leg != kSecondLeg : m.round == 0x34 || m.round == kFinal;
  return reg->type == 1 && (m.round == 0 || m.round == filed_rounds(w, id) - 1);
}

}  // namespace

World::MatchWeather match_weather(const World& w, const MlTables& t, const Match& m, uint32_t date, int roll) {
  const WeatherTables& tables = t.competitions.weather;
  Weather out{.sky = Weather::fine, .strength = 2};
  const int ground = match_ground(w, m);
  if (tables.roofed.contains(ground) || always_fine(w, m)) return out;
  constexpr int kUsualPart = 2;
  const auto part = tables.part_of_league.find(first_league_regulation(w, m.home));
  const int at = part == tables.part_of_league.end() ? kUsualPart : part->second;
  const auto row = std::find_if(tables.rows.begin(), tables.rows.end(), [&](const WeatherTables::Row& r) {
    return r.part == at && std::find(r.months.begin(), r.months.end(), date_month(date)) != r.months.end();
  });
  if (row == tables.rows.end()) return out;
  int below = 0;
  for (size_t i = 0; i < row->shares.size(); ++i) {
    below += row->shares[i];
    if (roll >= below) continue;
    if (i == 0 || (i == 4 && !tables.snow.contains(ground))) return {.sky = Weather::fine, .strength = 0};
    return i == 4 ? Weather{.sky = Weather::snow, .strength = 2} : Weather{.sky = Weather::rain, .strength = uint8_t(i - 1)};
  }
  return out;
}

std::optional<bool> match_in_winter(const World& w, const Match& m, uint32_t date) {
  constexpr int kEurope = 0, kSouthAmerica = 1, kLikeEurope[] = {2, 3, 5};
  const int part = confederation_group(w, m.reg), month = int(date_month(date));
  if (part == kSouthAmerica) return month == 7 || month == 8 ? std::nullopt : std::optional(false);
  if (part != kEurope && std::find(std::begin(kLikeEurope), std::end(kLikeEurope), part) == std::end(kLikeEurope)) return false;
  return month <= 3 || month >= 10;
}

bool hour_is_fixed(const World& w, const Match& m) {
  const World::RegWords* reg = reg_of(w, m.reg);
  return !reg || (reg->kind >= 2 && reg->kind <= 4);
}

bool on_own_ground(const World& w, const Match& m) {
  const Team* host = w.team_of(m.home);
  return host && host->user && !match_venue_needed(w, m);
}

void keep_own_ground(World& w, const Match& m, World::OwnGround chosen) {
  if (on_own_ground(w, m)) w.own_ground = chosen;
}

}  // namespace pes::ml
