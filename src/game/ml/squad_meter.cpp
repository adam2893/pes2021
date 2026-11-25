#include "ml/squad_meter.h"

#include <algorithm>

#include "competition/league_order.h"
#include "ml/player_event.h"
#include "team/rating.h"

namespace pes::ml {
namespace {

std::array<int32_t, pes::team::kGetters> getters(const World& w, uint32_t i) {
  std::array<int32_t, pes::team::kGetters> g{};
  std::copy_n(w.dev[i].f.begin(), g.size(), g.begin());
  return g;
}

}  // namespace

bool is_club_icon(const MlTables& t, uint32_t team_handle, uint32_t player_id) {
  const int player = int(player_id & 0x8FFBFFFFu);  // Player_IdBaseMask, then Player_IdClearBit18
  const int team = team_handle == pes::competition::kInvalidTeamHandle ? 0x7FFF : int(team_handle >> 14 & 0x23FFF);  // Team_IdFromHandle
  return std::any_of(t.club_icons.begin(), t.club_icons.end(), [&](const MlTables::ClubIcon& c) { return c.team == team && c.player == player; });
}

float team_importance(const World& w, const MlTables& t, uint32_t player, const Team& team, const std::array<uint8_t, 11>& positions) {
  if (player >= w.players.size() || !w.team_of(team.handle)) return 5.0f;
  struct Entry { int pos; uint32_t value; };
  std::vector<Entry> e;
  const auto g = getters(w, player);
  for (uint8_t pos : positions)
    if (pes::team::position_flag(g, pos) != 0) e.push_back({int(pos), 0});
  if (e.empty()) return 3.0f;
  for (Entry& x : e) {
    const uint32_t own = uint32_t(pes::team::position_rating(g, t.rating, x.pos, 2)) & 0xFF;
    uint32_t rank = 1;
    for (uint32_t o : team.roster) {
      if (o == player || o >= w.players.size()) continue;
      const auto go = getters(w, o);
      if (pes::team::position_flag(go, x.pos) != 0 && (uint32_t(pes::team::position_rating(go, t.rating, x.pos, 2)) & 0xFF) > own) ++rank;
    }
    x.value = rank * 100;
  }
  std::stable_sort(e.begin(), e.end(), [](const Entry& a, const Entry& b) { return a.pos < b.pos; });
  // Repeated positions: in place, as the game (an entry marked 0xD is then what the next one compares with).
  uint32_t lowest = 10000, same = 1;
  for (size_t k = 0; k < e.size(); ++k) {
    if (k == 0) {
      same = 1;
      lowest = std::min(lowest, e[0].value);
    } else if (e[k].pos == e[k - 1].pos) {
      ++same;
      e[k - 1].value /= same;
      e[k].pos = 0xD;
      lowest = std::min(lowest, e[k - 1].value);
    } else {
      same = 1;
      lowest = std::min(lowest, e[k].value);
    }
  }
  const auto at_lowest = uint32_t(std::count_if(e.begin(), e.end(), [&](const Entry& x) { return x.pos != 0xD && x.value == lowest; }));
  float f = float(lowest) / 100.0f;
  if (at_lowest >= 2) {
    f = f / float(at_lowest);
    if (lowest > 100) f = f + (float(lowest) / 100.0f - 1.0f);
  }
  if (uint32_t(int64_t(f * 10.0f)) > 29) f = 3.0f;
  return f;
}

std::vector<bool> creation_icon_phases(const World& w, const MlTables& t, const std::vector<PlayerFile>& files) {
  std::vector<uint32_t> last(w.players.size(), pes::competition::kInvalidTeamHandle);
  for (const Team& tm : w.teams)  // the pass's teams: valid handle, not an exhibition side (kind 0x7B), +0x420 bits 26-28 clear
    if (tm.handle != pes::competition::kInvalidTeamHandle && tm.kind != 0x7B && !tm.non_club)
      for (uint32_t i : tm.roster)
        if (i < last.size()) last[i] = tm.handle;
  std::vector<bool> out(w.players.size());
  for (size_t i = 0; i < out.size(); ++i)
    out[i] = !files[i].phase_19 && last[i] != pes::competition::kInvalidTeamHandle && is_club_icon(t, last[i], w.players[i].id30);
  return out;
}

int meter_value(const World& w, const MlTables& t, const std::vector<bool>& icon_phase, uint32_t i,
                const Team& user, const std::array<uint8_t, 11>& user_positions) {
  const Player& p = w.players[i];
  if (icon_phase[i] || (p.home_club >> 14) == (user.handle >> 14)) return 20;
  const int cls = age_curve_class(t.pe, w.dev[i].f[0], p.age, p.age_adj);
  const bool important = int(team_importance(w, t, i, user, user_positions) * 100.0f) > 100;
  return std::min(cls == 0 ? (important ? 40 : 60) : cls == 1 ? (important ? 30 : 50) : 30, 100);
}

std::map<uint32_t, int> creation_squad_meter(const World& w, const MlTables& t, const std::vector<bool>& icon_phase, const std::array<uint8_t, 11>& user_positions) {
  std::map<uint32_t, int> meter;
  if (const Team* user = w.user_team())
    for (uint32_t i : user->roster)
      if (i < w.players.size()) meter[i] = meter_value(w, t, icon_phase, i, *user, user_positions);
  return meter;
}

void update_meter_after_returns(World& w, const MlTables& t, const std::vector<bool>& icon_phase,
                                const std::vector<uint32_t>& user_before, const std::array<uint8_t, 11>& user_positions) {
  const Team* user = w.user_team();
  if (!user) return;
  auto holds = [](const std::vector<uint32_t>& r, uint32_t i) { return std::find(r.begin(), r.end(), i) != r.end(); };
  for (uint32_t i : user_before)
    if (!holds(user->roster, i)) w.squad_meter.erase(i);
  for (uint32_t i : user->roster)
    if (i < w.players.size() && !holds(user_before, i)) w.squad_meter[i] = meter_value(w, t, icon_phase, i, *user, user_positions);
}

}  // namespace pes::ml
