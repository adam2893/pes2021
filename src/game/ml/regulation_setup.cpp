#include "ml/regulation_setup.h"

#include <algorithm>
#include <set>

#include "competition/club_ranking.h"
#include "competition/season_select.h"
#include "ml/regulation_queries.h"

namespace pes::ml {

namespace {

uint32_t type_of(const Regulation& r) { return r.w308 >> 23 & 0x3F; }
constexpr size_t kMaxTeams = 48;  // +0x170 to +0x230

}  // namespace

void fill_entry_lists(std::vector<Regulation>& table, const competition::KickoffTable& kickoff, const std::map<int, std::vector<uint32_t>>& entry_keys,
                      const std::map<uint32_t, uint32_t>& handle) {
  // BuildEntryTables.
  auto append_key = [&](std::vector<uint32_t>& v, int key) {
    if (const auto it = entry_keys.find(key); it != entry_keys.end())
      for (uint32_t id : it->second) v.push_back(id >= 0x40000 ? 0xFFFFFFFFu : id << 14);
  };
  for (auto& r : table) {
    if (!(r.kind == 1 || r.kind == 5 || r.kind == 6) || !is_league_type(int(type_of(r)))) continue;
    const auto* row = kickoff.find(r.id);
    const int key = row ? row->key : 0x7B;
    if (key >= 0x7B) continue;
    r.teams.clear();  // SetTeamAt from slot 0, then the count is the list's
    append_key(r.teams, key);
    if (key == 0x1A) for (int k : {0xE, 0xD, 0x49, 0x4A}) append_key(r.teams, k);
    if (key == 0x1F) for (int k : {7, 0x32}) append_key(r.teams, k);
    // shortcut: Competition_Regulation_SetTeamAt is not read; no vanilla list is longer than the 48 slots, check it if one is
    if (r.teams.size() > kMaxTeams) r.teams.resize(kMaxTeams);
  }

  // MapAllTeams: types 1, 6 and 11 (0x1414CF7E0, mask 0x842) keep their list with career handles; every other list is cleared.
  for (auto& r : table) {
    const uint32_t t = type_of(r);
    if (!(t < 12 && (0x842u >> t & 1))) { r.teams.clear(); continue; }
    for (auto& h : r.teams)
      if (h != 0xFFFFFFFFu)
        if (const auto it = handle.find(h >> 14); it != handle.end()) h = it->second;
  }
  for (auto& r : table) r.w308 = (r.w308 & ~(0x7Fu << 16)) | uint32_t(r.teams.size() & 0x7F) << 16;
}

std::vector<Regulation> build_creation_regulations(const std::vector<Regulation>& load, const competition::KickoffTable& kickoff,
                                                   const std::map<int, std::vector<uint32_t>>& entry_keys,
                                                   const std::map<uint32_t, uint32_t>& handle, const RegulationRules& rules) {
  std::vector<Regulation> out;
  for (const auto& r : load)
    if (competition::ml_keeps_regulation(uint16_t(r.id), uint8_t(type_of(r)))) out.push_back(r);
  fill_entry_lists(out, kickoff, entry_keys, handle);

  // RebuildFromList.
  for (size_t i = 0; i < out.size(); ++i) {
    auto& r = out[i];
    const uint32_t t = type_of(r);
    const bool lead = (r.kind == 1 && r.parent == -1) || r.kind == 5 || r.kind == 6;
    if (lead && t == 32) continue;
    if (lead) r.w304 |= 0x100;
    if (!(t == 7 || t == 9 || t == 16 || t == 8 || t == 10 || t == 17)) continue;
    const auto* row = kickoff.find(r.id);
    if (!row) continue;
    const Regulation* link = nullptr;
    for (int id : row->links) {
      const auto* lr = kickoff.find(id);
      if (!lr) continue;
      const auto it = std::find_if(out.begin(), out.begin() + std::ptrdiff_t(i), [&](const Regulation& g) { return g.id == lr->id; });
      if (it == out.begin() + std::ptrdiff_t(i)) continue;
      if (type_of(*it) == 6) { link = &*it; break; }
    }
    if (!link || std::find(rules.no_link_types.begin(), rules.no_link_types.end(), t) != rules.no_link_types.end()) continue;
    const std::vector<uint32_t> add = link->teams;
    for (uint32_t h : add)
      if (r.teams.size() < kMaxTeams) r.teams.push_back(h);
    r.w304 |= 0x100;
  }

  for (auto& r : out) r.w308 = (r.w308 & ~(0x7Fu << 16)) | uint32_t(r.teams.size() & 0x7F) << 16;
  return out;
}

std::vector<uint32_t> club_record_order(const std::vector<Regulation>& setup, const std::map<int, std::vector<uint32_t>>& entry_keys,
                                        const std::vector<int>& extra_keys, const std::function<bool(uint32_t)>& keep, uint32_t user_id) {
  std::vector<uint32_t> order;
  std::set<uint32_t> held;  // base ids
  auto map = [&](uint32_t id) {
    if (keep(id) && held.insert(id & 0x23FFF).second) order.push_back(id);
  };
  for (const auto& r : setup) {
    const uint32_t t = type_of(r);
    if (!(t < 12 && (0x842u >> t & 1))) continue;
    for (uint32_t h : r.teams)
      if (h != 0xFFFFFFFFu) map(h >> 14);
  }
  if (user_id && std::find(order.begin(), order.end(), user_id) == order.end()) {  // BuildTeams 0x14126C8E3
    order.push_back(user_id);
    held.insert(user_id & 0x23FFF);
  }
  for (int k : extra_keys)
    if (const auto it = entry_keys.find(k); it != entry_keys.end())
      for (uint32_t id : it->second) map(id);
  return order;
}

void set_regulation_state(World& w, const std::vector<Regulation>& table) {
  w.regs.clear();
  w.reg_words.clear();
  w.reg_teams.clear();
  w.league_keys.clear();
  w.reg2_teams = 0;
  for (const auto& r : table) {
    const int b30a = int(r.w308 >> 16 & 0xFF);
    if (r.id == 2) w.reg2_teams = b30a;
    w.regs.push_back({r.id, b30a});
    w.reg_words[r.id] = {r.w300, r.w304, r.w30c, r.w308, r.parent, r.comp, r.kind, r.below, r.w230, r.w2f8, r.next};
    if (!r.teams.empty()) w.reg_teams[r.id] = r.teams;
    if (is_league_type(int(type_of(r)))) w.league_keys.push_back({r.link != -1 ? r.link : r.id, r.teams});
  }
}

std::vector<std::pair<uint32_t, uint32_t>> build_nation_ranking(const std::vector<std::pair<uint32_t, uint32_t>>& nations) {
  std::vector<competition::ClubStrength> cs;
  for (const auto& [h, s] : nations) cs.push_back({h, s});
  std::vector<std::pair<uint32_t, uint32_t>> out;
  for (uint32_t h : competition::rank_clubs(cs)) out.push_back({h, uint32_t(out.size() + 1)});
  return out;
}

}  // namespace pes::ml
