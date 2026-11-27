#include "pc/career_budgets.h"

#include <cstring>
#include <map>

#include "formats/pesdb/pesdb.h"
#include "ml/career_budgets.h"
#include "pc/career_files.h"
#include "pc/exe_tables.h"
#include "pc/pe_read.h"
#include "pc/team_keys.h"
#include "team/rating.h"

namespace pes::platform {

std::optional<pes::ml::InitialBudgets> career_budgets_from_files(const pes::vfs::Vfs& vfs, const std::string& exe, uint32_t team_id,
                                                                 const std::vector<uint32_t>& squad, int level,
                                                                 const std::map<uint32_t, pes::ml::CareerClub>* setup_clubs,
                                                                 const std::map<uint32_t, uint32_t>* file_clubs) {
  if (!exe_is_pinned(exe) || level < 0 || level > 4) return std::nullopt;
  const std::string lf = pe_read(exe, 0x14298A270, 5 * 4);  // Finance_BudgetLevelFactor
  const auto rt = read_rating_tables(exe);
  if (lf.size() != 20 || !rt.complete()) return std::nullopt;
  float factor;
  std::memcpy(&factor, lf.data() + 4 * level, 4);

  // Clubs: record order and ranking from the files (club_ranking_test: exact), rank byte, tier, preset, roster.
  const std::map<uint32_t, pes::ml::CareerClub> clubs = setup_clubs ? *setup_clubs : career_clubs(vfs, exe);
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
  // File club: the first ranked club, in record order, whose PlayerAssignment roster lists the player (career_files.h).
  if (file_clubs) {
    for (auto& [id, p] : players)
      if (const auto f = file_clubs->find(id); f != file_clubs->end()) p.file_club = f->second;
  } else {
    for (uint32_t c : ml_club_records(vfs, exe))
      if (const auto it = clubs.find(c); it != clubs.end())
        for (uint32_t id : it->second.roster)
          if (const auto p = players.find(id); p != players.end() && p->second.file_club == 0) p->second.file_club = c;
  }
  return pes::ml::career_starting_budgets(players, clubs, team_id, squad, factor);
}

}  // namespace pes::platform
