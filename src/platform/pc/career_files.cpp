#include "pc/career_files.h"

#include <algorithm>
#include <set>

#include "competition/club_ranking.h"
#include "formats/pesdb/pesdb.h"
#include "ml/career_values.h"
#include "pc/exe_tables.h"
#include "pc/team_keys.h"
#include "team/rating.h"

namespace pes::platform {

std::map<uint32_t, pes::ml::CareerClub> career_clubs(const pes::vfs::Vfs& vfs, const std::string& exe) {
  const auto recs = ml_club_records(vfs);
  const auto strength = compute_club_strengths(vfs, exe);
  std::vector<pes::competition::ClubStrength> cs;
  for (size_t i = 0; i < recs.size(); ++i) cs.push_back({(recs[i] << 14) | uint32_t(i), strength.count(recs[i]) ? strength.at(recs[i]) : 0});
  const auto order = pes::competition::rank_clubs(cs);
  std::map<uint32_t, pes::ml::CareerClub> clubs;
  for (size_t i = 0; i < order.size(); ++i) {
    auto& c = clubs[order[i] >> 14];
    c.rank = uint32_t(i + 1);
    c.rank_byte = pes::ml::club_rank_byte(c.rank);
  }
  const auto tb = vfs.read("common/etc/pesdb/Team.bin");
  for (const auto& t : pesdb::parse_teams(tb.data(), tb.size()))
    if (const auto it = clubs.find(t.id); it != clubs.end()) { it->second.tier = int(t.tier); it->second.preset = t.preset_transfer; }
  const auto ab = vfs.read("common/etc/pesdb/PlayerAssignment.bin");
  auto rows = pesdb::parse_assignments(ab.data(), ab.size());
  std::stable_sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) { return a.order < b.order; });  // squad order within a team
  for (const auto& r : rows)
    if (const auto c = clubs.find(r.team_id); c != clubs.end()) c->second.roster.push_back(r.player_id);
  return clubs;
}

std::vector<pes::ml::PlayerFile> career_player_files(const pes::vfs::Vfs& vfs, const std::string& exe, const std::map<uint32_t, pes::ml::CareerClub>& clubs,
                                                     const std::vector<uint32_t>& team_order) {
  const auto rt = read_rating_tables(exe);
  if (!rt.complete()) return {};
  const auto pb = vfs.read("common/etc/pesdb/Player.bin");
  const auto players = pesdb::parse_players(pb.data(), pb.size());
  std::set<uint32_t> deleted;
  if (vfs.exists("common/etc/pesdb/PlayerDeleteList.bin")) {
    const auto db = vfs.read("common/etc/pesdb/PlayerDeleteList.bin");
    const auto d = pesdb::unwrap(db.data(), db.size());
    for (size_t o = 0; o + 4 <= d.size(); o += 4) deleted.insert(uint32_t(d[o]) | uint32_t(d[o + 1]) << 8 | uint32_t(d[o + 2]) << 16 | uint32_t(d[o + 3]) << 24);
  }
  std::map<uint32_t, const pesdb::Player*> by_id;
  for (const auto& p : players) by_id[p.id] = &p;
  const auto ab = vfs.read("common/etc/pesdb/PlayerAssignment.bin");
  auto rows = pesdb::parse_assignments(ab.data(), ab.size());
  std::stable_sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) { return a.order < b.order; });  // squad order within a team
  std::map<uint32_t, std::vector<uint32_t>> roster;
  for (const auto& r : rows) roster[r.team_id].push_back(r.player_id);
  std::map<uint32_t, uint32_t> file_club;  // first ranked club in record order whose roster lists the player
  for (uint32_t c : team_order)
    if (const auto it = clubs.find(c); it != clubs.end())
      for (uint32_t id : it->second.roster) file_club.emplace(id, c);
  std::vector<pes::ml::PlayerFile> out;
  std::set<uint32_t> seen;
  auto add = [&](const pesdb::Player& p) {
    if (deleted.count(p.id) || !seen.insert(p.id).second) return;
    pes::ml::PlayerFile f;
    f.id = p.id;
    f.getters = pesdb::player_getters(p);
    f.rating = uint8_t(pes::team::player_rating(f.getters, rt));  // truncated to a byte as the exe does
    f.age = int(p.age);
    f.cls = int(p.field_0x30);
    f.field28 = int(p.field_0x28);
    f.injury_res = int(p.injury_res);
    f.field_2c = int(p.field_0x2c);
    f.skills = p.skills;
    f.nationality = int(p.nationality);
    f.value_bonus = int(p.value_bonus);
    f.stored_wage = p.stored_wage;
    const auto c = file_club.find(p.id);
    f.file_club = c == file_club.end() ? 0 : c->second;
    out.push_back(f);
  };
  for (uint32_t t : team_order)
    if (const auto it = roster.find(t); it != roster.end())
      for (uint32_t id : it->second)
        if (const auto p = by_id.find(id); p != by_id.end()) add(*p->second);
  for (const auto& p : players) add(p);
  return out;
}

CareerTeamFiles career_team_files(const pes::vfs::Vfs& vfs, const std::string& exe, const std::map<uint32_t, pes::ml::CareerClub>& clubs) {
  CareerTeamFiles out;
  const auto kickoff = read_kickoff_table(exe);
  if (kickoff.rows.empty()) return out;
  const auto tb = vfs.read("common/etc/pesdb/Team.bin");
  const auto teams = pesdb::parse_teams(tb.data(), tb.size());
  const auto rb = vfs.read("common/etc/pesdb/CompetitionRegulation.bin");
  std::map<int, const pesdb::CompetitionRegulation*> reg;  // first record of each id
  const auto regs = pesdb::parse_regulations(rb.data(), rb.size());
  for (const auto& r : regs) reg.emplace(r.id, &r);
  const auto eb = vfs.read("common/etc/pesdb/CompetitionEntry.bin");
  std::map<uint32_t, std::vector<uint32_t>> entrants;  // competition id -> team ids
  for (const auto& e : pesdb::parse_entries(eb.data(), eb.size())) entrants[e.comp_id].push_back(e.team_id);
  const auto cb = vfs.read("common/etc/pesdb/Country.bin");
  std::map<uint32_t, int> conf_key;  // country id -> nation key
  for (const auto& c : pesdb::parse_countries(cb.data(), cb.size())) {
    static const std::map<int, int> kKey = {{2, 0}, {5, 1}, {6, 2}, {4, 3}, {3, 4}, {7, 4}};
    if (const auto k = kKey.find(c.confederation); k != kKey.end()) conf_key[c.id] = k->second;
  }

  std::map<uint32_t, std::set<int>> keys;
  for (const auto& row : kickoff.rows) {
    const auto r = reg.find(row.id);
    if (r == reg.end()) continue;
    // shortcut: league test through file bits 143-144 (fits 199 vanilla regulations); replace with the live table's +0x308 type (K5, docs/ml-constructor-plan-2026-11-20.md section 12)
    if (r->second->league_bits) out.league_keys.insert(row.key);
    if (const auto e = entrants.find(r->second->comp_id); e != entrants.end())
      for (uint32_t t : e->second) keys[t].insert(row.key);
  }
  // shortcut: pool keys from category and nation keys from the confederation are vanilla data fits; replace with the entry-table
  // builder 0x1412687A0 (docs/ml-constructor-plan-2026-11-20.md section 12)
  for (const auto& t : teams) {
    if (t.category == 2) keys[t.id].insert(69);
    if (t.category == 6) keys[t.id].insert(73);
    if (t.category == 7) keys[t.id].insert(75);
    if (t.national) if (const auto k = conf_key.find(t.country); k != conf_key.end()) keys[t.id].insert(k->second);
  }
  auto file = [&](const pesdb::Team& t) {
    pes::ml::TeamFile f;
    f.id = t.id;
    f.name = t.name;
    f.national = t.national;
    f.country = int(t.country);
    f.tier = int(t.tier);
    f.stadium = t.stadium;
    if (const auto k = keys.find(t.id); k != keys.end()) f.keys.assign(k->second.begin(), k->second.end());
    if (const auto c = clubs.find(t.id); c != clubs.end()) { f.rank = c->second.rank; f.rank_byte = c->second.rank_byte; }
    return f;
  };
  std::map<uint32_t, const pesdb::Team*> by_id;
  for (const auto& t : teams) by_id[t.id] = &t;
  const auto recs = ml_club_records(vfs);
  const std::set<uint32_t> club_ids(recs.begin(), recs.end());
  for (uint32_t id : recs) out.clubs.push_back(file(*by_id.at(id)));
  for (const auto& t : teams)
    if (is_ml_team(t.id) && !club_ids.count(t.id)) out.others.push_back(file(t));
  for (const auto& t : pes::ml::build_teams(out.clubs, out.others, out.league_keys, 0).teams) out.record_order.push_back(t.handle >> 14);
  return out;
}

}  // namespace pes::platform
