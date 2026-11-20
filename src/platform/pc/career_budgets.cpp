#include "pc/career_budgets.h"

#include <cstring>
#include <map>

#include "competition/club_ranking.h"
#include "formats/pesdb/pesdb.h"
#include "ml/career_budgets.h"
#include "ml/career_values.h"
#include "pc/exe_tables.h"
#include "pc/pe_read.h"
#include "pc/team_keys.h"
#include "team/rating.h"

namespace pes::platform {

std::optional<pes::ml::InitialBudgets> career_budgets_from_files(const pes::vfs::Vfs& vfs, const std::string& exe, uint32_t team_id,
                                                                 uint32_t start_date, int level) {
  if (!exe_is_pinned(exe) || level < 0 || level > 4) return std::nullopt;
  const std::string lf = pe_read(exe, 0x14298A270, 5 * 4);  // Finance_BudgetLevelFactor
  const auto rt = read_rating_tables(exe);
  if (lf.size() != 20 || !rt.complete()) return std::nullopt;
  float factor;
  std::memcpy(&factor, lf.data() + 4 * level, 4);

  // Clubs: record order and ranking from the files (club_ranking_test: exact), rank byte, tier, preset, roster.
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
  if (!clubs.count(team_id)) return std::nullopt;

  std::map<uint32_t, pes::ml::CareerPlayer> players;
  const auto pb = vfs.read("common/etc/pesdb/Player.bin");
  for (const auto& p : pesdb::parse_players(pb.data(), pb.size())) {
    auto& c = players[p.id];
    c.id = p.id;
    c.loan_owner = p.loan_owner;
    c.loan_end = p.loan_end;
    c.contract_end = p.contract_end;
    c.rating = uint8_t(pes::team::player_rating(pesdb::player_getters(p), rt));  // truncated to a byte as the exe does
    c.age = int(p.age);
    c.position = int(p.registered_position);
    c.cls = int(p.field_0x30);
    c.value_bonus = int(p.value_bonus);
    c.stored_value = p.stored_value;
    c.stored_wage = p.stored_wage;
  }
  const auto ab = vfs.read("common/etc/pesdb/PlayerAssignment.bin");
  for (const auto& r : pesdb::parse_assignments(ab.data(), ab.size())) {
    const auto c = clubs.find(r.team_id);
    if (c == clubs.end()) continue;
    c->second.roster.push_back(r.player_id);
    if (const auto p = players.find(r.player_id); p != players.end() && p->second.file_club == 0) p->second.file_club = r.team_id;
  }
  return pes::ml::career_starting_budgets(players, clubs, team_id, start_date, factor);
}

}  // namespace pes::platform
