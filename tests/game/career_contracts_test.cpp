// Constructor stage K7 (ml/career_contracts.h, ml::return_expired_loans) through platform::construct_world, against probe 64: a new
// career (Chelsea, Club Team Lineup, vanilla data, default settings) dumped at the contract remap's entry (A) and at the return of
// MLSetup_NormalizeLoanEnds (E). The constructor builds its players from the installed files; from A it takes only the dump-sourced
// groups (the calendar events among them) and the generator's seed word. Needs PES_DATA and PES_PRIVATE (77 otherwise).
//
// Asserted, for every player, exactly:
// - wage and contract equal E (the remap's output; drawn contracts included, the generator being A's);
// - the squad meter: every entry of C (the remap's return; its second loop fills it) whose player stays at the user club, removed for one
//   who left;
// - a loan E holds with an end before the season start (2020-08-01) is returned (team0 = E's owner, no loan); any other loan E holds
//   is kept with E's end, owner and club; a player E holds no loan for has none.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "ml/date.h"
#include "pc/construct_world.h"
#include "pc/editdata.h"
#include "vfs/vfs.h"

using namespace pes;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static std::vector<uint8_t> read(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  const auto ea = read(std::string(priv) + "/probe64/edit64_a.bin"), ee = read(std::string(priv) + "/probe64/edit64_e.bin"),
             ec = read(std::string(priv) + "/probe64/edit64_c.bin");
  if (ea.empty() || ee.empty() || ec.empty()) { std::printf("probe 64 dumps missing: skipped\n"); return 77; }
  const ml::World a = platform::load_ml_world(ea), e = platform::load_ml_world(ee), cr = platform::load_ml_world(ec);
  const ml::Team* user = a.user_team();
  CHECK(user != nullptr);
  if (!user) return 1;

  vfs::Vfs v;
  v.mount_game(data);
  const std::string exe = std::string(data) + "/../PES2021.exe";
  constexpr uint32_t kSeedA = 0x13A31A65u;  // generator word 0 at A (run64.log; words 1-3 are Random_Xorshift128's initial words)
  const auto c = platform::construct_world(v, exe, user->handle >> 14, kSeedA, a);
  const ml::World& w = c.world;
  for (const auto& s : c.issues) std::printf("issue: %s\n", s.c_str());
  CHECK(w.players.size() == e.players.size());
  if (w.players.size() != e.players.size()) return 1;

  const uint32_t start = ml::make_date(2020, 8, 1);
  size_t order = 0, wage = 0, contract = 0, kept = 0, kept_ok = 0, returned = 0, returned_ok = 0, none = 0, none_ok = 0, shown = 0;
  for (size_t i = 0; i < w.players.size(); ++i) {
    const ml::Player& g = w.players[i];
    const ml::Player& x = e.players[i];
    order += g.id30 == x.id30;
    wage += g.wage == x.wage;
    contract += g.contract_year == x.contract_year && g.contract_month == x.contract_month;
    bool ok;
    if (!ml::on_loan(x)) {
      ++none;
      ok = !ml::on_loan(g);
      none_ok += ok;
    } else if (ml::date_before(x.loan_end, start)) {
      ++returned;
      ok = !ml::on_loan(g) && g.team0 == x.loan_owner && g.loan_end == 0;
      returned_ok += ok;
    } else {
      ++kept;
      ok = ml::on_loan(g) && g.loan_end == x.loan_end && g.loan_owner == x.loan_owner && g.team0 == x.team0;
      kept_ok += ok;
    }
    if ((!ok || g.wage != x.wage || g.contract_year != x.contract_year || g.contract_month != x.contract_month) && ++shown <= 10)
      std::printf("  player %u: wage %d / %d, contract %d-%d / %d-%d, loan %d end %#x owner %#x team0 %#x / %d %#x %#x %#x\n", x.id30, g.wage,
                  x.wage, g.contract_year, g.contract_month, x.contract_year, x.contract_month, int(ml::on_loan(g)), g.loan_end, g.loan_owner,
                  g.team0, int(ml::on_loan(x)), x.loan_end, x.loan_owner, x.team0);
  }
  const size_t n = w.players.size();
  std::printf("record order %zu of %zu; wage %zu; contract %zu\n", order, n, wage, contract);
  std::printf("loans kept %zu of %zu, returned %zu of %zu; no loan %zu of %zu\n", kept_ok, kept, returned_ok, returned, none_ok, none);
  CHECK(order == n && wage == n && contract == n);
  CHECK(kept_ok == kept && returned_ok == returned && none_ok == none);
  // K7b: the squad meter. C (the remap's return) holds the second loop's entries; after the returns a player who left the user club has
  // none and a joiner has one (not captured on probe 64; construct_world_test and creation_constructed_test check those on probes 52, 58
  // and 60).
  const ml::Team* ut = w.user_team();
  size_t meter_eq = 0, meter_n = 0, left = 0, joined = 0;
  for (const auto& [i, v] : cr.squad_meter) {
    const bool stays = ut && std::find(ut->roster.begin(), ut->roster.end(), i) != ut->roster.end();
    const auto it = w.squad_meter.find(i);
    if (!stays) { ++left; CHECK(it == w.squad_meter.end()); continue; }
    ++meter_n;
    meter_eq += it != w.squad_meter.end() && it->second == v;
    if ((it == w.squad_meter.end() || it->second != v) && ++shown <= 20)
      std::printf("  meter player %u: built %d, game %d\n", cr.players[i].id30, it == w.squad_meter.end() ? -1 : it->second, v);
  }
  for (const auto& [i, v] : w.squad_meter) joined += !cr.squad_meter.count(i);
  std::printf("squad meter: %zu of %zu remap entries equal; %zu removed (left the user club), %zu joiners (not captured here)\n", meter_eq,
              meter_n, left, joined);
  CHECK(meter_eq == meter_n);
  std::printf(fails ? "FAILED\n" : "career_contracts ok\n");
  return fails ? 1 : 0;
}
