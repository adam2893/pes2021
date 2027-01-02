#include "competition/fixtures.h"

namespace pes::competition {

uint32_t league_round_count(uint32_t teams, uint32_t legs) {
  if (teams < 2) return 0;
  const bool odd = teams & 1;
  return (teams - (odd ? 0 : 1)) * legs;
}

RoundTable league_round_table(uint32_t teams, uint32_t legs, bool first_home) {
  if (teams < 2) return {};
  const uint32_t dummy = teams & 1;   // setup +0x44
  const uint32_t size = teams + dummy;  // setup +0x40
  RoundTable t(legs, std::vector<std::vector<Pairing>>(size, std::vector<Pairing>(size)));
  uint32_t h = first_home ? 1 : 0;
  for (uint32_t leg = 0; leg < legs; ++leg, h ^= 1) {
    auto& m = t[leg];
    const uint32_t rows = size;                  // rows of this leg
    const uint32_t base = (rows - 1) * leg;      // first round of the leg
    for (uint32_t i = 0; i + 1 < rows - dummy; ++i) {
      const uint32_t cols = size;
      for (uint32_t j = i + 1; j < cols - dummy; ++j) {
        uint32_t r;
        if (i == 0) {
          r = base + j - 1;
        } else if (j + 1 == cols) {
          const uint32_t prev = m[i][i - 1].round;
          r = prev == 55 ? 0 : prev + 1;
        } else {
          r = base - 1 + j + i;
        }
        if (r >= base - 1 + cols) r += 1 - cols;
        m[i][j].round = r;
        if (j + 1 == cols) {
          m[i][j].home = (i == 0 || i >= cols / 2) ? (h ^ 1) : h;
        } else {
          m[i][j].home = ((i + j) & 1) == 0 ? (h ^ 1) : h;
        }
        m[j][i].round = r;
        m[j][i].home = m[i][j].home == 0;
      }
    }
  }
  return t;
}

std::optional<std::vector<LeagueMatch>> group_builder_matches(uint32_t reg, uint32_t legs, std::span<const uint32_t> teams) {
  // {round, home index, away index}, in each builder's own order.
  static const uint8_t kA[12][3] = {{0, 1, 2}, {0, 3, 0}, {1, 0, 1}, {1, 2, 3}, {2, 2, 0}, {2, 1, 3},  // 0x1413F3C30
                                    {3, 0, 2}, {3, 3, 1}, {4, 2, 1}, {4, 0, 3}, {5, 1, 0}, {5, 3, 2}};
  static const uint8_t kB[12][3] = {{0, 0, 1}, {0, 3, 2}, {1, 2, 0}, {1, 1, 3}, {2, 0, 3}, {2, 2, 1},  // 0x1413F40F0
                                    {3, 3, 0}, {3, 1, 2}, {4, 0, 2}, {4, 3, 1}, {5, 1, 0}, {5, 2, 3}};
  static const uint8_t kC[12][3] = {{0, 0, 3}, {0, 2, 1}, {1, 3, 2}, {1, 1, 0}, {2, 3, 1}, {2, 0, 2},  // 0x1413F3A60
                                    {3, 1, 3}, {3, 2, 0}, {4, 3, 0}, {4, 1, 2}, {5, 0, 1}, {5, 2, 3}};
  static const uint8_t kD[6][3] = {{0, 0, 1}, {0, 2, 3}, {1, 0, 2}, {1, 3, 1}, {2, 3, 0}, {2, 1, 2}};  // 0x1413F42C0
  const uint32_t base = reg & 0x3FF, k = reg >> 10;
  const uint8_t(*tab)[3] = nullptr;
  size_t n = 12;
  if ((base == 3 && k >= 1 && k <= 8) || (base == 5 && k >= 1 && k <= 12)) tab = kA;
  else if ((base == 9 || base == 0x4D) && k >= 1 && k <= 8) tab = kB;
  else if (base == 0xF && k >= 1 && k <= 8) tab = kC;
  else if (base == 0x22 && k >= 1 && k <= 8 && legs == 1) { tab = kD; n = 6; }
  else if (base == 0x22 && k >= 1 && k <= 8 && legs == 2) tab = kA;
  if (!tab || teams.size() != 4) return std::nullopt;
  RoundTable t(legs, std::vector<std::vector<Pairing>>(4, std::vector<Pairing>(4)));
  for (size_t i = 0; i < n; ++i) {
    const uint32_t r = tab[i][0], h = tab[i][1], a = tab[i][2];
    if (r >= legs * 3) continue;
    t[r / 3][h][a] = {r, 0};
    t[r / 3][a][h] = {r, 1};
  }
  return league_matches(t, teams);
}

std::vector<RoundDate> trim_calendar(std::span<const RoundDate> base, uint32_t teams, std::span<const TrimTier> tiers) {
  std::vector<RoundDate> out(base.begin(), base.end());
  for (const TrimTier& t : tiers) {
    if (teams >= t.below) continue;
    for (int32_t r : t.drop)
      for (auto it = out.begin(); it != out.end(); ++it)
        if (it->round == r) { out.erase(it); break; }
    break;
  }
  for (size_t k = 0; k < out.size(); ++k) out[k].round = int32_t(k);
  return out;
}

std::vector<RoundDate> big_league_calendar(std::span<const RoundDate> base, uint32_t teams,
                                           std::span<const int32_t> drop14, std::span<const int32_t> drop16,
                                           std::span<const int32_t> drop18) {
  const TrimTier tiers[] = {{15, drop14}, {17, drop16}, {19, drop18}};
  return trim_calendar(base, teams, tiers);
}

std::vector<RoundDate> apply_date_mode(std::vector<RoundDate> rows, uint32_t mode) {
  if (mode > 1) return rows;
  std::vector<RoundDate> out;
  for (RoundDate r : rows) {
    const bool scoped = mode == 0 || r.round == 53 || r.round == 54;
    if (scoped && r.flags == 0) continue;
    if (scoped && r.flags == 1) r.flags = 2;
    out.push_back(r);
  }
  return out;
}

std::optional<std::vector<RoundDate>> fixture_dates(uint32_t date_case, uint32_t id, const DateRegulation& reg,
                                                    const DateCaseData& d) {
  const auto list = [](std::span<const RoundDate> s) { return std::vector<RoundDate>(s.begin(), s.end()); };
  switch (date_case) {
    case 1: {  // ids 2-6
      if (id == 2) return list(d.rows[0]);
      if (id == 4) return list(d.rows[2]);
      if (id == 6) return list(d.rows[3]);
      if (id != 3 && id != 5) return std::nullopt;
      auto v = list(d.rows[1]);
      const uint32_t k = id - 5;  // ids 5, 0x405, ... (every 0x400 up to 0x3005) shift the list by one day
      if (k <= 0x3000 && (k & 0x3ff) == 0)
        for (auto& r : v) r.day += 1;
      return v;
    }
    case 2: case 25: case 30: case 34: case 37: case 60: case 61: case 12: case 13: case 14: case 15:  // verbatim list (30: id 85 only, the Italy promotion playoff 60, 61: ids 168, 169, 12 to 15: the World Cup qualifiers, ids 36 to 40)
      return list(d.rows[0]);
    case 6: case 11: case 17: case 18: case 19: case 21: case 29: case 31: case 32: case 33: case 38: case 39: case 41: case 43: case 47:  // list, then the mode filter
      return reg.found ? apply_date_mode(list(d.rows[0]), reg.mode) : list(d.rows[0]);
    case 9: case 23: case 24: case 27: case 40: case 56: case 57:  // (56: id 160, 57: id 161, the Chilean playoffs) same, but nothing at all without a regulation record
      return reg.found ? apply_date_mode(list(d.rows[0]), reg.mode) : std::vector<RoundDate>{};
    case 42: case 51: case 54:  // by period
      if (reg.period == 12) return list(d.rows[0]);
      if (reg.period >= 13 && reg.period <= 15) return list(d.rows[1]);
      return std::vector<RoundDate>{};
    case 5: case 22: case 8: case 28: case 7: case 58: case 59: {
      std::vector<TrimTier> tiers;
      if (date_case == 8) tiers = {{25, d.drop[0]}};
      else if (date_case == 7) tiers = {{17, d.drop[0]}, {19, d.drop[1]}};
      else if (date_case == 28) tiers = {{21, d.drop[0]}, {23, d.drop[1]}};
      else tiers = {{15, d.drop[0]}, {17, d.drop[1]}, {19, d.drop[2]}};
      if (!reg.found) return list(d.rows[0]);  // the game returns the untrimmed base
      return trim_calendar(d.rows[0], reg.teams, tiers);
    }
    case 3: {  // Competition_Calendar_DatesReg10 (0x141583980): ids 8 / 76 (the playoff legs, rows[0], then the mode filter), 9 / 77 (the
               // group rounds, rows[1]), 10 / 78 (the knockout, rows[2], then the mode filter); children by their master id
      if (id == 8 || id == 0x4C) return reg.found ? apply_date_mode(list(d.rows[0]), reg.mode) : list(d.rows[0]);
      if (id == 9 || id == 0x4D) return list(d.rows[1]);
      if (id == 10 || id == 0x4E) return reg.found ? apply_date_mode(list(d.rows[2]), reg.mode) : list(d.rows[2]);
      return std::nullopt;
    }
    case 4:  // Competition_Calendar_DatesReg16 (0x1415805B0): id 15 and its groups the group rounds (rows[0]), id 16 the knockout (rows[1]); no filter
      if (id == 15) return list(d.rows[0]);
      if (id == 16) return list(d.rows[1]);
      return std::nullopt;
    case 35:  // id 106 (Competition_Calendar_GetRoundDates case 0x6A): its three rows, verbatim
      return list(d.rows[0]);
    case 10: case 16:  // FUN_141583C50 (ids 0x22, 0x2C, 0x68 and their children) and FUN_141582350 (id 0x29 and its children), read
                       // 2026-11-29: the record's +0x308 >> 29 & 7 is 2: rows[0] (6 rows), 1: rows[1] (3 rows); else, or no record, none
      if (!reg.found) return std::vector<RoundDate>{};
      if (reg.legs == 2) return list(d.rows[0]);
      if (reg.legs == 1) return list(d.rows[1]);
      return std::vector<RoundDate>{};
    case 20:  // id 47 and its groups (0x141583830): by the legs, the other way round than cases 10 and 16
      if (!reg.found) return std::vector<RoundDate>{};
      if (reg.legs == 1) return list(d.rows[0]);
      if (reg.legs == 2) return list(d.rows[1]);
      return std::vector<RoundDate>{};
    case 62:
      return std::vector<RoundDate>{};
    default:
      return std::nullopt;
  }
}

std::vector<LeagueMatch> league_matches(const RoundTable& table, std::span<const uint32_t> teams) {
  std::vector<LeagueMatch> out;
  const uint32_t n = uint32_t(teams.size());
  if (table.empty() || n < 2) return out;
  const uint32_t rounds = league_round_count(n, uint32_t(table.size()));
  for (uint32_t r = 0; r < rounds; ++r)
    for (const auto& m : table)
      for (uint32_t i = 0; i < m.size() && i < n; ++i)
        for (uint32_t j = i + 1; j < m[i].size() && j < n; ++j) {
          const Pairing& c = m[i][j];
          if (c.round != r) continue;
          out.push_back(c.home == 1 ? LeagueMatch{r, teams[j], teams[i]} : LeagueMatch{r, teams[i], teams[j]});
        }
  return out;
}

uint32_t knockout_round_code(uint32_t bracket, uint32_t size) {
  if (size == 2) return 0x35;
  if (size == 4) return bracket > 4 ? 0x34 : 0x2e;
  if (size == 8) return bracket > 8 ? 0x33 : 0x2e;
  switch (size ? bracket / size : 0) {
    case 1: return 0x2e;
    case 2: return 0x2f;
    case 4: return 0x30;
    case 8: return 0x31;
    case 16: return 0x32;
    default: return 0x37;
  }
}

std::vector<KnockoutMatch> knockout_matches(std::span<const uint32_t> teams, std::span<const int32_t> bye_after,
                                            const std::function<bool(uint32_t round)>& single_leg) {
  std::vector<uint32_t> br;
  for (size_t i = 0; i < teams.size(); ++i) {
    br.push_back(teams[i]);
    if (i < bye_after.size() && bye_after[i]) br.push_back(kBye);
  }
  std::vector<KnockoutMatch> out;
  const uint32_t n = uint32_t(br.size());
  for (uint32_t size = n, r = 0; size > 1; size /= 2, ++r) {
    const uint32_t code = knockout_round_code(n, size);
    const bool one = single_leg(code);
    for (uint32_t t = 0; t < size / 2; ++t) {
      uint32_t home = kBye, away = kBye;
      if (r == 0) {
        home = br[2 * t]; away = br[2 * t + 1];
        if (home == kBye || away == kBye) continue;
      } else if (r == 1) {
        // side s is fed by first-round pair 2t+s; a bye in that pair means its real team is already known
        auto side = [&](uint32_t s) {
          const uint32_t a = br[2 * (2 * t + s)], b = br[2 * (2 * t + s) + 1];
          return a == kBye ? b : b == kBye ? a : kBye;
        };
        home = side(0); away = side(1);
      }
      for (uint32_t k = 0; k < (one ? 1u : 2u); ++k)
        out.push_back({code, one ? 2u : k, k == 1 ? away : home, k == 1 ? home : away, t});
    }
  }
  return out;
}

bool knockout_single_leg(uint32_t type, uint32_t date_mode, uint32_t entrants, uint32_t round) {
  switch (type) {
    case 1: case 4: return true;
    case 3:
      switch (date_mode) {
        case 0: return true;
        case 1: return round == 0x35 || round == 0x36;
        case 3: return round == 0x2e && entrants > 4;
        default: return false;
      }
    default: return false;  // types 2 and 5 are handled by regulation_single_leg
  }
}

bool regulation_single_leg(std::span<const RegulationLegInfo> regs, uint16_t id, uint32_t round) {
  const RegulationLegInfo* r = nullptr;
  for (const auto& x : regs)
    if (x.id == id) { r = &x; break; }
  if (!r) return false;
  if (r->type != 2 && r->type != 5) return knockout_single_leg(r->type, r->date_mode, r->entrants, round);
  uint32_t k = 0;
  uint16_t child = 0;
  for (const auto& x : regs) {
    if (x.parent != id) continue;
    if (k == 0) { k = x.type; child = x.id; }
    else if (x.type != k) return false;
  }
  return k != 0 && regulation_single_leg(regs, child, round);
}

int32_t match_day(std::span<const RoundDate> dates, uint32_t round, uint32_t kind) {
  for (const auto& d : dates)
    if (uint32_t(d.round) == round && uint32_t(d.flags) == kind) return d.day;
  return -1;
}

}  // namespace pes::competition
