#include "ml/national_squads.h"

#include <algorithm>
#include <array>

#include "competition/club_ranking.h"
#include "match/match_day.h"
#include "ml/squad.h"

namespace pes::ml {

namespace {

constexpr uint32_t kNone = UINT32_MAX;

std::array<int32_t, pes::team::kGetters> getters(const World& w, uint32_t idx) {
  std::array<int32_t, pes::team::kGetters> g;
  std::copy_n(w.dev[idx].f.begin(), g.size(), g.begin());
  return g;
}

// FUN_1413179A0: one pass over the slots (raw position per slot), filling `ref` (player index per slot, kNone = empty).
void select(const World& w, const pes::team::RatingTables& t, const std::vector<uint32_t>& cand, const std::array<int, 23>& pos,
            std::array<uint32_t, 23>& ref, int mode) {
  auto used = [&](uint32_t idx) { return std::find(ref.begin(), ref.end(), idx) != ref.end(); };
  for (size_t s = 0; s < ref.size(); ++s) {
    uint32_t best = kNone;
    int best_r = 0;
    for (uint32_t idx : cand) {
      const Player& p = w.players[idx];
      const auto g = getters(w, idx);
      if (mode <= 2) {
        const bool ok = (p.w13c & 0xF) != 4 && !(p.w13c >> 26 & 1) && p.days_out == 0 && std::min(w.dev[idx].f[0x30], 7) != 0;
        if (!ok) continue;
      }
      if (used(idx)) continue;
      if (mode < 3 && pes::team::position_flag(g, pos[s]) == 0) continue;
      const int r = pes::team::position_rating(g, t, pos[s], 2) & 0xFF;
      if (best == kNone || best_r < r) { best = idx; best_r = r; }
    }
    if (best != kNone && !used(best)) ref[s] = best;
  }
}

}  // namespace

NationalSquads pick_national_squads(World& w, const pes::team::RatingTables& t, const std::map<uint32_t, uint8_t>& load_captains) {
  NationalSquads out;
  for (Team& team : w.teams) {
    if (!team.national) continue;
    ++out.teams;
    std::vector<uint32_t> cand;
    for (uint32_t i = 0; i < w.players.size(); ++i) {
      const uint32_t state = w.players[i].w13c & 0xF;
      if (state != 5 && state != 6 && int(w.players[i].f144) == team.country) cand.push_back(i);
    }
    std::array<int, 23> pos{};
    for (size_t k = 0; k < 11; ++k) pos[k] = pos[11 + k] = team.pos[k];
    pos[22] = 0;
    std::array<uint32_t, 23> ref;
    ref.fill(kNone);
    select(w, t, cand, pos, ref, 2);
    if (std::count(ref.begin(), ref.end(), kNone)) {
      ++out.mode3;
      select(w, t, cand, pos, ref, 3);
      if (std::count(ref.begin(), ref.end(), kNone)) ++out.short_squads;
    }
    team.roster.clear();
    auto& numbers = out.numbers[team.handle];
    for (size_t s = 0; s < ref.size(); ++s)
      if (ref[s] != kNone) {
        team.roster.push_back(ref[s]);
        numbers.push_back(uint16_t(s + 1));
      }
    // Team_AutoSelectLineup mode 3 (cap 0x17), then Lineup_FinaliseA from the load's captain index (formation +0x251, not reset by the pick)
    team.slots.fill(squad_detail::kEmpty);
    const auto c = load_captains.find(team.handle);
    team.captain = c == load_captains.end() ? squad_detail::kEmpty : c->second;
    if (team.roster.empty()) { team.captain = squad_detail::kEmpty; continue; }
    const auto sim = sim_team(w, team);
    const auto s = pes::match::auto_lineup_slots(sim, t, 0x17);
    for (size_t k = 0; k < 40; ++k) team.slots[k] = s[k] < 0 ? squad_detail::kEmpty : uint8_t(s[k]);
    const int cap = pes::match::lineup_captain(sim, s, team.captain == squad_detail::kEmpty ? -1 : int(team.captain));
    team.captain = cap < 0 ? squad_detail::kEmpty : uint8_t(cap);
  }
  return out;
}

std::vector<std::pair<uint32_t, uint32_t>> national_strengths(const World& w, const pes::team::RatingTables& t) {
  std::vector<std::pair<uint32_t, uint32_t>> out;
  for (const Team& team : w.teams) {
    if (!team.national) continue;
    std::vector<uint8_t> v;
    for (uint32_t idx : team.roster)
      v.push_back(uint8_t((pes::team::player_rating(getters(w, idx), t) & 0xFF) + std::min(w.dev[idx].f[0x30], 7)));
    out.push_back({team.handle, pes::competition::club_strength(v)});
  }
  return out;
}

}  // namespace pes::ml
