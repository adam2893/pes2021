// Starting budgets of a new Master League career from installed game files only (Gate D acceptance). The expected figures are the
// budgets probe 52 found in EditData right after creation (2026-11-20, FINDINGS "fresh-career capture, probe 52"); no captured
// value is an input. Budget level 2 in all three careers. Unit checks of the squad rule always; the data check needs PES_DATA.
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>

#include "ml/career_budgets.h"
#include "pc/career_budgets.h"
#include "vfs/vfs.h"

using namespace pes;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static void unit() {
  std::map<uint32_t, ml::CareerPlayer> ps;
  auto add = [&](uint32_t id, uint32_t owner, uint32_t loan_end, uint32_t contract) {
    ml::CareerPlayer p; p.id = id; p.loan_owner = owner; p.loan_end = loan_end; p.contract_end = contract; ps[id] = p;
  };
  add(1, 0, 0, 20230630);          // own player on the roster
  add(2, 7, 20210630, 20220630);   // on the roster, on loan from club 7: not counted
  add(3, 5, 20210630, 20220630);   // owned, loaned out, loan running: counted
  add(4, 5, 20200630, 20220630);   // owned, loan ended before the start, under contract: back, counted
  add(5, 5, 20200630, 0);          // owned, loan ended, no contract: free agent, not counted
  add(6, 5, 20210630, 0);          // owned, loan running, no contract: counted
  ml::CareerClub club;
  club.roster = {1, 2};
  const auto sq = ml::budget_squad(ps, 5, club, 20200701);
  std::map<uint32_t, int> in;
  for (const auto* p : sq) in[p->id]++;
  CHECK(sq.size() == 4 && in[1] == 1 && in[3] == 1 && in[4] == 1 && in[6] == 1 && !in.count(2) && !in.count(5));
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
    const auto b = platform::career_budgets_from_files(v, exe, c.team, c.date, 2);
    CHECK(b.has_value());
    if (!b) continue;
    std::printf("%s: transfer %d (probe %d), wage %d (probe %d)\n", c.name, b->transfer, c.transfer, b->wage, c.wage);
    CHECK(b->transfer == c.transfer && b->wage == c.wage);
  }
  std::printf(fails ? "FAILED\n" : "career_budgets ok\n");
  return fails ? 1 : 0;
}
