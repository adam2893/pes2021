#include "scout/search_layers.h"

#include <algorithm>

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

std::array<SearchLayer, 4> reload_search_layers(const ml::World& w, const ml::SearchLayerTables& t, const std::array<SearchLayer, 4>& saved) {
  std::array<SearchLayer, 4> out;
  for (int l = 0; l < 4; ++l) {
    SearchLayer& layer = out[size_t(l)];
    const auto& row = t.rows[size_t(l)];
    layer.layer = l;
    layer.cursor = saved[size_t(l)].cursor;
    layer.set = saved[size_t(l)].set;
    for (const SearchLayer& from : saved)
      for (uint32_t club : from.clubs) {
        const int b = ranking_byte(w, club);
        if (b >= row[0] && b <= row[1]) layer.clubs.push_back(club);
      }
  }
  return out;
}

ClubBatch next_club_batch(SearchLayer& layer, const ml::SearchLayerTables& t, uint8_t difficulty, pes::competition::Xorshift128& rng) {
  ClubBatch out;
  out.set = layer.set;
  const uint32_t batch = t.rows[size_t(layer.layer)][std::min<size_t>(2u + difficulty, 6)];
  const uint32_t n = uint32_t(layer.clubs.size());
  const uint32_t end = std::min(n, layer.cursor + batch);
  for (; layer.cursor < end; ++layer.cursor) out.clubs.push_back(layer.clubs[layer.cursor]);
  if (layer.cursor >= n) {
    pes::competition::shuffle_msvc(layer.clubs, rng);
    if (++layer.set > 4) layer.set = 2;
    layer.cursor = 0;
  }
  return out;
}

}  // namespace pes::scout
