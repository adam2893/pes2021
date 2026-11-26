#include "scout/search_layers.h"

#include "scout/club_plan.h"

namespace pes::scout {

std::vector<uint32_t> layer_clubs(const ml::World& w, const ml::SearchLayerTables& t, int layer) {
  std::vector<uint32_t> out;
  const auto& row = t.rows[size_t(layer)];
  for (const ml::Team& tm : w.teams) {
    // shortcut: the game kind is the Master League's (9) and user == (+0x41D == 0) for a single-player career; revisit for other kinds.
    if (!agent_club(tm) || tm.user) continue;
    const int b = ranking_byte(w, tm.handle);
    if (b >= row[0] && b <= row[1]) out.push_back(tm.handle);
  }
  return out;
}

std::array<SearchLayer, 4> build_search_layers(const ml::World& w, const ml::SearchLayerTables& t, pes::competition::Xorshift128& rng) {
  std::array<SearchLayer, 4> out;
  for (int l = 0; l < 4; ++l) {
    out[size_t(l)].layer = l;
    out[size_t(l)].clubs = layer_clubs(w, t, l);
    pes::competition::shuffle_msvc(out[size_t(l)].clubs, rng);
  }
  return out;
}

}  // namespace pes::scout
