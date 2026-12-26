// T9: the in-season loan returns (ml::return_due_loans; the game's path is ContractExpiry_HandleEvent 0x140FCF830 -> message 0x10C000D ->
// MLTransfer_Player_Move 0x140F14420) against four captured switch steps: probe 42 (edit42_7 -> 8, 1 July 2021), probe 47 (edit47_11 -> 12,
// 1 July 2022), probe 48 (edit48_5 -> 6, 1 July 2022) and probe 45 (edit45_20 -> edit45_se8, 1 January 2022). Needs PES_DATA and PES_PRIVATE.
//
// The day-before dump is loaded, the due loans are returned, and each returnee is compared with the next-day dump: his club, his loan fields,
// and the order of the returnees inside each owner's roster. The next-day dump also holds the step's other moves (deals, retirements,
// renewals), so a returnee the game moved on the same day is reported, not counted as a mismatch.
//
// Asserted (2026-11-30): no loan kept or missed; every returnee at his owner has the game's loan owner, end and flag (listing bits 1/2 are
// excluded: the owner may list him again the same day); the returnees' order in every owner roster is the game's; and where the rest of an
// owner's roster is unchanged, the whole roster order is the game's (the returnee's placement). Residuals reported: probe 45 player 7602,
// whose loan the game extended to 2022-12-31 that day before the return (not modelled: the CPU transfer decisions, T7).
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>
#include "pc/editdata.h"
#include "pc/exe_tables.h"
#include "ml/date.h"
#include "ml/ml_day.h"
#include "ml/squad.h"

using namespace pes::ml;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

static World load(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  const std::vector<uint8_t> raw{std::istreambuf_iterator<char>(f), {}};
  return raw.empty() ? World{} : pes::platform::load_ml_world(raw);
}

// player index -> first club (record order) whose roster holds him
static std::vector<int32_t> clubs_of(const World& w) {
  std::vector<int32_t> c(w.players.size(), -1);
  for (size_t k = 0; k < w.teams.size(); ++k)
    if (is_club_team(w.teams[k])) for (uint32_t i : w.teams[k].roster) if (c[i] < 0) c[i] = int32_t(k);
  return c;
}

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !priv) { std::printf("PES_DATA and PES_PRIVATE needed, skipped\n"); return 77; }
  const MlTables tab = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  const std::string root = std::string(priv) + "/";
  struct Pair { const char* name; const char* a; const char* b; uint32_t today; };
  const Pair pairs[] = {{"probe 42 (1 July 2021)", "probe42/edit42_7.bin", "probe42/edit42_8.bin", make_date(2021, 7, 1)},
                        {"probe 47 (1 July 2022)", "probe47/edit47_11.bin", "probe47/edit47_12.bin", make_date(2022, 7, 1)},
                        {"probe 48 (1 July 2022)", "probe48/edit48_5.bin", "probe48/edit48_6.bin", make_date(2022, 7, 1)},
                        {"probe 45 (1 January 2022)", "probe45/edit45_20.bin", "probe45/edit45_se8.bin", make_date(2022, 1, 1)}};
  size_t run = 0;
  for (const Pair& p : pairs) {
    const World A = load(root + p.a), B = load(root + p.b);
    if (A.players.empty() || B.players.empty() || A.players.size() != B.players.size()) { std::printf("%s: dumps missing, skipped\n", p.name); continue; }
    ++run;
    World w = A;
    w.date = date_from_day_number(day_number(p.today) - 1);
    const auto ca = clubs_of(A);
    const size_t n = return_due_loans(w, tab.development.rating);
    const auto cw = clubs_of(w), cb = clubs_of(B);
    size_t back = 0, moved_on = 0, fields = 0, listed = 0, kept = 0, extended = 0;
    for (uint32_t i = 0; i < w.players.size(); ++i) {
      if (cw[i] == ca[i] || cw[i] < 0) continue;  // not returned
      const Player &a = A.players[i], &x = w.players[i], &y = B.players[i];
      if (cb[i] == cw[i]) {
        ++back;
        const bool eq = x.loan_owner == y.loan_owner && x.loan_end == y.loan_end && (x.f14a & 1) == (y.f14a & 1);
        fields += eq;
        listed += eq && (x.f14a & 6) != (y.f14a & 6);  // listed again by his owner the same day (bits 1/2: a CPU listing decision, T7)
        if (!eq) std::printf("  fields: player %u owner %x/%x end %x/%x f14a %x/%x\n", i, x.loan_owner, y.loan_owner, x.loan_end, y.loan_end, x.f14a, y.f14a);
      } else if (cb[i] == ca[i] && y.loan_owner == a.loan_owner && y.loan_end && day_number(y.loan_end) > day_number(a.loan_end)) {
        ++extended;  // the same loan with a later end: extended before the return on the same day (not modelled, T7)
        std::printf("  loan extended on the day: player %u (id %u) end %x -> %x\n", i, a.id30, a.loan_end, y.loan_end);
      } else if (cb[i] == ca[i]) {
        ++kept;
        std::printf("  kept at the loan club: player %u (id %u) club %d owner %d\n", i, a.id30, ca[i], cw[i]);
      } else {
        ++moved_on;  // the step moved him elsewhere (a deal or a release on the same day)
      }
    }
    // Loans the game returned that we did not: at their owner in the next dump, still at the loan club in ours.
    size_t missed = 0;
    for (uint32_t i = 0; i < w.players.size(); ++i)
      if (cw[i] == ca[i] && ca[i] >= 0 && cb[i] >= 0 && cb[i] != ca[i] && A.players[i].loan_end && (A.players[i].loan_owner & 0x3FFF) == uint32_t(cb[i])) ++missed;
    // The returnees' order inside each owner's roster, ours against the game's, over the returnees the game has there.
    size_t owners = 0, order_eq = 0, same_set = 0, full_eq = 0, rest_eq = 0, placed_wrong = 0;
    for (size_t k = 0; k < w.teams.size(); ++k) {
      if (!is_club_team(w.teams[k])) continue;
      std::vector<uint32_t> x, y;
      for (uint32_t i : w.teams[k].roster) if (cw[i] != ca[i] && cb[i] == int32_t(k)) x.push_back(i);
      for (uint32_t i : B.teams[k].roster) if (cw[i] != ca[i] && cw[i] == int32_t(k)) y.push_back(i);
      if (x.empty()) continue;
      ++owners;
      order_eq += x == y;
      std::vector<uint32_t> u = w.teams[k].roster, v = B.teams[k].roster;
      std::sort(u.begin(), u.end());
      std::sort(v.begin(), v.end());
      if (u == v) {  // no other move that day: the whole roster order
        ++same_set;
        full_eq += w.teams[k].roster == B.teams[k].roster;
        std::vector<uint32_t> ra, rb;  // the rest of the roster without the returnees: differs when another step of the day reordered it
        for (uint32_t i : w.teams[k].roster) if (cw[i] == ca[i]) ra.push_back(i);
        for (uint32_t i : B.teams[k].roster) if (cw[i] == ca[i]) rb.push_back(i);
        rest_eq += ra == rb;
        if (ra == rb && w.teams[k].roster != B.teams[k].roster) ++placed_wrong;
      }
    }
    std::printf("%s: returned %zu; back at the owner %zu (loan fields equal %zu, of them listed the same day %zu), moved on the same day %zu, loan "
                "extended the same day %zu, kept %zu; returns we missed %zu; owners %zu, returnee order equal %zu; owners with no other move %zu, whole roster order equal %zu, rest unchanged %zu, returnee placed elsewhere %zu\n",
                p.name, n, back, fields, listed, moved_on, extended, kept, missed, owners, order_eq, same_set, full_eq, rest_eq, placed_wrong);
    CHECK(n >= 400);
    CHECK(kept == 0 && missed == 0 && extended <= 1);
    CHECK(fields == back);
    CHECK(order_eq == owners);
    CHECK(rest_eq >= 50 && placed_wrong == 0);  // the summer steps reorder some owners' other players (another step of the day, not the returns)
  }
  CHECK(run > 0);
  if (!run) return 77;
  return fails ? 1 : 0;
}
