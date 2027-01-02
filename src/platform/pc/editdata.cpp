#include "pc/editdata.h"

#include <algorithm>
#include <cstring>
#include <stdexcept>

namespace pes::platform {

namespace {
constexpr size_t kTeams = 0xADF4BC, kTeamSize = 0x690;        // team records
constexpr size_t kPlayerSize = 0x17C;                         // player records from offset 0
constexpr size_t kFormations = 0xC4CA0C, kFormationSize = 600, kFormationCount = 0xD0BCF0;  // the coaches' records
constexpr size_t kRegs = 0xC12E9C, kRegSize = 0x314, kRegCount = 0xD0BCF4;
constexpr size_t kMatches = 0xE9FF08, kMatchSize = 0x254, kMatchCount = 13000;

uint32_t u32(const std::vector<uint8_t>& e, size_t o) {
  if (o + 4 > e.size()) throw std::runtime_error("EditData read out of range");
  uint32_t v;
  std::memcpy(&v, &e[o], 4);
  return v;
}
uint16_t u16(const std::vector<uint8_t>& e, size_t o) { return uint16_t(u32(e, o) & 0xFFFF); }
uint64_t u64(const std::vector<uint8_t>& e, size_t o) { return u32(e, o) | (uint64_t(u32(e, o + 4)) << 32); }

// Player_GetField (0x1414C66C0) ids 0..0x28 on an in-memory player record.
std::array<int32_t, pes::team::kGetters> getters(const std::vector<uint8_t>& e, size_t p) {
  auto d = [&](int i) { return u32(e, p + size_t(4 * i)); };
  std::array<int32_t, pes::team::kGetters> g{};
  g[0] = int32_t(d(1) >> 28);
  for (int k = 1; k <= 3; ++k) g[size_t(k)] = int32_t(d(7) >> (25 + 2 * (k - 1)) & 3);
  for (int k = 4; k <= 11; ++k) g[size_t(k)] = int32_t(d(8) >> (2 * (k - 4)) & 3);
  g[0xC] = int32_t(u16(e, p + 0x22) & 3);
  g[0xD] = int32_t(d(8) >> 18 & 3);
  g[0xE] = int32_t(e[p + 3] & 0x7F);
  const int sev[] = {0xF, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x1B, 0x1C, 0x1D, 0x1E, 0x1F,
                     0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27};
  for (int n = 0; n < 24; ++n) g[size_t(sev[n])] = int32_t(d(1 + n / 4) >> (7 * (n % 4)) & 0x7F);
  g[0x20] = int32_t(d(8) >> 20 & 3);
  g[0x28] = int32_t(d(5) >> 28 & 7);
  return g;
}
pes::team::Tactics read_tactics(const std::vector<uint8_t>& e, size_t f) {  // of the coach's record at f
  pes::team::Tactics t;
  for (size_t i = 0; i < t.blocks.size(); ++i) std::copy_n(&e[f + 0x40 + i * t.blocks[i].kSize], t.blocks[i].kSize, t.blocks[i].bytes.begin());
  std::copy_n(&e[f + 0x248], t.takers.size(), t.takers.begin());
  std::copy_n(&e[f + 0x24E], t.joins.size(), t.joins.begin());
  t.support = {e[f + 0x252], e[f + 0x253], e[f + 0x254], e[f + 0x255], e[f + 0x256], e[f + 0x257]};
  return t;
}
}  // namespace

pes::match::SimTeam load_sim_team(const std::vector<uint8_t>& e, uint32_t handle) {
  const size_t t = kTeams + (handle & 0x3FFF) * kTeamSize;
  if (u32(e, t) != handle) throw std::runtime_error("team record does not hold the handle");
  pes::match::SimTeam s;
  const size_t n = u16(e, t + 0x426) & 0x7F;
  for (size_t k = 0; k < n; ++k) {
    const size_t p = (u64(e, t + 0x14C + 8 * k) & 0xFFFF) * kPlayerSize;
    pes::match::SimPlayer pl;
    pl.g = getters(e, p);
    pl.cond = e[p + 0x147] & 7;
    pl.stamina = e[p + 0x146] & 0x7F;
    pl.available = e[p + 0x148] == 0;
    pl.post_draw = (e[p + 0x14A] & 1) == 0;
    s.roster.push_back(pl);
  }
  const size_t f = kFormations + u16(e, t + 0x28C) * kFormationSize;
  for (size_t k = 0; k < 11; ++k) {
    s.pos[k] = e[f + 0x40 + k];
    s.slots[k] = e[f + 0x220 + k];
  }
  s.cpu = e[t + 0x41D] == 0xFF;
  s.post_count = u32(e, t + 0x424) >> 16 & 0x7F;
  return s;
}

std::vector<pes::team::RollTeam> load_roll_teams(const std::vector<uint8_t>& e) {
  std::vector<pes::team::RollTeam> out;
  const size_t nteams = u32(e, 0xD0BCEC);
  for (size_t i = 0; i < nteams; ++i) {
    const size_t t = kTeams + i * kTeamSize;
    pes::team::RollTeam rt;
    rt.skipped = (u32(e, t + 0x420) & 0x1C000000) != 0 || (e[t + 0x41C] & 0x7F) == 0x7B;
    rt.user_club = e[t + 0x41D] != 0xFF;
    const size_t f = kFormations + u16(e, t + 0x28C) * kFormationSize;
    const size_t n = u32(e, t + 0x424) >> 16 & 0x7F;
    for (size_t k = 0; k < n; ++k) {
      const size_t p = (u64(e, t + 0x14C + 8 * k) & 0xFFFF) * kPlayerSize;
      pes::team::RollPlayer pl;
      pl.id = uint32_t(p / kPlayerSize);
      pl.age = int(u32(e, p + 28) & 63);
      pl.available = e[p + 0x148] == 0;
      size_t slot = 40;  // first formation slot holding roster index k
      for (size_t s = 0; s < 40; ++s) if (e[f + 0x220 + s] == k) { slot = s; break; }
      pl.in_xi = slot < 11;
      rt.roster.push_back(pl);
    }
    out.push_back(std::move(rt));
  }
  return out;
}

std::vector<pes::team::DevSamplePlayer> load_dev_players(const std::vector<uint8_t>& e) {
  std::vector<pes::team::DevSamplePlayer> out;
  const size_t n = u32(e, 0xD0BCE8), nteams = u32(e, 0xD0BCEC);
  for (size_t i = 0; i < n; ++i) {
    const size_t p = i * kPlayerSize;
    pes::team::DevSamplePlayer d;
    d.present = u32(e, p + 0x30) != 0;
    d.state = int(u32(e, p + 0x13C) & 0xF);
    d.phase = e[p + 0x150];
    d.bucket = int(u32(e, p + 0x140) >> 30);
    d.progress = e[p + 0x155];
    for (size_t k = 0; k < 4; ++k) d.pairs[k] = int8_t(e[p + 0x151 + k]);
    d.phase_mark = int(u32(e, p + 0x140) & 0x7F);
    const auto g = getters(e, p);
    std::copy(g.begin(), g.end(), d.f.begin());
    auto dw = [&](int k) { return u32(e, p + size_t(4 * k)); };
    d.f[0x29] = int32_t(dw(8) >> 22 & 3);
    d.f[0x2C] = e[p + 0x23] & 3;
    d.f[0x2D] = int32_t(dw(7) & 0x3F);
    d.f[0x30] = int32_t(dw(6) >> 28 & 7);
    d.f[0x3B] = int32_t(dw(7) >> 11 & 0x1F);  // Player_GetField 0x3B, the playing style (PlayerDev_TrainingCapPairs' key)
    // Player_GetField 0x3C..0x3F (decompile of 0x1414C66C0): single bits, read by MLUser_Player_InitTraining's skill marks (ids 60..107)
    d.f[0x3C] = int32_t(dw(6) >> 31);
    d.f[0x3D] = int32_t(dw(7) >> 31);
    d.f[0x3E] = int32_t(dw(8) >> 30 & 1);
    d.f[0x3F] = int32_t(dw(8) >> 31);
    for (int k = 0x40; k < 0x60; ++k) d.f[size_t(k)] = int32_t(dw(9) >> (k - 0x40) & 1);
    for (int k = 0x60; k < 0x80; ++k) d.f[size_t(k)] = int32_t(dw(10) >> (k - 0x60) & 1);
    out.push_back(d);
  }
  // The first team with a user flag; its roster players are the user's.
  for (size_t i = 0; i < nteams; ++i) {
    const size_t t = kTeams + i * kTeamSize;
    if (e[t + 0x41D] == 0xFF) continue;
    for (size_t k = 0, c = u16(e, t + 0x426) & 0x7F; k < c; ++k) {
      const size_t id = u64(e, t + 0x14C + 8 * k) & 0xFFFF;
      if (id < out.size()) out[id].user_club = true;
    }
    break;
  }
  return out;
}

namespace {
pes::ml::TeamSearchFields read_team_search_fields(const std::vector<uint8_t>& e, size_t t) {
  pes::ml::TeamSearchFields f;
  f.w63c = u32(e, t + 0x63C);
  f.w598 = int32_t(u32(e, t + 0x598));
  f.w648 = int32_t(u32(e, t + 0x648));
  f.preset_transfer = int32_t(u32(e, t + 0x644));
  for (size_t k = 0; k < 3; ++k) {
    f.region3[k] = u16(e, t + 0x664 + 2 * k);
    f.league_slot[k] = u32(e, t + 0x678 + 4 * k);
    f.league_value[k] = u32(e, t + 0x66C + 4 * k);
    f.link_a[k] = u32(e, t + 0x658 + 4 * k);
    f.link_b[k] = u32(e, t + 0x630 + 4 * k);
    f.related[k] = u32(e, t + 0x684 + 4 * k);
  }
  return f;
}
}  // namespace

// One of the 100 notes of a player's diary (56 bytes): {date, marks of a competition, team and move, role, .., kind (+36), regulation, prize, .., count and rank}.
static std::optional<pes::ml::ManagerHistory::Note> read_note(const std::vector<uint8_t>& e, size_t o) {
  using Note = pes::ml::ManagerHistory::Note;
  using enum Note::What;
  Note n{.date = u32(e, o)};
  if (n.date == 0 || pes::ml::is_invalid_date(n.date)) return std::nullopt;
  switch (u32(e, o + 36)) {
    case 1:
      n.competition = u16(e, o + 4);
      n.what = e[o + 10] ? best_eleven : e[o + 9] ? top_assists : e[o + 8] ? top_scorer : e[o + 7] ? best_player : title;
      n.number = uint16_t(n.what == top_scorer || n.what == top_assists ? u32(e, o + 12) : 0);
      return n;
    case 2: n.what = prize; n.number = u16(e, o + 44); return n;
    case 3:
      n.team = u32(e, o + 16);
      switch (u32(e, o + 20)) {
        case 1: case 6: n.what = signed_for; return n;
        case 2: n.what = on_loan_to; return n;
        case 3: n.what = registered; n.team = 0xFFFFFFFFu; return n;
        case 5: n.what = left; return n;
        case 7: n.what = retired; n.team = 0xFFFFFFFFu; return n;
        default: return std::nullopt;
      }
    case 4: n.what = role; n.number = u16(e, o + 24); return n;
    case 5: case 6:
      n.what = u32(e, o + 36) == 5 ? goals_rank : assists_rank;
      n.competition = u16(e, o + 40);
      n.number = uint16_t(u32(e, o + 52) >> 8 & 0x3FF);
      n.rank = e[o + 52];
      return n;
    default: return std::nullopt;
  }
}
// The manager's seasons (200 x 2,020 bytes, the free ones without a date), titles (70 competitions x 200 dates) and registered or ticked favourites (among
// the 80 development entries of 0x15FC bytes, their mark bits at +16: 1 not seen yet, 2 registered, 8 ticked).
static pes::ml::ManagerHistory read_history(const std::vector<uint8_t>& e) {
  using pes::ml::ManagerHistory;
  constexpr size_t kSeasons = 0x17B59E4, kSeason = 2020, kTitles = 0x1798CA8, kTitleRow = 1608, kDevelopment = 0x1719B84, kDevelopmentEntry = 0x15FC;
  ManagerHistory h;
  if (e.size() < kSeasons + 200 * kSeason) return h;
  for (size_t o = kSeasons; o < kSeasons + 200 * kSeason; o += kSeason) {
    if (pes::ml::is_invalid_date(u32(e, o)) || u32(e, o) == 0) break;
    ManagerHistory::Season s{.began = u32(e, o), .ends = u32(e, o + 4), .club = u32(e, o + 8), .in_a_row = e[o + 2017]};
    for (size_t r = o + 12; r < o + 192; r += 12)
      if (u16(e, r + 4) != 0xFFFF) s.results.push_back({u16(e, r + 4), e[r + 6], e[r + 7]});
    for (size_t p = o + 192; p < o + 192 + 64 * 16; p += 16) {
      if (u32(e, p + 4) == 0) continue;
      const uint32_t marks = u32(e, p + 12);
      s.squad.push_back({u32(e, p), ManagerHistory::Fate(marks & 0x1F), uint8_t(marks >> 5 & 0xF), (marks & 0x800) != 0, (marks & 0x200) != 0, (marks & 0x400) != 0,
                         (marks & 0x1000) != 0});
    }
    h.seasons.push_back(std::move(s));
  }
  for (size_t o = kTitles; o < kTitles + 70 * kTitleRow; o += kTitleRow)
    for (size_t k = 0; k < 200 && u16(e, o) != 0xFFFF; ++k)
      if (const uint32_t date = u32(e, o + 804 + 4 * k); date != 0 && !pes::ml::is_invalid_date(date)) h.titles.push_back({u16(e, o), u32(e, o + 4 + 4 * k), date, e[o + 1604] != 0});
  std::ranges::stable_sort(h.titles, [](const auto& a, const auto& b) { return a.date != b.date && pes::ml::date_before(a.date, b.date); });
  for (size_t o = kDevelopment; o < kDevelopment + 80 * kDevelopmentEntry; o += kDevelopmentEntry) {
    ManagerHistory::Diary& d = h.diaries.emplace_back();
    if (u32(e, o + 4) == 0 || !(e[o + 16] & 0x12) || (e[o + 18] & 3)) continue;   // free, or not one with a diary
    d = {u32(e, o), (e[o + 16] & 8) != 0, (e[o + 16] & 2) != 0, (e[o + 16] & 3) == 3, {}};
    for (size_t n = o + 24; n < o + 24 + 100 * 56; n += 56)
      if (const auto what = read_note(e, n)) d.notes.push_back(*what);
    std::ranges::stable_sort(d.notes, pes::ml::date_before, &ManagerHistory::Note::date);
  }
  return h;
}

pes::ml::World load_ml_world(const std::vector<uint8_t>& e) {
  pes::ml::World w;
  w.dev = load_dev_players(e);
  for (size_t i = 0; i < w.dev.size(); ++i) {
    const size_t p = i * kPlayerSize;
    pes::ml::Player pl;
    pl.age = int(u32(e, p + 28) & 63);
    pl.cond = e[p + 0x147] & 7;
    pl.stamina = e[p + 0x146] & 0x7F;
    pl.f147 = uint8_t(e[p + 0x147] & 0xF8);
    pl.days_out = e[p + 0x148];
    pl.morale = int(u32(e, p + 0x13C) >> 18 & 0x7F);
    pl.f13c = u32(e, p + 0x13C) >> 6 & 0xFFF;
    pl.wage = int32_t(u32(e, p + 0x15C));
    if (u16(e, p + 0x138) != 0xFFFF) { pl.contract_year = u16(e, p + 0x138); pl.contract_month = e[p + 0x13A]; }
    pl.f149 = e[p + 0x149];
    pl.f14a = e[p + 0x14A];
    if (u16(e, p + 0x16C) != 0xFFFF) pl.loan_end = u32(e, p + 0x16C);  // cleared: 0xFFFF (2 bytes) or 0xFFFFFFFF
    pl.loan_owner = u32(e, p + 0x160);
    pl.club164 = u32(e, p + 0x164);
    pl.f144 = u16(e, p + 0x144);
    pl.f148 = u32(e, p + 0x148) & 0xFF000000u;  // bytes 0..2 are days_out, f149 and f14a alone (C26a, C26do, C26-f149)
    pl.team0 = u32(e, p + 0x12C);
    pl.id30 = u32(e, p + 0x30);
    pl.shirt_wanted = uint16_t(u32(e, p + 0x140) >> 7 & 0x3FF);
    pl.nation_shirt_wanted = uint16_t(u32(e, p + 0x140) >> 17 & 0x3FF);
    pl.joined = u32(e, p + 0x168);
    pl.home_club = u32(e, p + 0x14C);
    pl.w13c = u32(e, p + 0x13C);
    pl.stored_wage = u32(e, p + 0x170);
    pl.stored_value = u32(e, p + 0x174);
    pl.stored_age = e[p + 0x178];
    pl.stored_rating = e[p + 0x179];
    {
      const uint32_t gw = u32(e, 0x1676324 + (i < 0x61A9 ? 4 * i : 0));  // the game reads entry 0 for an index past the table
      pl.growth = gw;
      if (i < 0x61A9) { const int v = int(gw >> 24 & 0xF); pl.age_adj = v >= 8 ? v - 16 : v; }
    }
    w.players.push_back(pl);
  }
  const size_t nteams = u32(e, 0xD0BCEC);
  for (size_t i = 0; i < nteams; ++i) {
    const size_t t = kTeams + i * kTeamSize;
    pes::ml::Team tm;
    tm.handle = u32(e, t);
    tm.kind = e[t + 0x41C] & 0x7F;
    tm.user = e[t + 0x41D] != 0xFF;
    if (tm.user && w.manager_club == 0xFFFFFFFFu) w.manager_club = tm.handle;
    tm.roll_skipped = (u32(e, t + 0x420) & 0x1C000000) != 0 || tm.kind == 0x7B;
    tm.national = (u32(e, t + 0x420) & 0x1C000000) == 0x4000000;
    tm.non_club = (u32(e, t + 0x420) & 0x1C000000) != 0;
    tm.pool_first = (u32(e, t + 0x420) >> 25 & 1) != 0;
    tm.parent = u32(e, t + 0x628);
    tm.tier = int(u32(e, t + 0x63C) >> 5 & 0xF);
    tm.country = u16(e, t + 0x418);
    tm.stadium = u16(e, t + 0x294);
    for (size_t k = 0; k < 3; ++k) {  // the squad mix (scout/squad_mix.h)
      tm.mix_region[k] = u16(e, t + 0x64C + 2 * k);
      tm.mix_region_share[k] = e[t + 0x652 + k];
      tm.mix_age_share[k] = e[t + 0x655 + k];
    }
    if (u32(e, t + 0x290) != 0) tm.coach = u16(e, t + 0x28C);
    const size_t f = kFormations + u16(e, t + 0x28C) * kFormationSize;
    tm.tactics = read_tactics(e, f);
    for (size_t k = 0; k < 40; ++k) tm.slots[k] = e[f + 0x220 + k];
    tm.captain = e[f + 0x251];
    for (size_t k = 0, n = u32(e, t + 0x424) >> 16 & 0x7F; k < n; ++k) {
      const size_t id = u64(e, t + 0x14C + 8 * k) & 0xFFFF;
      if (id >= w.players.size()) continue;
      tm.roster.push_back(uint32_t(id));
      if (is_club_team(tm)) w.players[id].shirt = u16(e, t + 0x29A + 2 * k);
      else if (tm.national) w.players[id].nation_shirt = u16(e, t + 0x29A + 2 * k);
    }
    tm.search = read_team_search_fields(e, t);
    for (size_t k = 0; k < tm.competitions.size(); ++k) {  // +0x2EC: 15 competition slots of 0x14 bytes
      const size_t s = t + 0x2EC + k * 0x14;
      auto& c = tm.competitions[k];
      c.reg = u16(e, s);
      c.points = e[s + 2]; c.played = e[s + 3]; c.wins = e[s + 4]; c.draws = e[s + 5]; c.losses = e[s + 6]; c.away_wins = e[s + 7];
      c.goals_for = int32_t(u32(e, s + 8)); c.goals_against = int32_t(u32(e, s + 0xC)); c.away_goals = int32_t(u32(e, s + 0x10));
    }
    w.teams.push_back(std::move(tm));
  }
  for (size_t i = 0, n = std::min<size_t>(u32(e, kFormationCount), (kFormationCount - kFormations) / kFormationSize); i < n; ++i) {
    const size_t f = kFormations + i * kFormationSize;
    pes::ml::Coach c;
    c.id = u32(e, f + 4);
    c.favoured = (u32(e, f + 0x38) >> 14 & 1) != 0;
    if (!pes::ml::team_of_coach(w, uint16_t(i))) {  // else the line-up is the team's
      c.tactics = read_tactics(e, f);
      std::copy_n(&e[f + 0x220], c.slots.size(), c.slots.begin());
      c.captain = e[f + 0x251];
    }
    w.coaches.push_back(c);
  }
  uint32_t uh = 0xFFFFFFFFu;
  for (const auto& tm : w.teams) if (tm.user) { uh = tm.handle; break; }
  auto user_handle_of = [&](uint32_t h, uint32_t a) { return uh != 0xFFFFFFFFu && (h == uh || a == uh); };
  for (size_t i = 0; i < kMatchCount; ++i) {
    const size_t o = kMatches + i * kMatchSize;
    pes::ml::Match m;
    m.date = u32(e, o + 8);
    if (!pes::ml::has_date(m.date)) continue;
    m.record = uint32_t(i);
    m.reg = int(u32(e, o + 4) & 0xFFFF);
    m.round = int(u32(e, o + 4) >> 16 & 0xFFF);
    m.night = e[o + 0xC] != 0;  // kick-off words of Competition_Calendar_FileMatchOnDay: +0xC night flag, +0x10 hour, +0x11 minute, +0x12 venue
    m.hour = e[o + 0x10];
    m.minute = e[o + 0x11];
    m.venue = u16(e, o + 0x12);
    m.home = u32(e, o + 0x14);
    m.away = u32(e, o + 0x18);
    m.rules = load_tie_rules(e, o);
    m.recorded = (u32(e, o + 4) >> 30 & 1) != 0;
    m.fin_done = m.recorded;
    if (m.recorded)  // +0x1C home, +0x1D home et, +0x1E home pen, +0x1F away, +0x20 away et, +0x21 away pen
      m.goals = {e[o + 0x1C], e[o + 0x1F], e[o + 0x1D], e[o + 0x20], e[o + 0x1E], e[o + 0x21]};
    // Lineup at +0x24: 2 x 17 entries of 16 bytes {u64 player ref, ..., u32 flags at +0xC}; bit 22 = played
    // (FUN_14154E940 reads the latest such match before today).
    if (m.recorded) {
      m.has_result = true;
      for (size_t s = 0; s < 34; ++s) {
        const size_t l = o + 0x24 + 16 * s;
        const uint32_t fl = u32(e, l + 0xC);
        m.result[s / 17][s % 17] = {u64(e, l), int(fl & 0x7F), int(fl >> 7 & 0x7F), (fl >> 22 & 1) != 0, e[l + 8], e[l + 9], uint8_t(fl >> 14 & 0xF)};
      }
    }
    if (m.recorded && user_handle_of(m.home, m.away))  // user matches: the played XI (gate scale)
      for (size_t s = 0; s < 34; ++s)
        if (const auto& p = m.result[s / 17][s % 17]; p.played && (p.ref >> 32) != 0 && (p.ref & 0xFFFF) < w.players.size())
          m.lineup[s / 17].push_back(uint32_t(p.ref & 0xFFFF));
    w.matches.push_back(m);
  }
  if (e.size() > 0x17893F4) w.club_team_lineup = e[0x17893F4] != 0;  // the start type (World::club_team_lineup)
  constexpr size_t kTraining = 0x1676324 + 0x493EC, kTrainingEntry = 0x170;  // the user player table (World::TrainingEntry)
  if (e.size() >= kTraining + 82 * kTrainingEntry)
    for (size_t i = 0; i < 82; ++i) {
      const size_t o = kTraining + i * kTrainingEntry;
      pes::ml::World::TrainingEntry t;
      t.ref = u64(e, o);
      t.kind = int32_t(u32(e, o + 0xF8));
      for (size_t k = 0; k < 7; ++k) t.weights[k] = int8_t(e[o + 0xFC + k]);
      t.b103 = e[o + 0x103];
      t.b104 = e[o + 0x104];
      t.appearances = int32_t(u32(e, o + 0x10C));
      t.since_phase = int32_t(u32(e, o + 0x110));
      t.top_ratings = int32_t(u32(e, o + 0x138));
      t.from_youth = u32(e, o + 0x13C) == 3;
      t.style = int32_t(u32(e, o + 0x158));
      t.style_progress = int32_t(u32(e, o + 0x15C));
      t.style_progress0 = int32_t(u32(e, o + 0x160));
      t.skill = int32_t(u32(e, o + 0x154));
      t.month_rating = int32_t(u32(e, o + 0x164));
      for (size_t k = 0; k < t.acc.size(); ++k) t.acc[k] = int16_t(e[o + 0x16 + 2 * k] | e[o + 0x17 + 2 * k] << 8);
      w.training.push_back(t);
    }
  constexpr size_t kRatings = 0x1676324 + 0x72B24, kRatingRow = 0xC0;  // the ratings of each half year, in rows of their own order
  if (e.size() >= kRatings + 82 * kRatingRow)
    for (size_t i = 0; i < 82; ++i)
      for (auto& t : w.training)
        if (const size_t o = kRatings + i * kRatingRow; t.ref >> 32 && t.ref == u64(e, o)) std::copy_n(e.begin() + ptrdiff_t(o + 9), t.ratings.size(), t.ratings.begin());
  if (e.size() >= 0x16ECBCC + 8) w.training_hold_key = u64(e, 0x16ECBCC);
  constexpr size_t kMessages = 0x1798AB0 + 0x80A98, kMessage = 0x38;  // the manager's message store (World::Message)
  if (e.size() >= kMessages + 200 * kMessage)
    for (size_t i = 0; i < 200; ++i) {
      const size_t o = kMessages + i * kMessage;
      pes::ml::World::Message m;
      m.id = u32(e, o);
      m.a = u64(e, o + 0x4); m.b = u64(e, o + 0xC); m.c = u64(e, o + 0x14);
      m.team = u32(e, o + 0x1C);
      m.w20 = u16(e, o + 0x20); m.pad22 = {e[o + 0x22], e[o + 0x23]}; m.w24 = u32(e, o + 0x24);
      m.w28 = u16(e, o + 0x28); m.w2a = u16(e, o + 0x2A); m.w2c = u32(e, o + 0x2C);
      m.w30 = u16(e, o + 0x30); m.pad32 = {e[o + 0x32], e[o + 0x33]}; m.date = u32(e, o + 0x34);
      w.messages.push_back(m);
    }
  if (constexpr size_t kEleven = 0x1836370; e.size() >= kEleven + 0x748 && u16(e, kEleven) != 0xFFFF) {
    w.monthly_eleven.reg = u16(e, kEleven);
    w.monthly_eleven.date = u32(e, kEleven + 0x744);
    for (size_t o = kEleven + 4; o < kEleven + 4 + 92 * 20; o += 20)
      if (const uint32_t kind = u32(e, o); kind != 14)  // 14: a free entry
        w.monthly_eleven.entries.push_back({int(kind), u32(e, o + 4), u32(e, o + 12), u16(e, o + 16), u16(e, o + 18)});
  }
  if (constexpr size_t kYears = 0x1824478, kYear = 0x17D8; e.size() >= kYears + 6 * kYear)
    for (size_t o = kYears; o < kYears + 6 * kYear; o += kYear) {
      if (u32(e, o) >= w.players_of_year.size()) continue;  // 6: a free record
      auto& y = w.players_of_year[u32(e, o)];
      y.year = int(u32(e, o + 4));
      for (size_t k = 0; k < 3; ++k)
        for (const auto& [list, at] : {std::pair{&y.published, o + 8 + 16 * k}, std::pair{&y.decided, o + 0x38 + 16 * k}})
          if (u32(e, at + 4) != 0) (*list)[k] = {u16(e, at), u32(e, at + 8), int(u32(e, at + 12))};
      for (size_t c = o + 0x68; c < o + kYear && u32(e, c + 4) != 0; c += 20) y.noted.push_back({u16(e, c), int(u32(e, c + 12)), u16(e, c + 16)});
    }
  if (constexpr size_t kRecent = 0x1798BA8; e.size() >= kRecent + 8 * pes::ml::kRecentCoaches)
    for (size_t o = kRecent; o < kRecent + 8 * pes::ml::kRecentCoaches; o += 8)
      if (u16(e, o) != pes::ml::kNoCoach) w.recent_coaches.push_back(u16(e, o));
  if (constexpr size_t kPrize = 0x182D388; e.size() >= kPrize + 0x6C) {
    auto& y = w.coach_of_year;
    for (const auto& [prize, o] : {std::pair{&y.published, kPrize}, std::pair{&y.decided, kPrize + 0x14}}) *prize = {u16(e, o), u32(e, o + 8), u32(e, o + 12)};
    y.year = int(u32(e, kPrize + 0x10));
    for (size_t i = 0; i < y.winners.size(); ++i)
      if (const size_t o = kPrize + 0x24 + 0x18 * i; u16(e, o) != pes::ml::kNoCoach) y.winners[i] = {u16(e, o), e[o + 0x14] != 0xFF};
  }
  if (e.size() >= 0x181ED24) w.treble_noted = (u32(e, 0x181ED20) >> 29 & 1) != 0;
  if (e.size() >= 0x1798BA8) {
    auto& f = w.followers;
    f.total = u32(e, 0x1798B8C), f.previous = u32(e, 0x1798B90), f.date = u32(e, 0x1798B94);
    f.player = u64(e, 0x1798B98), f.team = u32(e, 0x1798BA0), f.point_factor = e[0x1798BA4];
  }
  if (constexpr size_t kTitles = 0x1876C38, kEntry = 0x98; e.size() >= kTitles + 7 * kEntry)
    for (size_t o = kTitles; o < kTitles + 7 * kEntry; o += kEntry) {
      constexpr uint32_t kNotAtStake = 4;
      constexpr size_t kTitle = 0xC, kGroup = 0xC + 4 * 20;   // of seven outcomes the first and the fifth
      const auto race = [&](size_t outcome) { return pes::ml::TitleRace{u16(e, o), u32(e, o + 4), uint8_t(u32(e, o + outcome + 4)), uint8_t(u32(e, o + outcome + 8))}; };
      if (u16(e, o) == 0xFFFF) continue;
      if (u32(e, o + kTitle + 4) != kNotAtStake) w.title_races.push_back(race(kTitle));
      if (u32(e, o + kGroup + 4) != kNotAtStake) w.group_races.push_back(race(kGroup));
    }
  if (constexpr size_t kHistory = 0x17B59E0, kEntry = 2020; e.size() >= kHistory + 200 * kEntry)  // the entries up to the first without a start date
    for (size_t i = 0; i < 200 && u32(e, kHistory + i * kEntry + 4) != pes::ml::kDateInvalid; ++i)
      w.job.previous_club = std::exchange(w.job.season_club, u32(e, kHistory + i * kEntry + 0xC));
  if (constexpr size_t kPosts = 0x17B578C; e.size() >= kPosts + 400)
    for (size_t i = 0; i < 20; ++i) {
      const size_t o = kPosts + 20 * i;
      (i < 10 ? w.job.clubs[i] : w.job.nations[i - 10]) = {u32(e, o), u32(e, o + 4), u32(e, o + 8), u32(e, o + 12), u16(e, o + 16), u16(e, o + 18)};
    }
  if (e.size() >= 0x1798AC0) w.job.club_left = u32(e, 0x1798AB8), w.job.squad_nation = u32(e, 0x1798ABC), w.job.took_over = e[0x1795D24] != 0;
  if (e.size() >= 0x17B578C) w.job.dismissed = u32(e, 0x17B5788) >> 31 != 0, w.job.last_match = u16(e, 0x17894B8);
  if (e.size() >= 0x16F0748) {  // user-club finance block
    auto& f = w.finance;
    f.loaded = true;
    f.transfer = int32_t(u32(e, 0x16ECBF4));
    f.transfer_snapshot = int32_t(u32(e, 0x16ECC04));
    f.wage = int32_t(u32(e, 0x16ECC08));
    f.headroom = int32_t(u32(e, 0x16ECC10));
    if (e.size() > 0x1798B84) f.fans = u32(e, 0x1798B80);
    if (e.size() >= 0x16F0764 + 34 * 12)
      for (size_t i = 0; i < 34; ++i) f.pending.push_back({u64(e, 0x16F0764 + i * 12), int32_t(u32(e, 0x16F0764 + i * 12 + 8))});
    // A7 path E fields (session 106): last fee, wage commitment and the ledger (100 x 52 bytes at +0x16EF2D4: ref +0, amount +0x20,
    // kind +0x24; player id 0 = free). Trailing free entries are not held (World::Finance::ledger).
    f.last_fee = int32_t(u32(e, 0x16ECBF8));
    f.wage_commit = int32_t(u32(e, 0x16ECC0C));
    if (e.size() >= 0x16EF2D4 + 100 * 52) {
      for (size_t k = 0; k < 100; ++k) {
        const size_t o = 0x16EF2D4 + 52 * k;
        f.ledger.push_back({u64(e, o), int32_t(u32(e, o + 0x20)), int32_t(u32(e, o + 0x24))});
      }
      while (!f.ledger.empty() && (f.ledger.back().ref >> 32) == 0) f.ledger.pop_back();
    }
    if (e.size() > 0x1789488) f.level = e[0x1789487];
    for (size_t k = 0, n = std::min<size_t>(u32(e, 0x1673488), 750); k < n; ++k)
      for (const auto& tm : w.teams)
        if (tm.user && u32(e, 0x16705A8 + 16 * k) == tm.handle && !f.has_rank) { f.has_rank = true; f.rank_byte = e[0x16705A8 + 16 * k + 0xE]; f.rank_pos = int32_t(u32(e, 0x16705A8 + 16 * k + 4)); }
    f.season_a = int32_t(u32(e, 0x16ECC20));
    f.season_b = int32_t(u32(e, 0x16ECC24));
    f.fan_income = int32_t(u32(e, 0x16ECC28));
    for (size_t k = 0; k < 40; ++k)
      if (const size_t o = 0x16EE854 + 52 * k; u32(e, o + 4)) f.merchandise.push_back({u64(e, o), int32_t(u32(e, o + 8))});
    const auto notice = [&](size_t o) {   // kinds 1 to 5; 6: none (0, a resale share, is never paid)
      using Kind = pes::ml::World::Finance::Notice::Kind;
      const uint32_t kind = u32(e, o);
      if (kind < 1 || kind > 5) return pes::ml::World::Finance::Notice{};
      return pes::ml::World::Finance::Notice{Kind(kind), kind == 5 ? int32_t(std::bit_cast<float>(u32(e, o + 20))) : kind == 2 || kind == 3 ? int32_t(u16(e, o + 16)) : 0};
    };
    f.notice = notice(0x16F0ADC);
    f.settled.notice = notice(0x16F0B0C);
    f.first_month_told = e[0x1795D40] != 0;
    f.settled.expense = int32_t(u32(e, 0x16EF2D0));
    f.settled.expense_dest = int32_t(u32(e, 0x16F0760));
    f.season_date = u32(e, 0x16F0724);
    for (size_t i = 0; i < 6; ++i) {
      f.items[i] = int32_t(u32(e, 0x16EF29C + 4 * i));
      f.dest[i] = int32_t(u32(e, 0x16F072C + 4 * i));
      f.settled.items[i] = int32_t(u32(e, 0x16EF2B8 + 4 * i));
      f.settled.dest[i] = int32_t(u32(e, 0x16F0748 + 4 * i));
    }
    f.expense = int32_t(u32(e, 0x16EF2B4));
    f.expense_dest = int32_t(u32(e, 0x16F0744));
    for (size_t k = 0, n = std::min<size_t>(u32(e, 0x1673488), 750); k < n; ++k)
      w.club_rank_byte[u32(e, 0x16705A8 + 16 * k)] = e[0x16705A8 + 16 * k + 0xE];
    // Per-competition records: 300 x 0x18 bytes at +0x16ECC30 (reg i16 at +0, -1 = free).
    for (size_t k = 0; k < 300; ++k) {
      const size_t o = 0x16ECC30 + 24 * k;
      pes::ml::World::Finance::Entry en;
      en.reg = int(int16_t(u16(e, o)));
      en.stage = int32_t(u32(e, o + 4));
      en.prize = int32_t(u32(e, o + 8));
      en.bonus = int32_t(u32(e, o + 0xC));
      en.gate = int32_t(u32(e, o + 0x10));
      en.done = e[o + 0x14] != 0;
      f.entries.push_back(en);
    }
    for (size_t k = 0; k < 100; ++k) {
      const size_t o = 0x1818404 + 0x2C * k;
      auto& r = w.objectives[k];
      r.state = int32_t(u32(e, o));
      r.started = u32(e, o + 4);
      r.decided = u32(e, o + 8);
      r.reg = u16(e, o + 0xC);
      r.team = u32(e, o + 0x10);
      r.squad_ref = u32(e, o + 0x14) | uint64_t(u32(e, o + 0x18)) << 32;
      r.id_bits = u32(e, o + 0x1C);
      r.news = u32(e, o + 0x20);
      r.flag = e[o + 0x24];
      r.bits = u32(e, o + 0x28);
    }
  }
  w.date = u32(e, 0x1642A24);
  w.day = int(u32(e, 0x1642A1C) & 0xFFFF);
  w.year = int(w.date & 0xFFFF);
  w.duty_from = u32(e, 0x1789474);
  w.august_start = e[0x1795D25] != 0;
  w.season_month = e[0x1789470];
  w.agents.difficulty = e[0x1789485];
  w.scene_active = e[0x178947C] != 0;
  w.contract_gate = e[0x1789488] != 0;
  w.renewal_setting = e[0x1789486];
  w.transfer_stops = u32(e, 0x1789480);  // ML setting "Stops during transfer window" (0 in every dump)
  if (e.size() > 0x181ED29) {  // the transfer deadline day (ml/deadline_day.h; 0 in every dump)
    w.deadline_hours = u32(e, 0x1795DBC);
    w.deadline_started = e[0x181ED29];
  }
  w.season_start = u32(e, 0x178946C);
  for (size_t o = 0x1675158; o < 0x1675158 + 69 * 44; o += 44)   // the use of the squad; a free row has no id
    if (const uint64_t ref = u64(e, o); ref >> 32) w.squad_use.push_back({uint32_t(ref & 0xFFFF), {u16(e, o + 8), u16(e, o + 20)}, {u16(e, o + 10), u16(e, o + 22)}, {u16(e, o + 16), u16(e, o + 28)}, {u16(e, o + 18), u16(e, o + 30)}});
  for (size_t o = 0x1675D34; o < 0x1675D34 + 100 * 8; o += 8)   // the players whose talks have news; a free place has no id
    if (u32(e, o + 4) != 0) w.deals.unseen.push_back(u16(e, o));
  w.manager_offers.club_unseen = e[0x1795DC0 + 52] != 0;
  w.manager_offers.nation_unseen = e[0x1795DC0 + 104] != 0;
  w.user_wake_date = u32(e, 0x1674D94);
  w.user_club_old_rank = int32_t(u32(e, 0x181C108));
  w.club_job = u32(e, 0x1798AB0);
  w.national_job = u32(e, 0x1798AB4);
  w.job.country = u16(e, 0x1789464);
  w.job.figure = u32(e, 0x17B54D8);
  w.auto_save = e[0x17894FC] != 0;
  {
    const uint32_t a = u32(e, 0x17B5784), b = u32(e, 0x17B5788);  // manager record +0x2B0, +0x2B4
    w.streaks = {uint16_t(a & 0xFFF), uint16_t(a >> 12 & 0xFFF), uint16_t(b & 0xFFFF), uint16_t(b >> 16 & 0xFFF)};
  }
  w.history = read_history(e);
  w.history.squad_club = w.manager_club;
  // Day table (EditData +0x16038A8, 0x2C4 per day of year): 280 match-id shorts, match count at +0x230, then
  // event entries {u16 type, i16 param, u32 date} up to type 0x3F. Events of the current year only.
  constexpr size_t kDayTable = 0x16038A8, kDaySize = 0x2C4;
  for (size_t i = 0; i < u32(e, kRegCount); ++i)
  {
    const int id = int16_t(u16(e, kRegs + i * kRegSize));
    if (id == 2) w.reg2_teams = e[kRegs + i * kRegSize + 0x30A];
    w.regs.push_back({id, e[kRegs + i * kRegSize + 0x30A]});
    const size_t ro = kRegs + i * kRegSize;
    w.reg_words[id] = {u32(e, ro + 0x300), u32(e, ro + 0x304), u32(e, ro + 0x30C), u32(e, ro + 0x308),
                       int(int16_t(u16(e, ro + 0x76))), int(u32(e, ro + 0x80)), int(u32(e, ro + 0x84)), int(int16_t(u16(e, ro + 0x7E))), u32(e, ro + 0x230),
                       u32(e, ro + 0x2F8), int(int16_t(u16(e, ro + 0x78)))};
    // Live team list: u32 handles at +0x170, count = +0x30A & 0x7F (at most 102 fit before +0x308).
    std::vector<uint32_t> live;
    for (size_t k = 0, n = std::min<size_t>(e[ro + 0x30A] & 0x7F, 102); k < n; ++k) live.push_back(u32(e, ro + 0x170 + 4 * k));
    if (!live.empty()) w.reg_teams[id] = live;
    // Stored next-season list (Competition_Season_StoreEntrants): u32 handles at +0x234, count = +0x30C bits 22..28 (read back by
    // 0x141353C90; probe 40 dump 14 holds regs 2, 3, 5 and 7, probe 45 the December regs 8, 9 and 15).
    std::vector<uint32_t> stored;
    for (size_t k = 0, n = std::min<size_t>(u32(e, ro + 0x30C) >> 22 & 0x7F, (0x300 - 0x234) / 4); k < n; ++k) stored.push_back(u32(e, ro + 0x234 + 4 * k));
    if (!stored.empty()) w.next_entrants[id] = stored;
    // League-type regulations (period bits 23-28 of +0x308 passing mask 0xF9C2) key the group draw's associations by
    // row +0x7C (the regulation id when -1).
    const uint32_t period = u32(e, ro + 0x308) >> 23 & 0x3F;
    if (period < 16 && (0xF9C2u >> period & 1)) {
      const int k7c = int16_t(u16(e, ro + 0x7C));
      w.league_keys.push_back({k7c != -1 ? k7c : id, live});
    }
  }
  // Competition-entry key lists: 0x7B keys, team ids at +0xD0BD04 + (key * 0x2EE + i) * 4, counts at +0x5A168 + 2 * key.
  for (size_t k = 0; k < 0x7B; ++k) {
    const size_t n = std::min<size_t>(u16(e, 0xD0BD04 + 0x5A168 + 2 * k), 0x2EE);
    for (size_t i = 0; i < n; ++i) w.entry_keys[int(k)].push_back(u32(e, 0xD0BD04 + (k * 0x2EE + i) * 4));
  }
  // Stadium ids (200-byte records at +0x18378A0, count at +0x183AB68, id u16 at +4) and the stadium / regulation-kind /
  // weight table (8-byte entries at +0x183B0F8, count at +0x183C098: u16 id, byte kind at +4, weight bits 8-14 of +4).
  for (size_t k = 0, n = std::min<size_t>(u32(e, 0x183AB68), 64); k < n; ++k) w.venue.stadiums.push_back(u16(e, 0x18378A0 + 200 * k + 4));
  for (size_t k = 0, n = std::min<size_t>(u32(e, 0x183C098), 500); k < n; ++k) {
    const size_t o = 0x183B0F8 + 8 * k;
    w.venue.pairs.push_back({u16(e, o), e[o + 4], int(u32(e, o + 4) >> 8 & 0x7F)});
  }
  // National ranking (EditData +0x167348C, 16-byte entries: handle, rank; count at +0x1674D8C).
  for (size_t k = 0, n = std::min<size_t>(u32(e, 0x1674D8C), 400); k < n; ++k) w.nation_ranking.push_back({u32(e, 0x167348C + 16 * k), u32(e, 0x167348C + 16 * k + 4)});
  // Club-ranking table (EditData +0x16705A8, 16-byte entries, handle at +0, count at +0x1673488).
  for (size_t k = 0, n = std::min<size_t>(u32(e, 0x1673488), 4096); k < n; ++k) {
    const size_t o = 0x16705A8 + 16 * k;
    w.club_ranking.push_back(u32(e, o));
    w.club_rank_points.push_back({int16_t(u16(e, o + 8)), int16_t(u16(e, o + 0xA)), int16_t(u16(e, o + 0xC))});
  }
  // Squad meter table (EditData +0x1674D98, 40 entries of 0x18 bytes): player ref (index u16 at +0, id dword at +4; id 0 = free), meter byte at +8.
  for (size_t k = 0; k < 40; ++k) {
    const size_t o = 0x1674D98 + 0x18 * k;
    if (u32(e, o + 4) != 0) w.squad_meter.rows[k] = {u16(e, o), e[o + 8], e[o + 9]};
  }
  w.day_matches.assign(366, {});
  for (size_t d = 0; d < 366; ++d) {
    const size_t o = kDayTable + d * kDaySize;
    const uint32_t c = u32(e, o + 0x230);
    for (size_t k = 0; k < c && k < 280; ++k) w.day_matches[d].push_back(int16_t(u16(e, o + 2 * k)));
  }
  // The day table's event slots, as they are (the one authoritative calendar, ml/calendar.h): 365 rows x 18 {type, param, date}.
  w.calendar.assign(365, pes::ml::CalendarRow{});
  w.own_fake_slots = e[0x1789466] != 0;
  for (size_t d = 0; d < 365; ++d)
    for (size_t k = 0; k < 18; ++k) {
      const size_t o = kDayTable + d * kDaySize + 0x234 + 8 * k;
      w.calendar[d][k] = pes::ml::CalendarSlot{u16(e, o), u16(e, o + 2), u32(e, o + 4)};
    }
  return w;
}

uint32_t load_ml_date(const std::vector<uint8_t>& e) { return u32(e, 0x1642A24); }

pes::competition::TieRules load_tie_rules(const std::vector<uint8_t>& e, size_t m) {
  const uint32_t w = u32(e, m + 4);
  const int16_t reg = int16_t(w & 0xFFFF);
  pes::competition::TieRules r;
  r.leg = int(w >> 28 & 3);
  uint32_t flags = 0;
  for (size_t i = 0; i < u32(e, kRegCount); ++i)
    if (int16_t(u16(e, kRegs + i * kRegSize)) == reg) { flags = u32(e, kRegs + i * kRegSize + 0x304); break; }
  const bool special = (reg == 10 || reg == 0x4E) && (w & 0xFFF0000) == 0x350000;
  r.penalties = r.leg != 0 && (flags >> 3 & 1);
  r.extra_time = r.leg != 0 && ((flags >> 4 & 1) || (special && r.leg == 1));
  r.away_goals = (w >> 28 & 1) && !special && (flags >> 5 & 1);
  if (r.leg == 1) {
    // The first leg: leg 0 of the same regulation and round with the sides swapped (ml::legs_of_one_tie on the raw records).
    for (size_t q = kMatches; q < kMatches + kMatchCount * kMatchSize; q += kMatchSize)
      if (u16(e, q) != 0xFFFF && u32(e, q + 4) << 4 == w << 4 && (u32(e, q + 4) >> 28 & 3) == 0 && u32(e, q + 0x14) == u32(e, m + 0x18) &&
          u32(e, q + 0x18) == u32(e, m + 0x14)) {
        r.first_home = e[q + 0x1F] + e[q + 0x20];  // this match's home side played away in the first leg
        r.first_away = e[q + 0x1C] + e[q + 0x1D];
        break;
      }
  }
  return r;
}


namespace {
uint32_t rd32(const uint8_t* b) { return b[0] | uint32_t(b[1]) << 8 | uint32_t(b[2]) << 16 | uint32_t(b[3]) << 24; }
uint64_t rd64(const uint8_t* b) { return rd32(b) | uint64_t(rd32(b + 4)) << 32; }
void wr32(uint8_t* b, uint32_t v) { for (int i = 0; i < 4; ++i) b[i] = uint8_t(v >> (8 * i)); }
void wr64(uint8_t* b, uint64_t v) { wr32(b, uint32_t(v)); wr32(b + 4, uint32_t(v >> 32)); }
constexpr size_t kScoutEntry = 0x1C;
}  // namespace

pes::scout::ScoutRecord load_scout_record(const uint8_t* b) {
  pes::scout::ScoutRecord r;
  r.ref = rd64(b);
  r.w8 = rd32(b + 8);
  r.position = rd32(b + 0xC);
  r.kind = rd32(b + 0x10);
  r.flags = rd32(b + 0x14);
  r.mode = rd32(b + 0x18);
  r.w1c = rd32(b + 0x1C);
  for (size_t i = 0; i < 16; ++i) {
    const uint8_t* e = b + 0x20 + i * kScoutEntry;
    auto& s = r.slots[i];
    s.ref = rd64(e); s.code = rd32(e + 8); s.grade = rd32(e + 0xC); s.date = rd32(e + 0x10); s.club = rd32(e + 0x14);
    s.flag = e[0x18];
    std::copy(e + 0x19, e + 0x1C, s.pad.begin());
  }
  r.last_day = rd32(b + 0x1E0);
  return r;
}

void store_scout_record(const pes::scout::ScoutRecord& r, uint8_t* b) {
  wr64(b, r.ref); wr32(b + 8, r.w8); wr32(b + 0xC, r.position); wr32(b + 0x10, r.kind); wr32(b + 0x14, r.flags);
  wr32(b + 0x18, r.mode); wr32(b + 0x1C, r.w1c);
  for (size_t i = 0; i < 16; ++i) {
    uint8_t* e = b + 0x20 + i * kScoutEntry;
    const auto& s = r.slots[i];
    wr64(e, s.ref); wr32(e + 8, s.code); wr32(e + 0xC, s.grade); wr32(e + 0x10, s.date); wr32(e + 0x14, s.club);
    e[0x18] = s.flag;
    std::copy(s.pad.begin(), s.pad.end(), e + 0x19);
  }
  wr32(b + 0x1E0, r.last_day);
}

pes::scout::ScoutBlock load_scout_block(const std::vector<uint8_t>& b) {
  pes::scout::ScoutBlock k;
  if (b.size() < 0x5AC + 32 * kScoutEntry) throw std::runtime_error("scout block: fewer than 0x92C bytes");
  for (size_t r = 0; r < 3; ++r) k.records[r] = load_scout_record(b.data() + r * 0x1E4);
  for (size_t i = 0; i < 32; ++i) {
    const uint8_t* e = b.data() + 0x5AC + i * kScoutEntry;
    auto& s = k.tracked[i];
    s.ref = rd64(e); s.code = rd32(e + 8); s.grade = rd32(e + 0xC); s.date = rd32(e + 0x10); s.club = rd32(e + 0x14);
    s.flag = e[0x18];
    std::copy(e + 0x19, e + 0x1C, s.pad.begin());
  }
  return k;  // the +0xA68 list starts empty and the +0xE8 ratings at zero (runtime state, probe 81 leg A)
}

pes::scout::ScoutTables load_scout_edit_tables(const std::vector<uint8_t>& e) {
  pes::scout::ScoutTables t;
  constexpr size_t kCountries = 0x1843F20, kCountryCount = 0x184B5E0;
  if (e.size() < kCountryCount + 4) return t;
  const size_t n = u32(e, kCountryCount);
  for (size_t i = 0; i < n; ++i) {
    const uint32_t word = u32(e, kCountries + i * 0x4C + 0x48);
    if (i == 0) t.first_country_region = uint8_t(word >> 22 & 7);
    t.country_region.emplace(word & 0x1FF, uint8_t(word >> 22 & 7));  // the binary search finds one record per id
  }
  return t;
}

}  // namespace pes::platform
