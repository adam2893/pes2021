#include "ml/career_players.h"

#include "ml/career_values.h"
#include "team/dev_sample.h"

namespace pes::ml {

namespace {
// Placeholders (K1): morale 55 is the commonest creation value (11,466 of 17,289 in probe 52); its rule is not known.
constexpr int kMoralePlaceholder = 55;
}  // namespace

BuiltPlayers build_players(const std::vector<PlayerFile>& in_record_order, const std::map<uint32_t, CareerClub>& clubs) {
  BuiltPlayers b;
  b.provisional = {
      // creation rules not known or drawn (K7)
      "player.morale", "player.contract_year", "player.contract_month", "player.growth", "player.age_adj", "dev.phase", "dev.bucket", "dev.progress",
      // squad and loan state, set by the setup's loan and transfer steps (K3) and the user club (K8)
      "player.team0", "player.f14a", "player.loan_end", "player.loan_owner", "player.club164", "player.post_draw", "player.f148", "dev.user_club",
  };
  for (const PlayerFile& f : in_record_order) {
    const auto fc = clubs.find(f.file_club);
    const bool has_club = f.file_club != 0 && fc != clubs.end();
    // The state nibble: 0 for a player with a club; a player without one is 1 to 4 in the game (source not known): placeholder 1.
    const uint32_t state = has_club ? 0 : 1;
    b.state_unknown += !has_club;
    if (!has_club) b.selection_unresolved.insert(f.id);
    // Fame and wage at the file club, before the setup's loan and transfer steps (Competition_MLSetup_SetFame, the wage rule).
    const int fame_raw = creation_fame(f.rating, f.cls, fame_rank_term(state, has_club, has_club ? fc->second.rank_byte : 0));
    const uint32_t fame = fame_raw <= kFameMax ? uint32_t(fame_raw) : 0;  // the game stores it only up to 3000 (never above in probe 52)
    WageInput w;
    w.rating = f.rating;
    w.f13c = fame;
    w.f30 = f.cls;
    w.f149 = f.value_bonus;
    if (has_club) { w.team_valid = true; w.rank_byte = fc->second.rank_byte; w.tier = fc->second.tier; }

    Player p;
    p.age = f.age;
    p.cond = 2;
    p.stamina = 100;
    p.days_out = 0;
    p.field27 = f.getters[0x27];
    p.field28 = f.field28;
    p.injury_res = f.injury_res;
    p.gk = f.getters[0] == 0;  // registered position 0
    p.morale = kMoralePlaceholder;
    p.post_draw = true;  // no loan flag yet (K3)
    p.last_played = 0;
    p.wage = creation_wage(f.stored_wage, w);
    p.contract_year = 0;  // placeholder (K7): the creation remaps or draws it
    p.contract_month = 0;
    p.f13c = fame;
    p.w13c = state | fame << 6 | uint32_t(p.morale) << 18;
    p.f149 = f.value_bonus;
    p.f144 = uint32_t(f.nationality);
    p.f148 = uint32_t(p.days_out) | uint32_t(p.f149) << 8;  // + f14a << 16 and a fourth byte not known (K3)
    p.id30 = f.id;
    b.players.push_back(p);

    pes::team::DevSamplePlayer d;
    d.present = true;
    d.state = int(state);
    for (size_t k = 0; k < f.getters.size(); ++k) d.f[k] = f.getters[k];
    d.f[0x29] = f.injury_res;
    d.f[0x2C] = f.field_2c;
    d.f[0x2D] = f.age;
    d.f[0x30] = f.cls;
    for (int k = 0; k < 64; ++k) d.f[size_t(0x40 + k)] = int32_t(f.skills >> k & 1);
    b.dev.push_back(d);
  }
  return b;
}

}  // namespace pes::ml
