#include "contract_remap.h"

#include <utility>

#include "ml/renewal.h"  // renew_days_between: the production port of Date_DaysBetween (0x140AC53D0)

namespace pes::research::k7 {

namespace {

// Days in a month as the date code counts them (February always 28; 0x0A50 marks April, June, September and November; anything else 31).
int month_length(int month) {
  if (month == 2) return 28;
  if (month < 12 && (0x0A50u >> month & 1) != 0) return 30;
  return 31;
}

// A date in `year` on the month and day of `window`, the day clamped to the month (a day 0 becomes 1).
DateWord on_window(int year, DateWord window) {
  const int month = date_month(window), len = month_length(month);
  int day = date_day(window);
  if (len < day) day = len;
  else if (day == 0) day = 1;
  return make_date(year, month, day);
}

// The two window dates of a pair of event types, ordered by month: {earlier month, later month}.
std::pair<DateWord, DateWord> window_pair(const RemapEnv& env, int first_type, int second_type) {
  const DateWord a = env.event_date(first_type), b = env.event_date(second_type);
  return date_month(a) < date_month(b) ? std::pair{a, b} : std::pair{b, a};
}

bool same_handle(uint32_t a, uint32_t b) { return a == b; }  // the game compares the 14-bit index and the 18-bit rest; together: equality

bool is_invalid_ref(uint64_t ref, uint64_t invalid) {
  // The game compares the id word, and the index half only when the invalid ref's id is not 0.
  const uint32_t id = uint32_t(ref >> 32), inv_id = uint32_t(invalid >> 32);
  if (inv_id == 0) return id == 0;
  return uint16_t(ref) == uint16_t(invalid) && id == inv_id;
}

void clear_loan(ContractRecord& p, const RemapEnv& env) {
  p.w148 &= ~0x10000u;
  p.loan_owner = env.invalid_team;
}

// MLSetup_FlagPlayer (0x141574970): one draw below 100 per player with a club; bit 30 of +0x144 is set when the draw is under
// (field 0x30 + 2) x 10, or else when the player is under 25 or belongs to (or is loaned from) a club of regulation 0x13 or 0x50.
void flag_player(ContractRecord& p, const RemapEnv& env, pes::competition::Xorshift128& rng) {
  if (same_handle(p.team0, env.invalid_team)) return;
  const uint32_t draw = rng.below(100);
  const auto in_reserve_league = [&](uint32_t team) {
    const int reg = env.league_regulation(team);
    return reg == 0x13 || reg == 0x50;
  };
  const bool young_or_reserve = p.age < 25 || in_reserve_league(p.team0) || ((p.w148 & 0x10000) != 0 && in_reserve_league(p.loan_owner));
  if (int(draw) < (p.f30 + 2) * 10 || young_or_reserve) p.w144 |= 0x40000000u;
}

}  // namespace

int contract_years(const ContractRecord& p, const RemapEnv& env, pes::competition::Xorshift128& rng) {
  if (p.contract == kDateInvalid || !date_before(env.season_start, p.contract)) {
    const uint32_t n = p.age < 24 ? 2 : p.age < 30 ? 3 : p.age < 35 ? 5 : 2;
    return int(rng.below(n)) + 1;
  }
  const auto [early, late] = window_pair(env, 5, 8);
  const int month = date_month(p.contract), year = date_year(p.contract);
  const DateWord end = month < 5 ? on_window(year, early) : month < 11 ? on_window(year, late) : on_window(year + 1, early);
  return int(uint32_t(pes::ml::renew_days_between(end, env.season_start)) / 365u);
}

void remap_contracts(std::span<ContractRecord> players, const RemapEnv& env, pes::competition::Xorshift128& rng) {
  const bool late_dates = env.setup_setting == 0 || env.setup_setting == 3;
  for (ContractRecord& p : players) {
    if (is_invalid_ref(p.ref, env.invalid_ref)) continue;
    const bool no_contract = (p.w13c & 0xF) - 2u < 2u;  // contract states 2 and 3
    p.wage = env.wage(p.ref, p.team0);
    const int years = contract_years(p, env, rng);
    const uint32_t confederation = env.confederation(p.team0);
    const int calendar = env.calendar_type(env.league_regulation(p.team0));
    const bool summer = calendar == 0 || calendar == 3;
    DateWord contract;
    if (summer) {
      contract = make_date(2020 + years, 8, 31);
      p.w168 = late_dates ? make_date(2020, 7, 1) : make_date(2020, 1, 1);
    } else {
      contract = make_date(late_dates ? 2021 + years : 2020 + years, 1, 31);
      p.w168 = make_date(2020, 1, 1);
    }
    p.contract = no_contract ? kDateInvalid : contract;
    const uint32_t user_id = uint32_t(env.user_ref >> 32), id = uint32_t(p.ref >> 32);
    const bool is_user_ref = user_id == 0 ? id == 0 : (uint16_t(p.ref) == uint16_t(env.user_ref) && id == user_id);
    if (is_user_ref) p.contract = summer ? make_date(2021, 8, 31) : make_date(2022, 1, 31);
    p.w140 = (p.w140 & ~(7u << 27)) | (confederation & 7) << 27;
    if (same_handle(p.team0, env.invalid_team)) clear_loan(p, env);
    else if ((p.w148 & 0x10000) != 0 && same_handle(p.loan_owner, env.invalid_team)) clear_loan(p, env);
    if (env.game_kind == 9 && !no_contract) flag_player(p, env, rng);
  }
}

void normalize_loan_ends(std::span<ContractRecord> players, const RemapEnv& env, bool drop) {
  const auto [early, late] = window_pair(env, 0x11, 0xF);
  for (ContractRecord& p : players) {
    const bool on_loan = (p.w148 & 0x10000) != 0;
    const bool valid = on_loan && !same_handle(p.team0, p.loan_owner) && !same_handle(p.team0, env.invalid_team) &&
                       !same_handle(p.loan_owner, env.invalid_team) && p.loan_end != kDateInvalid;
    if (!valid) {
      clear_loan(p, env);
      p.loan_end = kDateInvalid;
      continue;
    }
    const int month = date_month(p.loan_end), year = date_year(p.loan_end);
    DateWord end = month < 5 ? on_window(year - 1, late) : on_window(year, month < 11 ? early : late);
    while (date_before(p.contract, end)) end = make_date(date_year(end) - 1, date_month(end), date_day(end));
    p.loan_end = end;
    if (drop && date_before(end, env.season_start)) {
      clear_loan(p, env);
      p.loan_end = kDateInvalid;
    }
  }
}

}  // namespace pes::research::k7
