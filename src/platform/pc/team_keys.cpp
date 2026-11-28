#include "pc/team_keys.h"

#include <algorithm>
#include <set>
#include <stdexcept>
#include <unordered_map>
#include <vector>

#include "formats/pesdb/pesdb.h"
#include "ml/regulation_setup.h"
#include "pc/career_files.h"
#include "pc/exe_tables.h"
#include "team/ml_squads.h"
#include "competition/club_ranking.h"

namespace pes::platform {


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
    const auto recs = ml_team_records(vfs, exe);
    const std::set<uint32_t> ml(recs.begin(), recs.end());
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
  const auto ab = vfs.read("common/etc/pesdb/PlayerAssignment.bin");
  std::map<uint32_t, std::vector<uint32_t>> rosters;
  for (const auto& r : pesdb::parse_assignments(ab.data(), ab.size())) rosters[r.team_id].push_back(r.player_id);
  return compute_club_strengths(vfs, exe, rosters);
}

std::map<uint32_t, uint32_t> compute_club_strengths(const pes::vfs::Vfs& vfs, const std::string& exe,
                                                    const std::map<uint32_t, std::vector<uint32_t>>& rosters) {
  const auto tables = read_rating_tables(exe);
  if (!tables.complete()) throw std::runtime_error("rating tables unreadable from " + exe);
  const auto pb = vfs.read("common/etc/pesdb/Player.bin");
  std::unordered_map<uint32_t, uint8_t> value;  // same byte rating as compute_team_keys, plus min(field_0x30, 7)
  for (const auto& p : pesdb::parse_players(pb.data(), pb.size()))
    value[p.id] = uint8_t(uint8_t(pes::team::player_rating(pesdb::player_getters(p), tables)) + std::min<uint32_t>(p.field_0x30, 7));
  std::map<uint32_t, uint32_t> out;
  for (const auto& [t, ids] : rosters) {
    std::vector<uint8_t> v;
    for (uint32_t id : ids) {
      const auto it = value.find(id);
      v.push_back(it == value.end() ? 0 : it->second);
    }
    out[t] = pes::competition::club_strength(v);
  }
  return out;
}

namespace {
std::vector<uint32_t> mapped_teams(const pes::vfs::Vfs& vfs, const std::string& exe, bool nations, uint32_t user) {
  const auto ct = read_creation_tables(exe);
  const auto et = career_entry_table(vfs, exe);
  if (!ct.complete() || et.key_teams.empty()) return {};
  const auto tb = vfs.read("common/etc/pesdb/Team.bin");
  std::set<uint32_t> known;
  for (const auto& t : pesdb::parse_teams(tb.data(), tb.size())) known.insert(t.id);
  const auto setup = pes::ml::build_creation_regulations(career_load_regulations(vfs, exe), read_kickoff_table(exe), et.key_teams, {},
                                                         read_regulation_rules(exe, vfs));
  auto out = pes::ml::club_record_order(setup, et.key_teams, nations ? ct.team_keys : ct.extra_keys,
                                        [&](uint32_t id) { return known.count(id) != 0; }, known.count(user) ? user : 0);
  if (nations)  // BuildTeams' last two MapTeam calls; the setup finds them through the entry lists, so a missing team is not mapped
    for (uint32_t id : {4971u, 5129u})
      if (known.count(id) && std::find(out.begin(), out.end(), id) == out.end()) out.push_back(id);
  return out;
}
}  // namespace

std::vector<uint32_t> ml_club_records(const pes::vfs::Vfs& vfs, const std::string& exe, uint32_t user) {
  return mapped_teams(vfs, exe, false, user);
}
std::vector<uint32_t> ml_team_records(const pes::vfs::Vfs& vfs, const std::string& exe, uint32_t user) {
  return mapped_teams(vfs, exe, true, user);
}

}  // namespace pes::platform
