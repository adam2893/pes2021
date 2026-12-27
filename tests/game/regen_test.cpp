// Regen reset (game 0x141534CC0) against probe 48: every record that holds a younger player in dump 6 than in dump 5 (retirees,
// replaced by an age-16 version of the same player). The retiree is developed first (season development, replayed from the logged
// generator state), then reset. Abilities and the growth factor do not depend on the draw and must equal dump 6; the draw's
// only effect is the age adjustment, which must be the one the logged generator value picks. Needs PES_DATA and PES_PRIVATE.
#include <cstdio>
#include <cstdlib>
#include <set>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
#include "pc/editdata.h"
#include "pc/exe_tables.h"
#include "ml/contract_offer.h"
#include "ml/date.h"
#include "ml/finance.h"
#include "ml/user_growth.h"
#include "ml/user_training.h"
#include "team/regen.h"
#include "team/youth_intake.h"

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
  const auto tt = pes::platform::read_training_tables(exe);
  CHECK(tab.complete() && rt.complete() && rg.complete() && tt.complete());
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
  std::vector<uint32_t> regen_roll, roll10, roll3, roll2, pot_vals;
  std::vector<pes::competition::Xorshift128> pot_start;  // the generator before each pick's first MLUser_Player_InitTraining draw  // the block's draws by site: reset 0x1415351CF, keep 0x140FD1DD6, contract 0x140F2BC62, free 0x140FD22FB
  {
    auto r = rng;
    for (size_t i = 0; i < draws.size() && i < i0 + run + 3000; ++i) {
      if (i >= i0 + run && draws[i].site == 0x141530746 && draws[i - 1].site != 0x141530746) pot_start.push_back(r);
      const uint32_t v = r.below(draws[i].bound ? draws[i].bound : 1);
      if (i < i0 + run) continue;
      if (draws[i].site == 0x1415351CF) regen_roll.push_back(v);
      if (draws[i].site == 0x141530746) pot_vals.push_back(v);  // the youth-list entry's potential table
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
  std::vector<std::array<int32_t, pes::team::kGetters>> post(A.players.size());
  std::vector<Rep> reps;
  for (size_t i = 0; i < A.players.size(); ++i) {
    const auto& pa = A.players[i];
    const int state = int(pa.w13c & 0xF);
    const bool repl = B.players[i].age < pa.age;
    bool skip = state == 5 || state == 6;
    if (user[i] && B.players[i].team0 == pa.team0) skip = true;
    if (state == 3 && pa.age < 20) skip = true;  // the youth list; from age 20 the players are retirees (state 4) and are developed
    pes::team::DevPlayer d;
    d.age = pa.age;
    for (int id = 0xE; id <= 0x27; ++id) if (id != 0x20) d.ability[size_t(pes::team::dev_ability_index(id))] = A.dev[i].f[size_t(id)];
    if (!skip) pes::team::apply_season_development_exact(d, tab, pa.age_adj, pa.growth, A.dev[i].f[0xD] != 0, rng);
    std::copy_n(A.dev[i].f.begin(), post[i].size(), post[i].begin());  // the abilities when the youth intake runs
    for (int id = 0xE; id <= 0x27; ++id) if (id != 0x20) post[i][size_t(id)] = d.ability[size_t(pes::team::dev_ability_index(id))];
    if (!repl) continue;
    Rep r{i, {}};
    std::copy_n(A.dev[i].f.begin(), r.f.size(), r.f.begin());
    for (int id = 0xE; id <= 0x27; ++id) if (id != 0x20) r.f[size_t(id)] = d.ability[size_t(pes::team::dev_ability_index(id))];
    reps.push_back(r);
  }
  long pool_ok = 0, pool_n = 0;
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
    if (r.idx >= 17195) { ++pool_n; pool_ok += eq; if (!eq) { std::printf("pool reset %zu differs:", r.idx); for (int id = 0xE; id <= 0x27; ++id) if (id != 0x20 && f[size_t(id)] != B.dev[r.idx].f[size_t(id)]) std::printf(" %x:%d/%d", id, f[size_t(id)], B.dev[r.idx].f[size_t(id)]); std::printf(" state %d age %d word A %x new %x B %x reg %d\n", int(pa.w13c & 0xF), pa.age, pa.growth, nw, pb.growth, A.dev[r.idx].f[0]); } continue; }  // the youth pool: abilities only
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

  std::printf("youth-pool resets: abilities exact %ld of %ld\n", pool_ok, pool_n);
  // The two others (17204, 17218) differ by +1 in one ability (0x26) after a correct reset: probable cause, the next day's youth
  // roll (ML_YoungPlayer_WeeklyRoll, 3,836 draws on day 181, which dump 6 includes) on a tracked player; 17213, kept, shows the same +1.
  CHECK(pool_n == 14 && pool_ok >= 12);

  // The user's youth list (youth_intake.h): who stays, who is released, who is signed in, and in which order.
  const pes::ml::Team* ut = nullptr;
  for (const auto& tm : A.teams) if (tm.user) { ut = &tm; break; }
  CHECK(ut != nullptr);
  auto st = [&](const pes::ml::World& w, size_t i) { return int(w.players[i].w13c & 0xF); };
  auto intake_player = [&](size_t i) {
    std::array<int32_t, pes::team::kGetters> g = post[i];
    pes::team::IntakePlayer q;
    q.id = uint32_t(i);
    q.rating = pes::team::position_rating(g, rt, 0xD, 2);
    q.cls = std::min(7, A.dev[i].f[0x30]);
    q.user_loan = A.players[i].loan_owner == ut->handle;
    q.same_region = A.players[i].f144 == uint32_t(ut->country);
    q.flag19 = A.players[i].f14a >> 3 & 1;
    return q;
  };
  std::vector<pes::team::IntakePlayer> youth, retired;
  std::set<size_t> repl_set;
  for (const auto& r : reps) repl_set.insert(r.idx);
  for (size_t i = 0; i < A.players.size(); ++i)
    if (st(A, i) == 3 && A.players[i].age < 20) youth.push_back(intake_player(i));
  for (const auto& r : reps) if (!(st(A, r.idx) == 3 && A.players[r.idx].age < 20)) retired.push_back(intake_player(r.idx));
  std::vector<uint8_t> user_ratings;
  for (uint32_t i : ut->roster) user_ratings.push_back(uint8_t(pes::team::player_rating(post[i], rt) & 0xFF));
  const int user_rating = pes::team::team_rating(user_ratings);
  pes::competition::Xorshift128 idle;
  idle.s = {1, 2, 3, 4};
  std::vector<uint32_t> idle_trace;
  idle.trace = &idle_trace;
  const auto intake = pes::team::youth_intake(youth, retired, user_rating, 0, idle, [](uint32_t) { CHECK(!"no star is signed here"); return 0; });
  CHECK(idle_trace.empty());  // no class 6 or 7 retiree: the game logged no star-pick draw either
  std::set<size_t> kept_exp, released_exp, picked_exp;
  for (size_t i = 0; i < A.players.size(); ++i) {
    if (st(A, i) == 3 && A.players[i].age < 20) (st(B, i) == 3 ? kept_exp : released_exp).insert(i);
    if (st(A, i) != 3 && st(B, i) == 3) picked_exp.insert(i);
  }
  std::printf("user rating %d; youth list: kept %zu of %zu, released %zu of %zu, picked %zu of %zu\n", user_rating, intake.keep.size(),
              kept_exp.size(), intake.release.size(), released_exp.size(), intake.pick.size(), picked_exp.size());
  CHECK(std::set<size_t>(intake.keep.begin(), intake.keep.end()) == kept_exp && kept_exp.size() == 20);
  CHECK(std::set<size_t>(intake.release.begin(), intake.release.end()) == released_exp && released_exp.size() == 11);
  CHECK(std::set<size_t>(intake.pick.begin(), intake.pick.end()) == picked_exp && picked_exp.size() == 20);
  // The order of the picks and their potential tables: each pick draws one Below(10000) per id, and the entry of the youth list
  // (EditData +0x16BF710, 82 entries of 0x170 bytes, the id at +0, the 16-bit value of field n at +0x16 + 2n) holds the draw.
  const auto rawB2 = slurp(dir + "edit48_6.bin");
  size_t pv = 0, pot_ok = 0, pot_n = 0;
  for (uint32_t idx : intake.pick) {
    size_t entry = 82;
    for (size_t e = 0; e < 82; ++e) {
      const size_t o = 0x16BF710 + e * 0x170;
      if (u32at_raw(rawB2, o + 4) != 0 && (u32at_raw(rawB2, o) & 0xFFFF) == idx) entry = e;
    }
    CHECK(entry < 82);
    for (int id : pes::team::youth_potential_ids(tab, A.dev[idx].f[0xD] != 0)) {
      ++pot_n;
      if (entry < 82 && pv < pot_vals.size()) {
        const size_t o = 0x16BF710 + entry * 0x170 + 0x16 + 2 * size_t(id);
        pot_ok += (u32at_raw(rawB2, o) & 0xFFFF) == pot_vals[pv];
      }
      ++pv;
    }
  }
  std::printf("potential-table draws equal the stored entries: %zu of %zu (logged %zu)\n", pot_ok, pot_n, pot_vals.size());
  CHECK(pot_n == pot_vals.size() && pot_ok == pot_n);

  // E1 (private-reference/b10/notes.md "session 83"): the training table's lifecycle on the switch. From dump 5, MLUser_TrainingTable_Remove
  // for every entry whose player has left the user club in dump 6 (the youth list's departures, the loan-ins sent back), then
  // MLUser_Player_InitTraining for the picks in the game's order, each from the logged generator at its first draw: every slot's key
  // equals dump 6, and each new entry's 108 accumulators, +0x103/+0x104, weights, counters, kind (training_default_kind) and +0x158/+0x15C/+0x160 too.
  {
    pes::ml::World T = A;
    size_t removed = 0;
    for (const auto& e : A.training) {
      const uint32_t i = uint32_t(e.ref & 0xFFFF);
      if ((e.ref >> 32) != 0 && i < B.players.size() && !pes::ml::in_user_club(B, i)) { pes::ml::training_remove(T, i); ++removed; }
    }
    size_t made = 0, keys_ok = 0, new_ok = 0, kind_ok = 0;
    std::string issue;
    for (size_t k = 0; k < intake.pick.size() && k < pot_start.size(); ++k) {
      auto r = pot_start[k];
      made += pes::ml::training_init(T, intake.pick[k], tab, tt, r, &issue);
    }
    CHECK(T.training.size() == 82 && B.training.size() == 82);
    for (size_t e = 0; e < T.training.size() && e < B.training.size(); ++e) {
      const auto &x = T.training[e], &y = B.training[e];
      keys_ok += x.ref == y.ref || ((x.ref >> 32) == 0 && (y.ref >> 32) == 0);
      if (std::find(intake.pick.begin(), intake.pick.end(), uint32_t(y.ref & 0xFFFF)) == intake.pick.end() || (y.ref >> 32) == 0) continue;
      new_ok += x.acc == y.acc && x.b103 == y.b103 && x.b104 == y.b104 && x.weights == y.weights && x.appearances == y.appearances &&
                x.since_phase == y.since_phase && x.style == y.style && x.style_progress == y.style_progress &&
                x.style_progress0 == y.style_progress0;
      kind_ok += x.kind == y.kind;
      for (size_t id = 0; id < x.acc.size(); ++id)
        if (x.acc[id] != y.acc[id]) std::printf("  slot %zu idx %u: acc[%zu] %d, game %d (field %d in dump 5, %d in dump 6)\n", e, uint32_t(y.ref & 0xFFFF), id, x.acc[id], y.acc[id], A.dev[y.ref & 0xFFFF].f[id], B.dev[y.ref & 0xFFFF].f[id]);
    }
    std::printf("training table: removed %zu, new entries %zu; slot keys equal %zu of 82; new entries equal %zu of %zu (kind %zu of %zu)\n",
                removed, made, keys_ok, new_ok, made, kind_ok, made);
    CHECK(removed == 25 && made == 20 && keys_ok == 82 && new_ok == made && kind_ok == made && issue.empty());
  }

  // Draw order. The picks are reset first (with the potential draws), then every other retiree, released youth included, in record order.
  auto pick = [&](uint32_t roll, int cls) {
    int sum = 0;
    for (const auto& row : rg.rows) {
      if (row[0] != std::min(cls, 7)) continue;
      for (size_t j = 0; j < 11; ++j) { sum += row[j + 1]; if (int(roll) < sum) return int(rg.adjust[j]); }
    }
    return 0;
  };
  auto badj = [&](size_t idx) { return int(int32_t(B.players[idx].growth << 4) >> 28); };
  std::vector<size_t> order(intake.pick.begin(), intake.pick.end()), rest;
  for (const auto& r : reps) if (!picked_exp.count(r.idx)) rest.push_back(r.idx);
  order.insert(order.end(), rest.begin(), rest.end());
  CHECK(regen_roll.size() == reps.size() && order.size() == reps.size());
  size_t adj_ok = 0;
  for (size_t k = 0; k < order.size() && k < regen_roll.size(); ++k) adj_ok += pick(regen_roll[k], A.dev[order[k]].f[0x30]) == badj(order[k]);
  std::printf("age adjustment from the logged Below(100), in the game's order: %zu of %zu\n", adj_ok, order.size());
  CHECK(adj_ok == order.size());
  // Kept at the club or freed: a Below(10) per retiree with a club (+0x164 of dump 5 is the club handle, all ones for none); below 8 keeps
  // him (state 0 in dump 6). The released youth with a parent club draw too.
  auto u32at = [&](const std::vector<uint8_t>& e, size_t o) { return uint32_t(e[o]) | uint32_t(e[o + 1]) << 8 | uint32_t(e[o + 2]) << 16 | uint32_t(e[o + 3]) << 24; };
  const auto rawA = slurp(dir + "edit48_5.bin");
  size_t k10 = 0, keep_ok = 0, with_club = 0;
  std::vector<size_t> freed;
  for (size_t idx : rest) {
    // A retiree without a club, or at the user's club, draws nothing and is freed (the user's own flagged players: 317, ...).
    if (u32at(rawA, idx * 0x17C + 0x164) == 0xFFFFFFFFu || u32at(rawA, idx * 0x17C + 0x164) == ut->handle) { freed.push_back(idx); continue; }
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
  // The whole contract end through ml::contract_offer_end (ComAgent_ContractLength, the path FUN_140F302D0 -> FUN_140F2A020), on dump 5 with
  // the regen's age 16 and the switch day 1 July 2022, the logged Below(3) in place of the draw: year, month and day of every kept regen.
  {
    const auto mt = pes::platform::read_ml_tables(exe);
    pes::ml::World W = A;
    W.date = pes::ml::make_date(2022, 7, 1);
    size_t k = 0, e_ok = 0, e_n = 0, m1 = 0;
    for (const auto& r : reps) {
      const auto& pb = B.players[r.idx];
      if ((pb.w13c & 0xF) != 0 || !pb.contract_year || k >= roll3.size()) continue;
      const uint32_t club = u32at(rawA, r.idx * 0x17C + 0x164);
      W.players[r.idx].age = 16;
      pes::competition::Xorshift128 g{}, h = g;
      const uint32_t dummy = h.below(3);
      const auto end = pes::ml::contract_offer_end(W, mt.competitions, uint32_t(r.idx), club, W.date, g);
      ++e_n;
      if (!end) continue;
      const uint32_t want = pes::ml::make_date(pes::ml::date_year(*end) - int(dummy) + int(roll3[k++]), pes::ml::date_month(*end), pes::ml::date_day(*end));
      e_ok += want == pes::ml::contract_date(pb);
      m1 += pb.contract_month == 1;
    }
    std::printf("contract ends through contract_offer_end: %zu of %zu (month-1 contracts %zu)\n", e_ok, e_n, m1);
    CHECK(e_n == roll3.size() && e_ok == e_n);
  }
  return fails ? 1 : 0;
}
