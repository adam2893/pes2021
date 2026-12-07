// Starting budgets of a new Master League career from installed game files only (Gate D acceptance). The expected figures are the
// budgets probe 52 found in EditData right after creation (2026-11-20, FINDINGS "fresh-career capture, probe 52"); no captured
// value is an input. Budget level 2 in all three careers. Unit checks of the squad rule always; the data check needs PES_DATA.
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>

#include "ml/career_budgets.h"
#include "pc/career_budgets.h"
#include "pc/construct_world.h"
#include "vfs/vfs.h"

using namespace pes;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

// Finance_InitBudgets' squad (ml::budget_squad): roster entries not on loan, then loaned players owned by the club, in record order.
static void unit() {
  ml::World w;
  auto pl = [&](uint32_t id, bool on_loan, uint32_t owner) { ml::Player p; p.id30 = id; ml::set_loan_flag(p, on_loan); p.loan_owner = owner; w.players.push_back(p); };
  const uint32_t club = 5u << 14, other = 7u << 14;
  pl(1, false, 0xFFFFFFFFu);  // on the roster, own player: counted
  pl(2, true, other);         // on the roster, on loan from club 7: not counted
  pl(3, true, club);          // loaned out by the club: counted (record order, after the roster)
  pl(4, true, other);         // loaned out by another club: not counted
  pl(5, false, club);         // not on loan, +0x160 = club (previous club), not on the roster: not counted
  ml::Team t; t.handle = club; t.roster = {1, 0};  // roster order: player 2 (on loan in), then player 1
  w.teams.push_back(t);
  CHECK(ml::budget_squad(w, club) == (std::vector<uint32_t>{1, 3}));
}

int main() {
  unit();
  const char* data = std::getenv("PES_DATA");
  if (!data || !*data) { std::printf("PES_DATA unset: data check skipped\n"); return fails ? 1 : 77; }
  vfs::Vfs v;
  v.mount_game(data);
  const std::string exe = std::string(data) + "/../PES2021.exe";
  struct Case { const char* name; uint32_t team, date; int32_t transfer, wage; };
  for (const Case& c : {Case{"Arsenal (probe 52 runs 1 and 2)", 101, 20200701, 1118233, 876989},
                        Case{"Vasco da Gama (probe 52 run 3)", 136, 20200101, 25164, 120664}}) {
    // the squad is the setup's (construct_world; nothing is taken from the empty base World)
    const auto cw = platform::construct_world(v, exe, c.team, 1, ml::World{});
    uint32_t h = 0;
    for (const auto& t : cw.world.teams) if (t.user) h = t.handle;
    const auto b = platform::career_budgets_from_files(v, exe, c.team, ml::budget_squad(cw.world, h), 2);
    CHECK(b.has_value());
    if (!b) continue;
    std::printf("%s: transfer %d (probe %d), wage %d (probe %d)\n", c.name, b->transfer, c.transfer, b->wage, c.wage);
    CHECK(b->transfer == c.transfer && b->wage == c.wage);
  }
  std::printf(fails ? "FAILED\n" : "career_budgets ok\n");
  return fails ? 1 : 0;
}
