// S1d package D: the players of the year against captures taken in the days after a decision (EditData +0x1824478). The step of that day runs on the
// World of the capture with the date set back; the best players of the leagues come from the port's own season_awards on the same matches. The
// generator's state of the day is not known, and up to nine players are level on the most points: a step is right when one of the states tried gives the
// captured result (players, their order, clubs and votes), and the number of states that took is printed.
// The World's candidates: best players of leagues whose matches are gone count 3 points less in the port, so points may be 3 lower.
// Skips (77) without PES_DATA / PES_PRIVATE.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <string>

#include "ml/awards.h"
#include "ml/date.h"
#include "ml/ml_day.h"
#include "ml/players_of_year.h"
#include "ml/regulation_queries.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

namespace {
using pes::ml::World;
using Kind = World::PlayerOfYear::Kind;

std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}

struct Case { const char* capture; uint32_t day; Kind kind; const char* what; const char* noted = nullptr; };  // noted: an earlier capture with the list kept in June
const Case kCases[] = {
    {"probe40/edit40_2.bin", pes::ml::make_date(2021, 5, 30), Kind::Uefa, "decided"},
    {"probe47/edit47_1.bin", pes::ml::make_date(2022, 5, 30), Kind::Uefa, "decided"},
    {"probe114/out/edit114_20230613.bin", pes::ml::make_date(2023, 5, 30), Kind::Uefa, "decided"},
    {"probe40/edit40_18.bin", pes::ml::make_date(2021, 6, 28), Kind::Conmebol, "noted"},
    {"probe106/out/edit106_d0.bin", pes::ml::make_date(2022, 6, 28), Kind::Conmebol, "noted"},
    {"probe114/out/edit114_20230629.bin", pes::ml::make_date(2023, 6, 28), Kind::Conmebol, "noted"},
    {"probe45/edit45_19.bin", pes::ml::make_date(2021, 12, 28), Kind::Afc, "decided"},
    {"probe114/out/edit114_20231229.bin", pes::ml::make_date(2023, 12, 28), Kind::Afc, "decided"},
    {"probe45/edit45_20.bin", pes::ml::make_date(2021, 12, 29), Kind::Conmebol, "decided", "probe45/edit45_1.bin"},
    {"probe114/out/edit114_20231230.bin", pes::ml::make_date(2023, 12, 29), Kind::Conmebol, "decided", "probe114/out/edit114_20231103.bin"},
};

void make_awards(World& w, const pes::ml::MlTables& t, uint32_t until) {
  const uint32_t today = w.date;
  for (const auto& [reg, n] : w.regs) {
    if (!pes::ml::gives_awards(t, reg) || !pes::ml::regulation_complete(w, reg)) continue;
    uint32_t last = 0;  // none for the whole of a split season, whose matches belong to its parts
    for (const auto& m : w.matches) if (m.reg == reg && (last == 0 || pes::ml::date_before(last, m.date))) last = m.date;
    if (last != 0 && pes::ml::date_before(until, last)) continue;
    w.date = last != 0 ? last : until;
    w.awards[reg] = pes::ml::season_awards(w, t, reg);
  }
  w.date = today;
}
}  // namespace

int main(int argc, char**) {
  const bool verbose = argc > 1;
  const char *data = std::getenv("PES_DATA"), *priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE not set: skipped\n"); return 77; }
  const auto t = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  int bad = 0;
  for (const Case& c : kCases) {
    const auto e = slurp(std::string(priv) + "/" + c.capture);
    if (e.empty()) { std::printf("FAIL: %s missing\n", c.capture); return 1; }
    World start = pes::platform::load_ml_world(e);
    const World::PlayerOfYear game = start.players_of_year[size_t(c.kind)];
    make_awards(start, t, c.day);
    start.date = c.day;
    auto& noted = start.players_of_year[size_t(c.kind)].noted;
    noted.clear();
    if (c.noted) noted = pes::platform::load_ml_world(slurp(std::string(priv) + "/" + c.noted)).players_of_year[size_t(c.kind)].noted;
    const auto before = start.players_of_year;
    World& w = start;
    bool right = false;
    uint32_t tried = 0;
    constexpr uint32_t kStates = 20000;
    for (uint32_t k = 0; k < kStates && !right; ++k, ++tried) {
      w.players_of_year = before;
      pes::competition::Xorshift128 rng;
      rng.s = {0x12345678u + k * 0x9E3779B9u, 0x9ABCDEF0u ^ k, 0x0F1E2D3Cu, 0x4B5A6978u + k};
      pes::ml::players_of_year_day(w, t, rng);
      const auto& port = w.players_of_year[size_t(c.kind)];
      right = std::string(c.what) == "noted" ? port.noted == game.noted : port.decided == game.decided;
      if (verbose && k == 0 && !right) {
        for (const auto& [reg, table] : w.awards)
          for (const auto& a : table) if (a.kind == pes::ml::award::kBestPlayer) std::printf("  best of %d (region %d, period %d): %u %d\n", reg, pes::ml::conf_of(*pes::ml::reg_of(w, reg)), pes::ml::period_of(*pes::ml::reg_of(w, reg)), a.player, a.value);
        for (const auto& p : game.decided) std::printf("  game %u %x %d\n", p.player, p.team, p.votes);
        for (const auto& p : port.decided) std::printf("  port %u %x %d\n", p.player, p.team, p.votes);
        for (const auto& p : game.noted) std::printf("  game noted %u %d reg %d\n", p.player, p.points, p.reg);
        for (const auto& p : port.noted) std::printf("  port noted %u %d reg %d\n", p.player, p.points, p.reg);
      }
    }
    std::printf("%s %d/%d kind %d %s: %s after %u generator states, %zu noted\n", c.capture, int(c.day >> 16 & 0xFF), int(c.day >> 24), int(c.kind), c.what, right ? "right" : "WRONG", tried, game.noted.size());
    bad += !right;
  }
  for (const auto& [capture, day] : {std::pair{"probe45/edit45_1.bin", pes::ml::make_date(2021, 11, 2)}, std::pair{"probe114/out/edit114_20231103.bin", pes::ml::make_date(2023, 11, 2)}}) {
    const auto e = slurp(std::string(priv) + "/" + capture);
    if (e.empty()) { std::printf("FAIL: %s missing\n", capture); return 1; }
    World w = pes::platform::load_ml_world(e);
    const auto game = w.players_of_year[size_t(Kind::World)].noted;
    w.date = day;
    std::map<uint32_t, int> port;
    for (const auto& p : pes::ml::world_candidates(w, t)) port[p.player] = p.points;
    int same = 0, three = 0, other = 0, missing = 0;
    for (const auto& g : game) {
      const auto it = port.find(g.player);
      if (it == port.end()) { ++missing; if (verbose) std::printf("  game only %u %d\n", g.player, g.points); continue; }
      const int d = g.points - it->second;
      same += d == 0; three += d == 3; other += d != 0 && d != 3;
      if (verbose && d != 0) std::printf("  player %u game %d port %d\n", g.player, g.points, it->second);
    }
    bad += game.empty() || game.size() != port.size() || missing != 0 || other != 0;
    std::printf("%s World's candidates: game %zu, port %zu; same points %d, 3 more in the game %d, other %d, only in the game %d\n", capture, game.size(), port.size(), same, three, other, missing);
  }
  std::printf("%s\n", bad == 0 ? "players_of_year ok" : "FAIL");
  return bad == 0 ? 0 : 1;
}
