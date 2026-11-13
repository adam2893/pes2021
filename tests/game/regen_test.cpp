// Regen reset (game 0x141534CC0) against probe 48: every record that holds a younger player in dump 6 than in dump 5 (retirees,
// replaced by an age-16 version of the same player). The retiree is developed first (season development, replayed from the logged
// generator state), then reset. Abilities and the growth factor do not depend on the draw and must equal dump 6; the draw's
// only effect is the age adjustment, which must be the one the logged generator value picks. Needs PES_DATA and PES_PRIVATE.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
#include "pc/editdata.h"
#include "pc/exe_tables.h"
#include "ml/finance.h"
#include "team/regen.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

static uint32_t u32at_raw(const std::vector<uint8_t>& e, size_t o) { return uint32_t(e[o]) | uint32_t(e[o + 1]) << 8 | uint32_t(e[o + 2]) << 16 | uint32_t(e[o + 3]) << 24; }

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  const std::string exe = std::string(data) + "/../PES2021.exe", dir = std::string(priv) + "/probe48/";
  const auto tab = pes::platform::read_season_dev_tables(exe);
  const auto rt = pes::platform::read_rating_tables(exe);
  const auto rg = pes::platform::read_regen_tables(exe);
  CHECK(tab.complete() && rt.complete() && rg.complete());
  std::ifstream log(dir + "run48.log");
  if (!log) { std::printf("probe 48 files missing: skipped\n"); return 77; }
  struct Draw { uint32_t bound; uint64_t site; };
  std::vector<Draw> draws;
  pes::competition::Xorshift128 rng;
  bool in180 = false, want_state = false;
  for (std::string l; std::getline(log, l);) {
    if (!l.empty() && l.back() == 13) l.pop_back();
    if (l.rfind("DAY ", 0) == 0) { in180 = l.find("day=180 ") != std::string::npos; want_state = in180; continue; }
    if (!in180) continue;
    if (want_state && l.rfind("S ", 0) == 0) {
      for (size_t k = 0; k < 4; ++k) rng.s[k] = uint32_t(std::stoul(l.substr(2 + 9 * k, 8), nullptr, 16));
      want_state = false;
    } else if (l.rfind("B ", 0) == 0 && l.size() > 10) {
      const size_t sp = l.find(' ', 2);
      draws.push_back({uint32_t(std::stoull(l.substr(2, sp - 2))), std::stoull(l.substr(sp + 1), nullptr, 16)});
    } else if (l.rfind("N ", 0) == 0) {
      draws.push_back({0, std::stoull(l.substr(2), nullptr, 16)});
    }
  }
  size_t i0 = 0;
  while (i0 < draws.size() && draws[i0].site != 0x1412DD6E6) ++i0;
  size_t run = 0;
  while (i0 + run < draws.size() && draws[i0 + run].site == 0x1412DD6E6) ++run;
  // Generator values of the regen draws (site 0x1415351CF, bound 100) and the state before the development.
  std::vector<uint32_t> regen_roll, roll10, roll3, roll2;  // the block's draws by site: reset 0x1415351CF, keep 0x140FD1DD6, contract 0x140F2BC62, free 0x140FD22FB
  {
    auto r = rng;
    for (size_t i = 0; i < draws.size() && i < i0 + run + 3000; ++i) {
      const uint32_t v = r.below(draws[i].bound ? draws[i].bound : 1);
      if (i < i0 + run) continue;
      if (draws[i].site == 0x1415351CF) regen_roll.push_back(v);
      if (draws[i].site == 0x140FD1DD6) roll10.push_back(v);
      if (draws[i].site == 0x140F2BC62) roll3.push_back(v);
      if (draws[i].site == 0x140FD22FB) roll2.push_back(v);
    }
  }
  for (size_t i = 0; i < i0; ++i) rng.next();

  auto load = [&](const std::string& f) {
    const auto raw = slurp(dir + f);
    return raw.empty() ? pes::ml::World{} : pes::platform::load_ml_world(raw);
  };
  const pes::ml::World A = load("edit48_5.bin");
  if (A.players.empty()) { std::printf("dump 5 missing: skipped\n"); return 77; }
  const pes::ml::World B = load("edit48_6.bin");
  std::vector<uint8_t> user(A.players.size(), 0);
  for (const auto& tm : A.teams) if (tm.user) { for (uint32_t i : tm.roster) user[i] = 1; break; }

  struct Rep { size_t idx; std::array<int32_t, pes::team::kGetters> f; };
  std::vector<Rep> reps;
  for (size_t i = 0; i < A.players.size(); ++i) {
    const auto& pa = A.players[i];
    const int state = int(pa.w13c & 0xF);
    const bool repl = B.players[i].age < pa.age;
    bool skip = state == 5 || state == 6;
    if (user[i] && B.players[i].team0 == pa.team0) skip = true;
    if (state == 3 && !(pa.f14a & 8 && repl)) skip = true;
    pes::team::DevPlayer d;
    d.age = pa.age;
    for (int id = 0xE; id <= 0x27; ++id) if (id != 0x20) d.ability[size_t(pes::team::dev_ability_index(id))] = A.dev[i].f[size_t(id)];
    if (!skip) pes::team::apply_season_development_exact(d, tab, pa.age_adj, pa.growth, A.dev[i].f[0xD] != 0, rng);
    if (!repl) continue;
    Rep r{i, {}};
    std::copy_n(A.dev[i].f.begin(), r.f.size(), r.f.begin());
    for (int id = 0xE; id <= 0x27; ++id) if (id != 0x20) r.f[size_t(id)] = d.ability[size_t(pes::team::dev_ability_index(id))];
    reps.push_back(r);
  }
  // The youth pool (records 17195 on) also changes through the user's youth list; its abilities are reported, not asserted.
  long ok = 0, ok_growth = 0, ok_all = 0, n_main = 0, f13_ok = 0, wage_ok = 0, wage_n = 0, wage_stored = 0;
  const auto rawB = slurp(dir + "edit48_6.bin");
  std::vector<int> club_b(B.players.size(), -1);  // index of the club (kind != 0, not a national side) that holds the record in dump 6
  for (size_t k = 0; k < B.teams.size(); ++k)
    if (B.teams[k].kind != 0 && !B.teams[k].non_club) for (uint32_t i : B.teams[k].roster) if (club_b[i] < 0) club_b[i] = int(k);
  for (const auto& r : reps) {
    const auto& pa = A.players[r.idx];
    const auto& pb = B.players[r.idx];
    auto f = r.f;
    pes::competition::Xorshift128 dummy;
    dummy.s = {1, 2, 3, 4};
    const uint32_t nw = pes::team::regen_reset(f, pa.age, pa.growth, tab, rt, rg, A.dev[r.idx].f[0x30], dummy);
    bool eq = true;
    for (int id = 0xE; id <= 0x27; ++id) if (id != 0x20) eq = eq && f[size_t(id)] == B.dev[r.idx].f[size_t(id)];
    if (r.idx >= 17195) continue;
    ++n_main;
    {  // The reset record's f13c and wage (FUN_140EEA9C0 -> FUN_1415683B0 -> FUN_1415681C0): rating of the reset abilities, the club it stays at.
      const int rating = pes::team::player_rating(f, rt) & 0xFF;
      const int f30 = A.dev[r.idx].f[0x30];
      f13_ok += pb.f13c == pes::ml::signing_f13c(rating, f30);
      if (u32at_raw(rawB, r.idx * 0x17C + 0x170) > 0) { ++wage_stored; }  // a stored value (+0x170 > 0) takes the other branch of the rule: not ported
      else {
        pes::ml::WageInput in;
        in.rating = rating; in.f13c = pb.f13c; in.f30 = f30; in.f149 = pb.f149;
        if (club_b[r.idx] >= 0) {
          const auto& tm = B.teams[size_t(club_b[r.idx])];
          const auto it = B.club_rank_byte.find(tm.handle);
          in.team_valid = true; in.rank_byte = it != B.club_rank_byte.end() ? it->second : 0; in.tier = tm.tier;
        }
        ++wage_n;
        wage_ok += pes::ml::player_value(in) == pb.wage;
      }
    }
    ok += eq;
    ok_growth += (nw & 0x1FF) == (pb.growth & 0x1FF);
    ok_all += eq && (nw & 0x1FF) == (pb.growth & 0x1FF) && ((nw ^ pb.growth) & 0xE0FE8C00u) == 0;
  }
  std::printf("replaced %zu (records below 17195: %ld); abilities exact %ld, growth factor %ld, rest of the word apart from the age adjustment %ld\n",
              reps.size(), n_main, ok, ok_growth, ok_all);
  CHECK(reps.size() >= 800 && n_main >= 780);
  CHECK(ok == n_main && ok_growth == n_main && ok_all == n_main);
  std::printf("f13c of the reset record (signing_f13c): %ld of %ld; wage (player_value, kept: own club, free: none): %ld of %ld, %ld with a stored value skipped\n", f13_ok, n_main, wage_ok, wage_n, wage_stored);
  CHECK(f13_ok == n_main && wage_ok == wage_n && wage_n + wage_stored == n_main && wage_stored <= 3);

  // Draw order. The user's youth list takes 22 retirees first (their resets draw before the rest; B state 3, plus records 82 and 97,
  // found by alignment: the only pair that makes the rest line up); the others are handled in record order.
  auto pick = [&](uint32_t roll, int cls) {
    int sum = 0;
    for (const auto& row : rg.rows) {
      if (row[0] != std::min(cls, 7)) continue;
      for (size_t j = 0; j < 11; ++j) { sum += row[j + 1]; if (int(roll) < sum) return int(rg.adjust[j]); }
    }
    return 0;
  };
  auto badj = [&](size_t idx) { return int(int32_t(B.players[idx].growth << 4) >> 28); };
  std::vector<size_t> rest;
  for (const auto& r : reps) if ((B.players[r.idx].w13c & 0xF) != 3 && r.idx != 82 && r.idx != 97) rest.push_back(r.idx);
  CHECK(regen_roll.size() == reps.size() && rest.size() + 22 == reps.size());
  size_t adj_ok = 0;
  for (size_t k = 0; k < rest.size() && 22 + k < regen_roll.size(); ++k) adj_ok += pick(regen_roll[22 + k], A.dev[rest[k]].f[0x30]) == badj(rest[k]);
  std::printf("age adjustment from the logged Below(100), record order after the first 22: %zu of %zu\n", adj_ok, rest.size());
  CHECK(adj_ok == rest.size());
  // Kept at the club or freed: a Below(10) per retiree with a club (+0x164 of dump 5 is the club handle, all ones for none); below 8 keeps
  // him (state 0 in dump 6). The first logged draw belongs to a retiree outside this list (82 or 97).
  auto u32at = [&](const std::vector<uint8_t>& e, size_t o) { return uint32_t(e[o]) | uint32_t(e[o + 1]) << 8 | uint32_t(e[o + 2]) << 16 | uint32_t(e[o + 3]) << 24; };
  const auto rawA = slurp(dir + "edit48_5.bin");
  size_t k10 = 1, keep_ok = 0, with_club = 0;
  std::vector<size_t> freed;
  for (size_t idx : rest) {
    if (u32at(rawA, idx * 0x17C + 0x164) == 0xFFFFFFFFu) { freed.push_back(idx); continue; }
    ++with_club;
    const bool keep = k10 < roll10.size() && roll10[k10++] < 8;
    keep_ok += keep == ((B.players[idx].w13c & 0xF) == 0 && B.players[idx].contract_year != 0);
    if (!keep) freed.push_back(idx);
  }
  std::printf("kept at the club (Below(10) < 8): %zu of %zu; draws logged %zu\n", keep_ok, with_club, roll10.size());
  CHECK(with_club >= 640 && keep_ok + 10 >= with_club);
  // Contract of the players at a club: 1 + Below(3) years from the season's year, a year more when the club's contracts end on 31 January.
  size_t k3 = 0, c_ok = 0, c_n = 0;
  for (const auto& r : reps) {
    const auto& pb = B.players[r.idx];
    if ((pb.w13c & 0xF) != 0 || !pb.contract_year || k3 >= roll3.size()) continue;
    ++c_n;
    c_ok += pb.contract_year == 2022 + 1 + int(roll3[k3++]) + (pb.contract_month == 1 ? 1 : 0);
  }
  std::printf("contract years from the logged Below(3): %zu of %zu (draws logged %zu)\n", c_ok, c_n, roll3.size());
  CHECK(c_n == roll3.size() && c_ok == c_n);
  return fails ? 1 : 0;
}
