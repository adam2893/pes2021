// Research tool (T7d-5): our ComAgent_SearchPassLayers against a probe 71 capture, pass by pass. For each logged pass k >= 2 it loads the
// EditData dump of that step's RunDay entry (editNN_<day>.bin, NN from the log name runNN.log), seeds the four layers and the generator from the log's LAYERS k block,
// marks the step's club-pass results (R lines before it) as used, runs scout::run_layer_pass and compares its result entries (player,
// club, process, try kind) in order with the game's R lines, and its accepted deals with the game's OC 0 lines.
// usage: agents_diff <PES2021.exe> <run71.log> <dump dir>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "pc/editdata.h"
#include "pc/exe_tables.h"
#include "scout/club_pass.h"

namespace {
struct R { uint32_t player, club, process, kind; };
struct Pass {
  int day = 0;
  std::array<uint32_t, 4> s{};
  std::array<pes::ml::SearchLayer, 4> layers;
  std::vector<R> before, results;  // club-pass entries of the step before the pass; the pass's entries
  int accepted = 0;
};
std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), {});
}
}  // namespace

int main(int argc, char** argv) {
  if (argc < 4) { std::fprintf(stderr, "usage: agents_diff <PES2021.exe> <run71.log> <dump dir>\n"); return 2; }
  const auto t = pes::platform::read_ml_tables(argv[1]);
  if (!t.complete()) { std::fprintf(stderr, "tables incomplete\n"); return 2; }
  std::ifstream lf(argv[2]);
  std::vector<Pass> passes;
  std::vector<R> pending;
  int day = 0, layer = -1;
  bool want_s = false, in_pass = false;
  std::string l;
  while (std::getline(lf, l)) {
    if (!l.empty() && l.back() == '\r') l.pop_back();
    unsigned a = 0, b = 0, c = 0, d = 0, e = 0;
    char h[9] = {};
    if (std::sscanf(l.c_str(), "DAY day=%u", &a) == 1) { day = int(a); in_pass = false; pending.clear(); continue; }
    if (std::sscanf(l.c_str(), "LAYERS %u", &a) == 1) {
      Pass p; p.day = day; p.before = pending; pending.clear();
      passes.push_back(p); want_s = true; in_pass = true; layer = -1; continue;
    }
    if (want_s && std::sscanf(l.c_str(), "S %x %x %x %x", &a, &b, &c, &d) == 4) { passes.back().s = {a, b, c, d}; want_s = false; continue; }
    if (in_pass && std::sscanf(l.c_str(), "LAYER %u obj=%*s d0=%*s cursor=%u kind=%u", &a, &b, &c) == 3 && a < 4) {
      auto& L = passes.back().layers[a]; L.layer = int(a); L.cursor = b; L.set = int(c); layer = int(a); continue;
    }
    if (in_pass && layer >= 0 && std::sscanf(l.c_str(), "L %u %8s", &a, h) == 2 && l.size() == 12) {
      passes.back().layers[a].clubs.push_back(uint32_t(std::strtoul(h, nullptr, 16))); continue;
    }
    if (std::sscanf(l.c_str(), "R %*u e=%x %*x %x %x %x", &a, &b, &c, &e) == 4) {
      const R r{a & 0xFFFF, b, c & 0xFF, e};
      (in_pass ? passes.back().results : pending).push_back(r);
      continue;
    }
    if (in_pass && std::sscanf(l.c_str(), "OC %*u %u", &a) == 1 && a == 0) ++passes.back().accepted;
  }
  std::printf("passes logged: %zu\n", passes.size());
  // runNN.log -> editNN_<day>.bin (probes 71 and 73)
  std::string tag = argv[2];
  tag = tag.substr(tag.find_last_of('/') + 1);
  tag = tag.substr(3, tag.find('.') - 3);
  for (size_t k = 1; k < passes.size(); ++k) {
    const Pass& p = passes[k];
    const auto dump = slurp(std::string(argv[3]) + "/edit" + tag + "_" + std::to_string(p.day) + ".bin");
    if (dump.empty()) { std::printf("pass %zu day %d: no dump\n", k + 1, p.day); continue; }
    pes::ml::World w = pes::platform::load_ml_world(dump);
    pes::competition::Xorshift128 rng;
    rng.s = p.s;
    std::vector<uint32_t> used;
    for (const R& r : p.before) used.push_back(r.player);
    auto layers = p.layers;
    const auto rep = pes::scout::run_layer_pass(w, t, rng, layers, w.agents.difficulty, used);
    std::vector<R> ours;
    for (const auto& cs : rep.searches) for (const auto& r : cs.results) ours.push_back({r.player, r.club, r.process, r.kind});
    size_t same = 0;
    while (same < ours.size() && same < p.results.size() && ours[same].player == p.results[same].player && ours[same].club == p.results[same].club &&
           ours[same].process == p.results[same].process && ours[same].kind == p.results[same].kind) ++same;
    std::printf("pass %zu day %d: game results %zu accepted %d | ours results %zu accepted %zu | equal prefix %zu, issues %zu\n", k + 1, p.day,
                p.results.size(), p.accepted, ours.size(), rep.deals.size(), same, rep.issues.size());
    for (size_t i = same; i < same + 3; ++i) {
      if (i < p.results.size()) std::printf("  game[%zu] player %u club %08x process %u kind %u\n", i, p.results[i].player, p.results[i].club, p.results[i].process, p.results[i].kind);
      if (i < ours.size()) std::printf("  ours[%zu] player %u club %08x process %u kind %u\n", i, ours[i].player, ours[i].club, ours[i].process, ours[i].kind);
    }
    // Entries for club-less players (no club roster in the pass's dump), game against ours: the free-signing share of the pass.
    const pes::ml::World w0 = pes::platform::load_ml_world(dump);
    std::vector<bool> rostered(w0.players.size());
    for (const auto& tm : w0.teams)
      if (pes::ml::is_club_team(tm)) for (uint32_t i : tm.roster) if (i < rostered.size()) rostered[i] = true;
    auto free_n = [&](const std::vector<R>& v) { size_t n = 0; for (const R& r : v) n += r.player < rostered.size() && !rostered[r.player]; return n; };
    size_t free_deals = 0;
    for (const auto& d : rep.deals) free_deals += d.player < rostered.size() && !rostered[d.player];
    std::printf("  club-less entries: game %zu ours %zu; ours accepted club-less %zu\n", free_n(p.results), free_n(ours), free_deals);
    for (const auto& s : rep.issues) std::printf("  issue: %s\n", s.c_str());
  }
  return 0;
}
