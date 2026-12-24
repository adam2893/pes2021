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
      "player.morale", "player.growth", "player.age_adj",
      // the setup's development-phase pass (ml/dev_pass, K8), run by the constructor after this stage
      "dev.phase", "dev.bucket", "dev.progress", "dev.pairs", "dev.phase_mark",
      // set by the contract remap (ml::remap_contracts, K7): the wage at the club in squad slot 0, the contract and the join date
      "player.wage", "player.contract_year", "player.contract_month", "player.joined",
      // squad and loan state, set by the setup's loan and transfer steps (K3) and the user club (K8)
      "player.team0", "player.f14a", "player.loan_end", "player.loan_owner", "player.club164", "player.loan_bit", "player.f148", "dev.user_club",
      // record +0x147 bits 3..7: bit 6 is set by the contract remap's MLSetup_FlagPlayer (K7, ml::remap_contracts)
      "player.f147",
  };
  for (const PlayerFile& f : in_record_order) {
    const auto fc = clubs.find(f.file_club);
    const bool has_club = f.file_club != 0 && fc != clubs.end();
    const uint32_t state = uint32_t(f.state);  // the setup's state nibble (ml::creation_population)
    // Fame at the file club, before the setup's loan and transfer steps (Competition_MLSetup_SetFame).
    const int fame_raw = creation_fame(f.rating, f.cls, fame_rank_term(state, has_club, has_club ? fc->second.rank_byte : 0));
    const uint32_t fame = fame_raw <= kFameMax ? uint32_t(fame_raw) : 0;  // the game stores it only up to 3000 (never above in probe 52)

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
    p.last_played = 0;
    p.wage = 0;            // set by the contract remap (K7)
    p.contract_year = 0;
    p.contract_month = 0;
    p.f13c = fame;
    p.w13c = state | fame << 6 | uint32_t(p.morale) << 18;
    p.f149 = f.value_bonus;
    p.f144 = uint32_t(f.nationality);
    // +0x148: days out (held in days_out, not in f148), f149 (held in f149), then the +0x14A byte (held in f14a, not in f148): bit 3 from the file (Pesdb_LoadPlayerRecord), bit 0 the loan flag (K3,
    // set_loan_flag), bits 1 and 2 the listing bits (scout::mark_listed_players); the fourth byte is 0 at creation (17,289 of 17,289)
    p.f14a = f.youth_excluded ? 8u : 0u;
    p.f148 = 0;  // bytes 0..2 are days_out, f149 and f14a alone; byte 3 is 0 at creation
    // +0x147 bits 3..7: bit 4 (+0x144 bit 28) from PlayerRecord_Init's `or [rbx+144h], 12640000h` (asm 0x140AA1857); bits 3, 5 and 7
    // are 0, bit 6 comes later (MLSetup_FlagPlayer). Probe 62 at BuildSeason entry: 0x10 or 0x50 on 17,289 of 17,289 records.
    p.f147 = 0x10;
    p.id30 = f.id;
    // Player_LoadDerivedFields (0x140AF2DA0): +0x178 = age, +0x179 = rating (the byte the class buckets use). The records the later
    // collection steps add (special clubs, newfaces, free records) hold 0 in both, as their +0x174 does, also when the special club becomes
    // the Original Lineup squad (state 0): probe 52 17,289 of 17,289, probe 62 (OL) 28 of 28 such squad records. The writer of those
    // records is not read. With +0x174 = 0 Finance_Player_Value does not read the bytes.
    if (f.source == Source::Club || f.source == Source::Nation || f.source == Source::Extra) {
      p.stored_age = uint8_t(f.age);
      p.stored_rating = uint8_t(f.rating);
    }
    // Pesdb_LoadPlayerRecord (0x1414F8420): id << 14; the invalid handle when 0, and -1 above 0x3FFFF (the same word)
    p.home_club = f.home_club == 0 || f.home_club > 0x3FFFF ? 0xFFFFFFFFu : f.home_club << 14;
    b.players.push_back(p);

    pes::team::DevSamplePlayer d;
    d.present = true;
    d.state = int(state);
    for (size_t k = 0; k < f.getters.size(); ++k) d.f[k] = f.getters[k];
    d.f[0x29] = f.injury_res;
    d.f[0x2C] = f.field_2c;
    d.f[0x2D] = f.age;
    d.f[0x30] = f.cls;
    d.f[0x3B] = f.style;
    for (size_t k = 0; k < 4; ++k) d.f[0x3C + k] = f.flags_3c[k];
    for (int k = 0; k < 64; ++k) d.f[size_t(0x40 + k)] = int32_t(f.skills >> k & 1);
    d.phase = f.phase_19 ? 0x13 : 0;  // the loader's phase (Pesdb_LoadPlayerRecord); the setup's phase pass (ml/dev_pass) sets the rest
    b.dev.push_back(d);
  }
  return b;
}

}  // namespace pes::ml
