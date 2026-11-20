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
  for (size_t i = 0; i < order.size(); ++i) clubs[order[i] >> 14].rank_byte = pes::ml::club_rank_byte(uint32_t(i + 1));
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
                                                     const std::vector<uint32_t>& club_order) {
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
  std::map<uint32_t, uint32_t> file_club;  // first ranked club in record order whose roster lists the player
  for (uint32_t c : club_order)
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
  for (uint32_t c : club_order)
    if (const auto it = clubs.find(c); it != clubs.end())
      for (uint32_t id : it->second.roster)
        if (const auto p = by_id.find(id); p != by_id.end()) add(*p->second);
  for (const auto& p : players) add(p);
  return out;
}

}  // namespace pes::platform
