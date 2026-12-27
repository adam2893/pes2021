// A moved player's wage in the game's dumps (Track C; fidelity level 2: replays recorded cases). Skips (77) without PES_DATA / PES_PRIVATE.
// Cases: probe 42, 8 July and 8 August 2021 (edit42_8 -> edit42_39) and probe 51, 2 and 29 January 2023 (edit51_3 -> edit51_7); a player's club is the
// team whose roster holds him, a loan is +0x14A bit 0 (Player::f14a & 1).
// Acceptance criteria, written before the code that applies them (ml_day.cpp apply_deals):
//  - a permanent mover (club to club, no loan flag before or after) holds the wage rule's value (finance.h player_value, rating = rating_metrics::rating) at the
//    new club: at least 85 % of them (measured 97 % summer, 87 % January; the January misses, 28 of 214, are not explained);
//  - a free signing (no club before, a club after, no loan) holds it: at least 90 % (99 % summer, 99 % January);
//  - a player loaned out in the window keeps his wage: at least 98 % (measured 100 %).
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
#include "ml/finance.h"
#include "ml/rating_metrics.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

using namespace pes::ml;
namespace rm = pes::ml::rating_metrics;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { std::printf("FAIL %s:%d %s ", __FILE__, __LINE__, #c); std::printf(__VA_ARGS__); std::printf("\n"); ++fails; } } while (0)

static World load(const std::string& path) {
  std::ifstream f(path, std::ios::binary);
  const std::vector<uint8_t> raw((std::istreambuf_iterator<char>(f)), {});
  return pes::platform::load_ml_world(raw);
}
static std::vector<int> club_of(const World& w) {
  std::vector<int> c(w.players.size(), -1);
  for (size_t t = 0; t < w.teams.size(); ++t)
    if (is_club_team(w.teams[t])) for (uint32_t i : w.teams[t].roster) if (i < c.size() && c[i] < 0) c[i] = int(t);
  return c;
}

static void replay(const char* label, const World& a, const World& b, const MlTables& tab) {
  const auto ca = club_of(a), cb = club_of(b);
  size_t perm = 0, perm_ok = 0, freed = 0, free_ok = 0, loans = 0, loans_kept = 0;
  for (uint32_t i = 0; i < b.players.size() && i < a.players.size(); ++i) {
    if (!b.dev[i].present || cb[i] < 0 || ca[i] == cb[i]) continue;
    const bool loan_a = a.players[i].f14a & 1, loan_b = b.players[i].f14a & 1;
    const Team& tm = b.teams[size_t(cb[i])];
    WageInput in;
    in.rating = rm::rating(b, i, tab.development); in.f13c = b.players[i].f13c; in.f30 = b.dev[i].f[0x30]; in.f149 = b.players[i].f149; in.team_valid = true; in.tier = tm.tier;
    const auto it = b.club_rank_byte.find(tm.handle);
    in.rank_byte = it != b.club_rank_byte.end() ? it->second : 0;
    const bool rule = b.players[i].wage == player_value(in);
    if (loan_b && !loan_a && ca[i] >= 0) { ++loans; loans_kept += b.players[i].wage == a.players[i].wage; }
    else if (!loan_a && !loan_b && ca[i] >= 0) { ++perm; perm_ok += rule; }
    else if (!loan_a && !loan_b && ca[i] < 0) { ++freed; free_ok += rule; }
  }
  std::printf("%s: permanent %zu (rule %zu), free signings %zu (rule %zu), new loans %zu (wage kept %zu)\n", label, perm, perm_ok, freed, free_ok, loans, loans_kept);
  CHECK(perm >= 150 && perm_ok * 100 >= perm * 85, "permanent movers at the rule: %zu of %zu", perm_ok, perm);
  CHECK(freed >= 30 && free_ok * 10 >= freed * 9, "free signings at the rule: %zu of %zu", free_ok, freed);
  CHECK(loans >= 100 && loans_kept * 100 >= loans * 98, "loanees keep the wage: %zu of %zu", loans_kept, loans);
}

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  const auto tab = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  if (!tab.development.rating.complete()) { std::printf("rating tables incomplete: skipped\n"); return 77; }
  const std::string p = std::string(priv) + "/";
  const char* cases[2][3] = {{"probe 42 July 2021", "probe42/edit42_8.bin", "probe42/edit42_39.bin"}, {"probe 51 January 2023", "probe51/edit51_3.bin", "probe51/edit51_7.bin"}};
  for (const auto& c : cases) {
    const World a = load(p + c[1]), b = load(p + c[2]);
    if (a.players.empty() || b.players.empty()) { std::printf("%s: dump missing: skipped\n", c[0]); return 77; }
    replay(c[0], a, b, tab);
  }
  return fails ? 1 : 0;
}
