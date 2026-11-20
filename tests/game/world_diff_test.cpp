// ml::compare_worlds and world_state::fingerprint (constructor stage K0). Unit checks always; with PES_PRIVATE, the probe 52 creation-boundary
// worlds (the first ML_DayDriver entry, 1 July 2020, before the game's automatic July: run1_edit52_dd.bin and run2_edit52_dd.bin, Arsenal,
// same club and settings, different clock seeds):
//  - a world against itself and against a copy: every field equal, equal fingerprints;
//  - run 1 against run 2: the differing fields are exactly ml::drawn_fields() (no unexplained difference), and the fingerprints differ.
// The dumps are read through platform::load_ml_world here only to obtain reference worlds; nothing in src/game reads them.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>

#include "ml/world_diff.h"
#include "ml/world_state.h"
#include "pc/editdata.h"

using namespace pes::ml;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static void unit() {
  World a;
  a.players.resize(2);
  a.dev.resize(2);
  a.players[0].id30 = 11; a.players[0].wage = 100;
  a.players[1].id30 = 12; a.players[1].wage = 200;
  Team t; t.handle = 0x194000; t.roster = {0, 1};
  a.teams.push_back(t);
  World b = a;  // same players in the other record order: ids keep the roster equal
  std::swap(b.players[0], b.players[1]);
  b.teams[0].roster = {1, 0};
  auto d = compare_worlds(a, b);
  CHECK(d.differing(FieldClass::Deterministic).empty() && d.differing(FieldClass::Drawn).empty());
  b.players[0].wage = 201;  // id 12
  b.players[1].contract_year = 2023;  // id 11, a drawn field
  d = compare_worlds(a, b);
  const auto u = d.differing(FieldClass::Deterministic);
  CHECK(u.size() == 1 && u[0]->field == "player.wage" && u[0]->compared == 2 && u[0]->equal == 1);
  CHECK(d.differing(FieldClass::Drawn).size() == 1 && d.differing(FieldClass::Drawn)[0]->field == "player.contract_year");
  d = compare_worlds(a, b, {"player.wage"});  // marked provisional by a caller
  CHECK(d.differing(FieldClass::Deterministic).empty() && d.differing(FieldClass::Provisional).size() == 1);
  b.players.push_back(Player{});
  b.players.back().id30 = 13;
  b.dev.resize(3);
  d = compare_worlds(a, b, {"player.wage"});
  bool extra = false;
  for (const auto& s : d.fields) extra |= s.field == "player.age" && s.only_got == 1;
  CHECK(extra);
  pes::competition::Xorshift128 r;
  CHECK(world_state::fingerprint(a, r) == world_state::fingerprint(World(a), r));
  CHECK(world_state::fingerprint(a, r) != world_state::fingerprint(b, r));
  auto r2 = r;
  r2.s[0] ^= 1;
  CHECK(world_state::fingerprint(a, r) != world_state::fingerprint(a, r2));
}

static World load(const std::string& path) {
  std::ifstream f(path, std::ios::binary);
  std::vector<uint8_t> e((std::istreambuf_iterator<char>(f)), {});
  return e.empty() ? World{} : pes::platform::load_ml_world(e);
}

int main() {
  unit();
  const char* priv = std::getenv("PES_PRIVATE");
  if (!priv || !*priv) { std::printf("PES_PRIVATE unset: data checks skipped\n"); return fails ? 1 : 77; }
  const World r1 = load(std::string(priv) + "/probe52/run1_edit52_dd.bin");
  const World r2 = load(std::string(priv) + "/probe52/run2_edit52_dd.bin");
  if (r1.players.empty() || r2.players.empty()) { std::printf("probe 52 dumps missing: data checks skipped\n"); return fails ? 1 : 77; }
  CHECK(r1.date == r2.date && r1.day == 181);  // both at the creation boundary, 1 July 2020
  const pes::competition::Xorshift128 rng;
  const auto self = compare_worlds(r1, World(r1));
  std::printf("run 1 against itself: %zu of %zu fields exact\n", self.exact(), self.fields.size());
  CHECK(self.exact() == self.fields.size());
  CHECK(world_state::fingerprint(r1, rng) == world_state::fingerprint(World(r1), rng));
  const auto d = compare_worlds(r1, r2);
  std::printf("run 1 against run 2 (seeds differ):\n%s", format_diff(d).c_str());
  std::set<std::string> diff;
  for (const auto& s : d.fields) if (!s.same()) diff.insert(s.field);
  CHECK(d.differing(FieldClass::Deterministic).empty());
  CHECK(diff == drawn_fields());  // every listed drawn field does differ between the two careers
  CHECK(world_state::fingerprint(r1, rng) != world_state::fingerprint(r2, rng));
  std::printf(fails ? "FAILED\n" : "world_diff ok\n");
  return fails ? 1 : 0;
}
