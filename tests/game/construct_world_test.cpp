// K5w: the hybrid World of platform::construct_world (constructor K1-K5a plus declared dump-sourced groups) against the probe 52 creation
// boundary (Arsenal run 1, 1 July 2020), through ml::compare_worlds. The dump is the expected result and the base of the dump-sourced groups.
// Needs PES_DATA and PES_PRIVATE (77 otherwise).
//
// Asserted:
//   - the World validates, every compare_worlds field has a provenance, and every dump-sourced field equals the reference (a plain copy);
//   - constructed fields that differ are only the documented ones (kKnownDiff: K3, K4 and the stand-ins), so a new mismatch fails;
//   - provenance holds under perturbation: a constructed field changed in the base does not reach the constructed World (nothing constructed
//     is overwritten from the dump), a dump-sourced field changed in the base does, and a change to either side shows up in the diff of
//     that field with its source unchanged.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>

#include "pc/construct_world.h"
#include "pc/editdata.h"
#include "vfs/vfs.h"

using namespace pes;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static const ml::FieldStat* field(const ml::WorldDiff& d, const std::string& f) {
  for (const auto& s : d.fields)
    if (s.field == f) return &s;
  return nullptr;
}

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  std::ifstream f(std::string(priv) + "/probe52/run1_edit52_dd.bin", std::ios::binary);
  std::vector<uint8_t> e((std::istreambuf_iterator<char>(f)), {});
  if (e.empty()) { std::printf("probe 52 dump missing: skipped\n"); return 77; }
  const ml::World ref = platform::load_ml_world(e);
  vfs::Vfs v;
  v.mount_game(data);
  const std::string exe = std::string(data) + "/../PES2021.exe";

  const auto c = platform::construct_world(v, exe, 101, 1, ref);
  const auto d = ml::compare_worlds(ref, c.world, c.stand_ins());
  std::printf("%s", platform::provenance_report(c, d).c_str());
  CHECK(c.ok());
  CHECK(c.load_regulations.size() == 214 && c.world.regs.size() == 199);  // phases kept apart
  for (const auto& s : d.fields) {
    const auto p = c.provenance.find(s.field);
    CHECK(p != c.provenance.end());
    if (p != c.provenance.end() && p->second == platform::Source::Dump && !s.same()) std::printf("FAIL dump-sourced %s differs\n", s.field.c_str());
    if (p != c.provenance.end() && p->second == platform::Source::Dump) CHECK(s.same());
  }
  // The documented differences (K3: players 61470 and 117642; K4: loss repairs, national rosters and maps not picked, the user club's
  // mode 1 rebuild; the stand-ins). Measured 2026-11-21; a constructed field outside this set that differs is new and fails.
  const std::set<std::string> kKnownDiff = {"player.team0", "player.loan_owner", "player.loan_end", "player.post_draw", "team.roster", "team.slots"};
  for (const auto& s : d.fields) {
    const auto src = c.provenance.at(s.field);
    if (s.same() || src == platform::Source::Dump || src == platform::Source::StandIn) continue;
    if (!kKnownDiff.count(s.field)) std::printf("FAIL undocumented difference in constructed field %s\n", s.field.c_str());
    CHECK(kKnownDiff.count(s.field));
  }

  // Perturbation 1: a constructed field (player.age) changed in the base must not reach the constructed World.
  {
    ml::World base = ref;
    base.players[0].age += 7;
    const auto c2 = platform::construct_world(v, exe, 101, 1, base);
    CHECK(c2.world.players[0].age == c.world.players[0].age);
    CHECK(c2.provenance.at("player.age") == platform::Source::Files);
    const auto* s = field(ml::compare_worlds(base, c2.world, c2.stand_ins()), "player.age");
    CHECK(s && s->compared - s->equal == 1);  // the diff reports exactly the perturbed player
  }
  // Perturbation 2: a dump-sourced field (match.date) changed in the base is taken over and stays declared as dump.
  {
    ml::World base = ref;
    CHECK(!base.matches.empty());
    if (!base.matches.empty()) base.matches[0].date += 1u << 24;
    const auto c3 = platform::construct_world(v, exe, 101, 1, base);
    CHECK(!c3.world.matches.empty() && c3.world.matches[0].date == base.matches[0].date);
    CHECK(c3.provenance.at("match.date") == platform::Source::Dump && c3.pending.at("match.date") == "K6");
    const auto* s = field(ml::compare_worlds(ref, c3.world, c3.stand_ins()), "match.date");
    CHECK(s && s->compared - s->equal == 1);  // against the unperturbed reference: one differing record
  }
  // Perturbation 3: a constructed field changed after construction is reported as a difference of that field.
  {
    ml::World got = c.world;
    got.teams[0].stadium += 1;
    const auto* s = field(ml::compare_worlds(ref, got, c.stand_ins()), "team.stadium");
    const auto* s0 = field(d, "team.stadium");
    CHECK(s && s0 && s->equal + 1 == s0->equal);
  }
  std::printf(fails ? "FAILED\n" : "construct_world ok\n");
  return fails ? 1 : 0;
}
