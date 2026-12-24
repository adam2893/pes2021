// Probe 103 (run A, 2026-12-19): PlayerEvent_PickClubs replayed on the World the game had at each hit (README103.md V2-V4).
// Input per hit (run103.log): the record before (player ref, type, value, five invalid clubs), the generator words before and after, the
// tracker's held entries (B103 ENT, live PlayerContracts: player, end, wage, offer value); hits 1-8 also have EditData (edit103_h<n>.bin).
// The replay runs the production pick (ml::pick_clubs) and the fee cap (ml::offer_fee_cap); nothing of the pick is re-implemented here.
//   V2 (hits with a dump): r.clubs equal the record after; the generator ends at the logged words with as many steps as the game took.
//   V3 (hits with a dump): the record's value (+0x24, written at the roll hit) equals offer_fee_cap(player, manager club).
//   V4 (hits without a dump): the game's step count between the two logged generator states, reported only (the World differs).
// Inputs the capture does not hold are reported, never invented:
//   - the other pending records' clubs (the excluded list's source; PlayerEvent_Manager memory, not EditData; the EXCL vector was empty at
//     entry): the replay uses the clubs of this run's earlier picks only, so a pick that matches does so with a partial excluded list, and
//     a mismatch whose clubs could have been excluded is classified unverifiable, not a defect;
//   - the tracker's loaned-in / loaned-out TeamContracts (+0x80 / +0x98, not dumped): left empty.
// Exit 0 always when the inputs exist (the scores are printed for the findings; CHECK only guards the harness's own invariants); 77 when
// PES_DATA / PES_PRIVATE or the probe files are missing.
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#include "ml/player_event_pick.h"
#include "ml/user_offer.h"
#include "ml/user_tracker.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"
#include "scout/day_calendar.h"

using namespace pes;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), {});
}

static uint32_t hex(const std::string& s) { return uint32_t(std::stoul(s, nullptr, 16)); }

// The value after `key=` in a log line, as hex words (count words).
static std::vector<uint32_t> field(const std::string& l, const std::string& key, size_t count) {
  std::vector<uint32_t> out;
  const size_t at = l.find(key + "=");
  if (at == std::string::npos) return out;
  std::istringstream in(l.substr(at + key.size() + 1));
  for (std::string w; out.size() < count && in >> w;) out.push_back(hex(w));
  return out;
}

struct Rec { uint32_t ref = 0, type = 0, value = 0, date = 0; std::array<uint32_t, 5> clubs{}; };
static Rec parse_rec(const std::string& l) {
  Rec r;
  r.ref = field(l, "ref", 1).at(0);
  const auto c = field(l, "clubs", 5);
  for (size_t i = 0; i < 5; ++i) r.clubs[i] = c.at(i);
  r.type = field(l, "type", 1).at(0);
  r.value = field(l, "value", 1).at(0);
  r.date = field(l, "date", 1).at(0);
  return r;
}
static std::array<uint32_t, 4> parse_rng(const std::string& l) {
  std::istringstream in(l.substr(l.find("B103_RNG") + 8));
  std::array<uint32_t, 4> s{};
  for (auto& v : s) { std::string w; in >> w; v = hex(w); }
  return s;
}
struct Ent { uint32_t id = 0, status = 0; bool dead = false; std::array<uint32_t, 5> pay{}; };

struct Hit {
  int n = 0;
  Rec before, after;
  std::array<uint32_t, 4> rng_before{}, rng_after{};
  std::vector<Ent> entries;
  bool has_after = false;
};

// Steps of the game's generator from `a` to `b` (Random_Xorshift128_Next each); nullopt beyond `cap`.
static std::optional<int> steps_between(std::array<uint32_t, 4> a, const std::array<uint32_t, 4>& b, int cap = 100000) {
  competition::Xorshift128 r;
  r.s = a;
  for (int k = 0; k <= cap; ++k) {
    if (r.s == b) return k;
    r.next();
  }
  return std::nullopt;
}

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  const std::string dir = std::string(priv) + "/probe103/";
  std::ifstream logf(dir + "run103.log");
  if (!logf) { std::printf("probe 103 run A files missing: skipped\n"); return 77; }

  // ---- parse the hits in log order ----
  std::vector<Hit> hits;
  enum { None, Before, After } phase = None;
  for (std::string l; std::getline(logf, l);) {
    if (l.rfind("B103 PICK ", 0) == 0) { hits.push_back({}); hits.back().n = int(std::stoul(l.substr(l.find("n=") + 2))); phase = Before; continue; }
    if (l.rfind("B103 RET ", 0) == 0) { if (!hits.empty()) hits.back().has_after = true; phase = After; continue; }
    if (hits.empty() || phase == None) continue;
    Hit& h = hits.back();
    if (l.rfind("B103 REC ", 0) == 0) (phase == Before ? h.before : h.after) = parse_rec(l);
    else if (l.rfind("B103_RNG ", 0) == 0) { (phase == Before ? h.rng_before : h.rng_after) = parse_rng(l); if (phase == After) phase = None; }
    else if (phase == Before && l.rfind("B103 ENT ", 0) == 0) {
      Ent e;
      e.dead = field(l, "dead", 1).at(0) != 0;
      e.id = field(l, "id", 1).at(0);
      e.status = field(l, "st", 1).at(0);
      const auto p = field(l, "pay", 5);
      for (size_t i = 0; i < 5; ++i) e.pay[i] = p.at(i);
      h.entries.push_back(e);
    }
  }
  std::printf("run A: %zu hits\n", hits.size());
  CHECK(!hits.empty());

  const ml::MlTables t = platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  int v2_pass = 0, v2_fail = 0, v2_unver = 0, v3_pass = 0, v3_fail = 0, v3_unver = 0;
  std::vector<std::array<uint32_t, 5>> earlier;  // clubs of this run's earlier picks (the partial excluded-list source)
  std::optional<int> last_dump_steps;
  for (const Hit& h : hits) {
    CHECK(h.has_after);
    const auto game_steps = steps_between(h.rng_before, h.rng_after);
    const auto edit = h.n <= 8 ? slurp(dir + "edit103_h" + std::to_string(h.n) + ".bin") : std::vector<uint8_t>{};
    std::printf("hit %d date %08x ref %04x type %u value %u: game steps %s\n", h.n, h.before.date, h.before.ref & 0xFFFF, h.before.type,
                h.before.value, game_steps ? std::to_string(*game_steps).c_str() : "beyond cap");
    if (edit.empty()) {  // V4: reported only
      std::printf("  V4 (no dump): game %s steps; port on the last dumped World %s\n", game_steps ? std::to_string(*game_steps).c_str() : "?",
                  last_dump_steps ? std::to_string(*last_dump_steps).c_str() : "-");
      earlier.push_back(h.after.clubs);
      continue;
    }
    ml::World w = platform::load_ml_world(edit);
    // The tracker's entries from the hit's own ENT dump: every live PlayerContract, registered with its captured status.
    // The player ref is the record index (club_plan.cpp: "a player index names the same record").
    int entries = 0, not_user = 0;
    for (const Ent& e : h.entries) {
      if (e.dead) continue;
      ml::Contract c;
      c.kind = ml::kContractPlayer;
      c.subject = e.pay[0];
      c.buyer = w.manager_club;
      c.end = e.pay[2];
      c.wage = int32_t(e.pay[3]);
      c.offer_value = int32_t(e.pay[4]);
      if (e.pay[0] >= w.players.size() || w.players[e.pay[0]].team0 != w.manager_club) ++not_user;
      const uint16_t id = ml::register_contract(w.deals.station, c, uint8_t(e.status));
      CHECK(id != ml::kNoContract);
      if (id != ml::kNoContract) { w.deals.entries.push_back(ml::reference(*ml::find_contract(w.deals.station, id))); ++entries; }
    }
    w.deals.entries_known = !h.entries.empty();
    std::printf("  world %08x: %d entries (%d not a user-squad player), manager club %08x\n", w.date, entries, not_user, w.manager_club);

    const uint32_t player = h.before.ref & 0xFFFF;
    // V3: the record value against the fee cap.
    const auto cap = w.deals.entries_known ? ml::offer_fee_cap(w, t, player, w.manager_club) : std::nullopt;
    if (!cap) { ++v3_unver; std::printf("  V3 unverifiable: fee cap not decidable\n"); }
    else if (uint32_t(*cap) == h.before.value) { ++v3_pass; std::printf("  V3 pass: %d\n", *cap); }
    else { ++v3_fail; std::printf("  V3 FAIL: port %d, game %u\n", *cap, h.before.value); }

    // V2: the pick.
    std::vector<std::string> issues, cal_issues;
    const scout::DayCalendar cal(w, false, cal_issues);
    competition::Xorshift128 rng;
    rng.s = h.rng_before;
    std::vector<uint32_t> trace;
    rng.trace = &trace;
    ml::PickManagerLists lists;
    ml::PickRecord r;
    r.player = player;
    r.type = int(h.before.type);
    r.value = int32_t(h.before.value);
    ml::PickContext ctx{w, t, cal, rng, lists, earlier, issues, nullptr, h.before.date};
    const bool ok = ml::pick_clubs(ctx, r);
    for (const auto& s : issues) std::printf("  issue: %s\n", s.c_str());
    last_dump_steps = int(trace.size());
    bool clubs_eq = ok;
    for (size_t i = 0; i < 5 && ok; ++i) clubs_eq = clubs_eq && r.clubs[i] == h.after.clubs[i];
    const bool rng_eq = rng.s == h.rng_after;
    std::printf("  port clubs");
    for (uint32_t c : r.clubs) std::printf(" %08x", c);
    std::printf(" | game");
    for (uint32_t c : h.after.clubs) std::printf(" %08x", c);
    std::printf("\n  port steps %zu, game %s, end state %s\n", trace.size(), game_steps ? std::to_string(*game_steps).c_str() : "?",
                rng_eq ? "equal" : "differs");
    // A mismatch is attributed only after checking whether the missing pending records could explain it (the excluded list is partial).
    // The pick's documented limitations (issues such as the missing scene records) do not stop it; the result is compared and the issues
    // are printed with it. Not decidable (ok false) is unverifiable.
    const char* note = issues.empty() ? "" : " (with the issues above)";
    if (!ok) { ++v2_unver; std::printf("  V2 unverifiable: the pick was not decidable\n"); }
    else if (clubs_eq && rng_eq) { ++v2_pass; std::printf("  V2 pass%s (excluded list partial: this run's earlier picks only)\n", note); }
    else {
      // Attribution aid: the missing pending records can only remove candidates, so a game club outside the port's candidate list (same
      // World, same generator start, no exclusions) cannot be explained by them.
      competition::Xorshift128 rng2;
      rng2.s = h.rng_before;
      ml::PickManagerLists lists2;
      const std::vector<std::array<uint32_t, ml::kPickRecordClubs>> none;
      std::vector<std::string> issues2;
      ml::PickContext ctx2{w, t, cal, rng2, lists2, none, issues2, nullptr, h.before.date};
      const auto cand = ml::pick_candidates(ctx2, r);
      std::printf("  port candidates (no exclusions): %zu;", cand ? cand->size() : size_t(0));
      for (uint32_t gc : h.after.clubs)
        if (gc != 0xFFFFFFFFu) std::printf(" %08x %s", gc, cand && std::find(cand->begin(), cand->end(), gc) != cand->end() ? "in" : "OUT");
      std::printf("\n");
      ++v2_fail; std::printf("  V2 MISMATCH%s (clubs %s, generator %s; not attributed yet: the excluded list is partial)\n", note,
                                  clubs_eq ? "equal" : "differ", rng_eq ? "equal" : "differs");
    }
    earlier.push_back(h.after.clubs);
  }
  std::printf("V2: %d pass, %d mismatch, %d unverifiable (of the dumped hits)\n", v2_pass, v2_fail, v2_unver);
  std::printf("V3: %d pass, %d fail, %d unverifiable\n", v3_pass, v3_fail, v3_unver);
  return fails ? 1 : 0;
}
