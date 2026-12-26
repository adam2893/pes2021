// Saves of earlier versions (src/game/ml/world_save.h, "Versions"). No game data. Acceptance criteria, written first:
//  1. tests/golden/saves holds one slot file per version from kOldestWorldSave to kWorldSaveVersion, "world_v<N>.sav"; a version without its
//     sample fails here. Each one loads and is the career sample_world() describes, whatever version wrote it.
//  2. since<N>: a save of the version before N leaves the field at its default and the fields after it are read from the right place; a save
//     of N gives it back. Shown on a struct of this test, as long as version 38 is the only one there is.
// A new version changes sample_world() only by leaving the new fields at their defaults; PES_WRITE_SAMPLE=<file> writes the sample of the
// version being built (run it once, before the format changes again).
#include "../../src/game/ml/world_save.cpp"  // the io functions are internal; this program links its own copy instead of the library's

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>

#include "ml/calendar.h"
#include "ml/save_slots.h"

namespace pes::ml {
namespace {

int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

World sample_world() {
  World w;
  w.players.resize(4);
  w.players[1].stored_wage = 1234; w.players[1].stored_value = 0xDEADBEEF; w.players[1].age = 31; w.players[2].loan_end = 0x0F070816;
  w.dev.resize(4);
  w.dev[2].pairs = {-100, 5, 0, 100}; w.dev[2].f[0x7F] = -7;
  w.teams.resize(2);
  w.teams[0].handle = 0x4001; w.teams[0].user = true; w.teams[0].roster = {0, 2}; w.teams[0].cpu_budget = -5000000000LL;
  w.teams[1].competitions[14] = {155, 33, 30, 20, 3, 7, 9, 61, 25, -2};
  Match m; m.record = 4; m.reg = 17; m.goals.pen_home = 5; m.rules.extra_time = true; m.lineup[1] = {0, 2}; m.hour = 20;
  w.matches.push_back(m);
  calendar_add(w, 0x19, 0x1E060714); w.reg_teams[105] = {1, 2}; w.reg_words[3].below = 4; w.venue.pairs.push_back({300, 2, 9});
  w.league_keys.push_back({30, {5, 6}});
  w.finance.loaded = true; w.finance.month_income = -(1LL << 40); w.finance.entries.push_back({8, 3, 100, 2, 1, true});
  w.objectives[87].squad_ref = 0x123456789ABCull;
  w.manager_club = 0x4001; w.season_month = 7; w.date = 0x0F070816; w.day = 365; w.year = 2022; w.deadline_hours = 5; w.deadline_started = 1;
  w.agents.layers[3].clubs = {0x4001}; w.agents.layers[3].cursor = 1; w.agents.layers_built = true;
  w.player_events.pending = {{2, 19, 37, 0x1E060714, false, 0xFFFFFFFFu}};
  return w;
}

struct OneFile final : storage::Storage {
  std::vector<uint8_t> bytes;
  std::vector<std::string> names() override { return {"career_0001.sav"}; }
  std::optional<std::vector<uint8_t>> read(const std::string& n) override { return n == "career_0001.sav" ? std::optional(bytes) : std::nullopt; }
  void write(const std::string&, const std::vector<uint8_t>& b) override { bytes = b; }
  void remove(const std::string&) override {}
};

struct Grown { int first = 1; std::vector<int> added = {7, 7}; int last = 3; };  // `added` came with version 39
template <class A> void f(A& a, Grown& g) { f(a, g.first); since<39>(a, g.added); f(a, g.last); }
struct Before { int first, last; };
template <class A> void f(A& a, Before& g) { fields(a, g.first, g.last); }

int run(const std::string& folder) {
  if (const char* out = std::getenv("PES_WRITE_SAMPLE")) {
    OneFile s;
    save_slot(s, 1, sample_world(), "Sample", 1798300000);
    std::ofstream(out, std::ios::binary).write(reinterpret_cast<const char*>(s.bytes.data()), std::streamsize(s.bytes.size()));
    return 0;
  }
  // 1.
  for (uint32_t v = kOldestWorldSave; v <= kWorldSaveVersion; ++v) {
    const std::string name = folder + "/world_v" + std::to_string(v) + ".sav";
    std::ifstream in(name, std::ios::binary);
    if (!in) { std::printf("FAIL no sample of version %u: %s\n", v, name.c_str()); ++fails; continue; }
    OneFile s;
    s.bytes.assign(std::istreambuf_iterator<char>(in), {});
    try {
      SaveInfo i;
      const WorldSave got = load_slot(s, 1, SlotFile::Current, &i);
      CHECK(i.world_version == v && i.title == "Sample" && i.club == 0x4001 && i.date == 0x0F070816);
      CHECK(save_career(got.world) == save_career(sample_world()));
    } catch (const std::runtime_error& e) { std::printf("FAIL version %u: %s\n", v, e.what()); ++fails; }
  }
  // 2.
  {
    Before old{10, 30};
    Out o;
    f(o, old);
    Grown g;
    In in{o.b.data(), o.b.data() + o.b.size()};
    in.version = 38;
    f(in, g);
    CHECK(g.first == 10 && g.added == std::vector<int>({7, 7}) && g.last == 30 && in.p == in.e);
    g.added = {1, 2, 3};
    Out n;
    f(n, g);
    Grown h;
    In in39{n.b.data(), n.b.data() + n.b.size()};
    in39.version = 39;
    f(in39, h);
    CHECK(h.first == 10 && h.added == g.added && h.last == 30 && in39.p == in39.e);
  }
  std::printf(fails ? "FAILED: %d\n" : "ok\n", fails);
  return fails != 0;
}

}  // namespace
}  // namespace pes::ml

int main(int argc, char** argv) { return argc > 1 ? pes::ml::run(argv[1]) : 2; }
