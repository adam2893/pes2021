#include "ml/career_contracts.h"
#include "ml/calendar.h"

#include <algorithm>
#include <string>
#include <utility>

#include "competition/league_order.h"
#include "ml/career_values.h"
#include "ml/regulation_queries.h"

namespace pes::ml {
namespace {

constexpr uint32_t kInvalidTeam = pes::competition::kInvalidTeamHandle;

// A date in `year` on the month and day of `window`, the day clamped to the month (a day 0 becomes 1).
uint32_t on_window(int year, uint32_t window) {
  const int month = date_month(window);
  const int day = std::clamp(date_day(window), 1, month_length(month));
  return make_date(year, month, day);
}

// The two window dates of a pair of events, ordered by month: {earlier month, later month}.
std::pair<uint32_t, uint32_t> by_month(uint32_t a, uint32_t b) { return date_month(a) < date_month(b) ? std::pair{a, b} : std::pair{b, a}; }

void clear_loan(Player& p) {
  set_loan_flag(p, false);  // +0x148 bit 16 cleared
  p.loan_owner = kInvalidTeam;
}

}  // namespace

ContractSetup creation_contract_setup(const World& w, const CompetitionTables& t, uint32_t user_team, std::vector<std::string>* issues) {
  ContractSetup cs;
  cs.setting = user_calendar_type(w, t, user_team);
  if (const auto aug = august_start(cs.setting)) cs.season_start = *aug ? make_date(2020, 8, 1) : make_date(2020, 1, 1);
  else if (issues) issues->push_back("user league calendar type " + std::to_string(cs.setting) + ": its season start is not established (no capture)");
  for (auto [type_id, field] : {std::pair{5, &cs.event5}, {8, &cs.event8}, {0xF, &cs.event15}, {0x11, &cs.event17}}) {
    if (const std::optional<uint32_t> d = calendar_event_date(w, type_id)) *field = *d;
    else if (issues) issues->push_back("calendar event " + std::to_string(type_id) + " missing (K8): contracts and loan ends not valid");
  }
  return cs;
}

int user_calendar_type(const World& w, const CompetitionTables& t, uint32_t user_team) {
  const int type = calendar_type(w, t, first_league_regulation(w, user_team));
  return type == 5 ? 1 : type;
}

std::optional<bool> august_start(int calendar_type) {
  if (calendar_type == 0 || calendar_type == 3) return true;
  if (calendar_type == 1) return false;
  return std::nullopt;
}

pes::competition::Xorshift128 creation_generator(uint32_t seed) {
  pes::competition::Xorshift128 rng;
  rng.s = {seed, 362436069u, 521288629u, 88675123u};
  return rng;
}

int contract_years(uint32_t contract, int age, const ContractSetup& s, pes::competition::Xorshift128& rng) {
  if (is_invalid_date(contract) || !date_before(s.season_start, contract)) {
    const uint32_t n = age < 24 ? 2 : age < 30 ? 3 : age < 35 ? 5 : 2;
    return int(rng.below(n)) + 1;
  }
  const auto [early, late] = by_month(s.event5, s.event8);
  const int month = date_month(contract), year = date_year(contract);
  const uint32_t end = month < 5 ? on_window(year, early) : month < 11 ? on_window(year, late) : on_window(year + 1, early);
  return days_between(end, s.season_start) / 365;
}

void remap_contracts(World& w, const std::vector<PlayerFile>& files, const CompetitionTables& t, const ContractSetup& s,
                     pes::competition::Xorshift128& rng, std::vector<uint32_t>* record_168) {
  const bool late_dates = s.setting == 0 || s.setting == 3;
  if (record_168) record_168->assign(w.players.size(), kDateInvalid);
  for (size_t i = 0; i < w.players.size(); ++i) {
    Player& p = w.players[i];
    const PlayerFile& f = files[i];
    const bool no_contract = (p.w13c & 0xF) - 2u < 2u;  // contract states 2 and 3
    // The wage (MLSetup_PlayerWage 0x1415683B0): the wage rule at the club in squad slot 0.
    WageInput in;
    in.rating = f.rating;
    in.f13c = p.f13c;
    in.f30 = w.dev[i].f[0x30];
    in.f149 = p.f149;
    if (const Team* tm = w.team_of(p.team0)) {
      in.team_valid = true;
      const auto rb = w.club_rank_byte.find(tm->handle);
      in.rank_byte = rb == w.club_rank_byte.end() ? 0 : rb->second;
      in.tier = tm->tier;
    }
    p.wage = creation_wage(f.stored_wage, in);
    const int years = contract_years(date_from_yyyymmdd(f.contract_end), p.age, s, rng);
    const int calendar = calendar_type(w, t, first_league_regulation(w, p.team0));
    const bool summer = calendar == 0 || calendar == 3;
    if (record_168) (*record_168)[i] = summer && late_dates ? make_date(2020, 7, 1) : make_date(2020, 1, 1);
    if (no_contract) {
      p.contract_year = p.contract_month = 0;
    } else if (summer) {
      p.contract_year = 2020 + years;
      p.contract_month = 8;
    } else {
      p.contract_year = late_dates ? 2021 + years : 2020 + years;
      p.contract_month = 1;
    }
    if (p.team0 == kInvalidTeam || (on_loan(p) && p.loan_owner == kInvalidTeam)) clear_loan(p);
    // MLSetup_FlagPlayer (0x141574970, asm read session 108): a player with a club draws Below(100) and gets record +0x144 bit 30 when
    // the draw < (field 0x30 + 2) x 10 (signed compare), else when Player_YoungOrRegulatedLeague holds. Never cleared here.
    if (!no_contract && p.team0 != kInvalidTeam) {
      const int draw = int(rng.below(100));
      if (draw < (int(uint8_t(w.dev[i].f[0x30])) + 2) * 10 || player_young_or_regulated(w, uint32_t(i))) p.f147 |= kF147OfferValue;
    }
  }
}

void normalize_loan_ends(World& w, const ContractSetup& s) {
  const auto [early, late] = by_month(s.event17, s.event15);
  for (Player& p : w.players) {
    const bool valid = on_loan(p) && p.team0 != p.loan_owner && p.team0 != kInvalidTeam && p.loan_owner != kInvalidTeam && p.loan_end != 0;
    if (!valid) {
      clear_loan(p);
      p.loan_end = 0;
      continue;
    }
    const int month = date_month(p.loan_end), year = date_year(p.loan_end);
    uint32_t end = month < 5 ? on_window(year - 1, late) : on_window(year, month < 11 ? early : late);
    const uint32_t contract = contract_date(p);
    while (date_before(contract, end)) end = make_date(date_year(end) - 1, date_month(end), date_day(end));
    p.loan_end = end;
  }
}

}  // namespace pes::ml
