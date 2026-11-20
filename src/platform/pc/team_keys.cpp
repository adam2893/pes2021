#include "pc/team_keys.h"

#include <algorithm>
#include <set>
#include <stdexcept>
#include <unordered_map>
#include <vector>

#include "formats/pesdb/pesdb.h"
#include "pc/exe_tables.h"
#include "team/ml_squads.h"
#include "competition/club_ranking.h"

namespace pes::platform {

// shortcut: ML team set = Team.bin minus the 10 teams absent from the probe 22 dump (659 teams); upgrade when the
// ML team-map code is read
static const std::set<uint32_t> kNotMl = {140, 2469, 2696, 2703, 2704, 65831, 65846, 69630, 70709, 70931};

std::map<uint32_t, uint8_t> compute_team_keys(const pes::vfs::Vfs& vfs, const std::string& exe, size_t* over_cap, uint32_t ml_date) {
  const auto tables = read_rating_tables(exe);
  if (!tables.complete()) throw std::runtime_error("rating tables unreadable from " + exe);
  const auto pb = vfs.read("common/etc/pesdb/Player.bin");
  const auto ab = vfs.read("common/etc/pesdb/PlayerAssignment.bin");
  const auto players = pesdb::parse_players(pb.data(), pb.size());
  const auto rows = pesdb::parse_assignments(ab.data(), ab.size());
  std::unordered_map<uint32_t, uint8_t> rating;
  for (const auto& p : players)
    rating[p.id] = uint8_t(pes::team::player_rating(pesdb::player_getters(p), tables));  // truncated to a byte as the exe does
  std::map<uint32_t, std::vector<uint32_t>> ids;
  for (const auto& r : rows) ids[r.team_id].push_back(r.player_id);
  if (ml_date) {
    pes::team::MlInput in;
    in.rosters = std::move(ids);
    in.ml_date = ml_date;
    for (const auto& p : players) in.players.push_back({p.id, p.loan_owner, p.loan_end, rating[p.id]});
    const auto tb = vfs.read("common/etc/pesdb/Team.bin");
    std::set<uint32_t> ml;
    for (const auto& t : pesdb::parse_teams(tb.data(), tb.size()))
      if (!kNotMl.count(t.id)) ml.insert(t.id);
    // national = has CompetitionEntry rows and all of them in area-25 competitions (FIFA_WORLD_CUP, EURO, ...)
    const auto cb = vfs.read("common/etc/pesdb/Competition.bin");
    std::set<uint32_t> nat_comp;
    for (const auto& c : pesdb::parse_competitions(cb.data(), cb.size()))
      if (c.area == 25) nat_comp.insert(c.id);
    const auto eb = vfs.read("common/etc/pesdb/CompetitionEntry.bin");
    std::map<uint32_t, bool> nat;
    for (const auto& e : pesdb::parse_entries(eb.data(), eb.size())) {
      const bool n = nat_comp.count(e.comp_id) != 0;
      const auto it = nat.find(e.team_id);
      nat[e.team_id] = it == nat.end() ? n : (it->second && n);
    }
    in.is_ml_team = [&](uint32_t t) { return ml.count(t) != 0; };
    in.is_national = [&](uint32_t t) { const auto it = nat.find(t); return it != nat.end() && it->second; };
    ids = pes::team::build_ml_squads(in).rosters;
  }
  std::map<uint32_t, std::vector<uint8_t>> roster;
  for (const auto& [t, v] : ids)
    for (uint32_t pid : v) {
      const auto it = rating.find(pid);
      roster[t].push_back(it == rating.end() ? 0 : it->second);  // unknown player: counted, rated 0
    }
  std::map<uint32_t, uint8_t> keys;
  size_t over = 0;
  for (auto& [id, v] : roster) {
    over += v.size() > 40;
    keys[id] = uint8_t(pes::team::team_rating(v));
  }
  if (over_cap) *over_cap = over;
  return keys;
}

std::map<uint32_t, uint32_t> compute_club_strengths(const pes::vfs::Vfs& vfs, const std::string& exe) {
  const auto tables = read_rating_tables(exe);
  if (!tables.complete()) throw std::runtime_error("rating tables unreadable from " + exe);
  const auto pb = vfs.read("common/etc/pesdb/Player.bin");
  const auto ab = vfs.read("common/etc/pesdb/PlayerAssignment.bin");
  std::unordered_map<uint32_t, uint8_t> value;  // same byte rating as compute_team_keys, plus min(field_0x30, 7)
  for (const auto& p : pesdb::parse_players(pb.data(), pb.size()))
    value[p.id] = uint8_t(uint8_t(pes::team::player_rating(pesdb::player_getters(p), tables)) + std::min<uint32_t>(p.field_0x30, 7));
  std::map<uint32_t, std::vector<uint8_t>> roster;
  for (const auto& r : pesdb::parse_assignments(ab.data(), ab.size())) {
    const auto it = value.find(r.player_id);
    roster[r.team_id].push_back(it == value.end() ? 0 : it->second);
  }
  std::map<uint32_t, uint32_t> out;
  for (const auto& [t, v] : roster) out[t] = pes::competition::club_strength(v);
  return out;
}

bool is_ml_team(uint32_t team_id) { return !kNotMl.count(team_id); }

std::vector<uint32_t> ml_club_records(const pes::vfs::Vfs& vfs) {
  const auto tb = vfs.read("common/etc/pesdb/Team.bin");
  const auto teams = pesdb::parse_teams(tb.data(), tb.size());
  const auto eb = vfs.read("common/etc/pesdb/CompetitionEntry.bin");
  const auto entries = pesdb::parse_entries(eb.data(), eb.size());
  std::set<uint32_t> known, seen;
  for (const auto& t : teams) known.insert(t.id);
  std::vector<uint32_t> order;
  auto add = [&](uint32_t id) {
    if (known.count(id) && !kNotMl.count(id) && seen.insert(id).second) order.push_back(id);
  };
  auto comp = [&](uint32_t c, bool by_slot) {
    std::vector<pesdb::CompetitionEntry> es;
    for (const auto& e : entries) if (e.comp_id == c) es.push_back(e);
    if (by_slot) std::stable_sort(es.begin(), es.end(), [](const auto& a, const auto& b) { return a.slot < b.slot; });
    for (const auto& e : es) add(e.team_id);
  };
  auto category = [&](uint32_t cat) {  // by name, byte order
    std::vector<const pesdb::Team*> v;
    for (const auto& t : teams) if (t.category == cat) v.push_back(&t);
    std::stable_sort(v.begin(), v.end(), [](const auto* a, const auto* b) { return a->name < b->name; });
    for (const auto* t : v) add(t->id);
  };
  // shortcut: vanilla club order (26 league ids, then categories) inferred from dumps, not read; replace with the team-map code (docs/ml-constructor-plan-2026-11-20.md section 12)
  // Competition ids: England, Italy, Spain, France, Netherlands, Portugal, Brazil, Argentina D1; the three fake PES
  // leagues; Chile; England, Spain, France, Italy D2; Belgium, Russia, Switzerland, Turkey, Colombia, China,
  // Scotland, Denmark, Thailand; Brazil D2.
  for (uint32_t c : {9, 10, 11, 12, 13, 14, 21, 22, 39, 40, 41, 23, 66, 67, 68, 69, 111, 114, 117, 119, 122, 125, 137,
                     128, 139, 90})
    comp(c, true);
  category(2);
  comp(5, true);  // COPA_LIBERTADORES
  category(6);
  comp(8, false);  // AFC_CHAMPIONS_LEAGUE, file order
  category(7);
  return order;
}

}  // namespace pes::platform
