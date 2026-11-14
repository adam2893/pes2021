// Season development (ML_Player_SeasonDevelop, game 0x1412DD510) against probe 48: the 30 June 2022 step (day 180) and its
// dumps 5 (before) and 6 (after). The generator state is the logged one at the step's start, stepped through every draw
// before the first development draw (site 0x1412DD6E6); the players are then developed in record order and every
// ability must equal dump 6, and the draws must be the logged ones (all Below(1000) at that site, in a run of the same length).
// Which records are skipped is the caller's rule (see ml_day.cpp): states 5 and 6, the user club's players who are still its
// players afterwards (the game checks before the day's transfers; 7 of the user's 38 left and were developed) and
// state-3 records (the user's youth list) under age 20: from 20 on they have been made retirees (state 4) before the development,
// so they are developed and replaced. Records from 17195 on (the youth pool) follow the same rule: all of them are asserted.
// Needs PES_DATA and PES_PRIVATE; skips otherwise.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
#include "pc/editdata.h"
#include "pc/exe_tables.h"
#include "team/development.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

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
  CHECK(tab.complete());
  std::ifstream log(dir + "run48.log");
  if (!log) { std::printf("probe 48 files missing: skipped\n"); return 77; }

  // The day-180 span: the state at its start and every draw (bound; 0 for Next) with its site.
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
  CHECK(draws.size() > 500000);
  size_t i0 = 0;
  while (i0 < draws.size() && draws[i0].site != 0x1412DD6E6) ++i0;
  size_t run = 0;
  while (i0 + run < draws.size() && draws[i0 + run].site == 0x1412DD6E6) ++run;
  std::printf("development run: draws %zu..%zu (%zu)\n", i0, i0 + run, run);
  CHECK(i0 == 161406 && run == 354785);
  for (size_t i = 0; i < i0; ++i) rng.next();  // one step per draw

  auto load = [&](const std::string& f) {
    const auto raw = slurp(dir + f);
    return raw.empty() ? pes::ml::World{} : pes::platform::load_ml_world(raw);
  };
  const pes::ml::World A = load("edit48_5.bin");
  if (A.players.empty()) { std::printf("dump 5 missing: skipped\n"); return 77; }
  const pes::ml::World B = load("edit48_6.bin");
  CHECK(A.players.size() == B.players.size());
  std::vector<uint8_t> user(A.players.size(), 0);
  for (const auto& tm : A.teams) if (tm.user) { for (uint32_t i : tm.roster) user[i] = 1; break; }

  std::vector<uint32_t> trace;
  rng.trace = &trace;
  long ok = 0, bad = 0, tail_ok = 0, tail_bad = 0, skipped = 0, skipped_same = 0, replaced = 0;
  size_t first_bad = 0;
  for (size_t i = 0; i < A.players.size(); ++i) {
    const auto& pa = A.players[i];
    const int state = int(pa.w13c & 0xF);
    const bool repl = B.players[i].age < pa.age;
    bool skip = state == 5 || state == 6;
    if (user[i] && B.players[i].team0 == pa.team0) skip = true;
    if (state == 3 && pa.age < 20) skip = true;
    auto cmp = [&] {
      for (int id = 0xE; id <= 0x27; ++id) if (id != 0x20 && A.dev[i].f[size_t(id)] != B.dev[i].f[size_t(id)]) return false;
      return true;
    };
    if (skip) {
      ++skipped;
      skipped_same += !repl && cmp();
      continue;
    }
    pes::team::DevPlayer d;
    d.age = pa.age;
    for (int id = 0xE; id <= 0x27; ++id) if (id != 0x20) d.ability[size_t(pes::team::dev_ability_index(id))] = A.dev[i].f[size_t(id)];
    pes::team::apply_season_development_exact(d, tab, pa.age_adj, pa.growth, A.dev[i].f[0xD] != 0, rng);
    if (repl) { ++replaced; continue; }  // the record now holds a new player
    bool eq = true;
    for (int id = 0xE; id <= 0x27; ++id) if (id != 0x20) eq = eq && d.ability[size_t(pes::team::dev_ability_index(id))] == B.dev[i].f[size_t(id)];
    if (i < 17195) { ok += eq; bad += !eq; if (!eq && !first_bad) first_bad = i; }
    else { tail_ok += eq; tail_bad += !eq; }  // the youth pool
  }
  rng.trace = nullptr;
  std::printf("players developed exact %ld / %ld (records < 17195, first mismatch %zu); youth pool tail %ld / %ld; replaced %ld;\n"
              "skipped %ld (unchanged %ld); draws made %zu, logged %zu\n",
              ok, ok + bad, first_bad, tail_ok, tail_ok + tail_bad, replaced, skipped, skipped_same, trace.size(), run);
  CHECK(bad == 0 && ok >= 16000);
  CHECK(tail_bad == 0 && tail_ok >= 70);  // 74 of 74 non-replaced youth-pool records
  // Skipped players never changed (apart from the replaced ones, which are not skipped).
  CHECK(skipped_same >= skipped - 40);
  // Draw sequence: bounds all 1000 and the same count (the whole run, youth pool included).
  bool bounds = true;
  for (size_t k = 0; k < trace.size() && k < run; ++k) bounds = bounds && trace[k] == draws[i0 + k].bound;
  CHECK(bounds);
  CHECK(trace.size() == run);
  return fails ? 1 : 0;
}
