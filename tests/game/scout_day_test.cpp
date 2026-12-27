// scout_day (ScoutComponent_CallerB) acceptance W2 (private-reference/b3/notes.md "CallerB wiring"): probe 81 leg A, 16-18 March 2021,
// natural state. Per day: the World from edit81a_n, the scout block chained from day 1 (recs81a_1 records, probe 92's tracked table
// recs92_nat +0x5AC: the same save and day), the generator from the logged CallerB entry state. Expect the logged exit state, the
// records equal to recs81a_n_exit byte for byte, day 1's ratings equal to the logged PostD080 array, one draw a day, a step on day 3
// only, no issues. Also W3: a save/load round trip with the block present (a career save drops the runtime ratings).
#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "ml/date.h"
#include "ml/world_save.h"
#include "pc/career_files.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"
#include "ml/user_tracker.h"
#include "scout/scout_day.h"
#include "scout/scout_step.h"

using namespace pes;

static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { std::printf("FAIL %s:%d ", __FILE__, __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); ++fails; } } while (0)

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return f ? std::vector<uint8_t>(std::istreambuf_iterator<char>(f), {}) : std::vector<uint8_t>{};
}

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  const std::string dir = std::string(priv) + "/probe81/out/";
  const auto nat = slurp(std::string(priv) + "/probe92/out/recs92_nat.bin");
  const auto day1 = slurp(dir + "recs81a_1.bin");
  std::ifstream logf(dir + "run81a.log");
  if (nat.size() != 0x92C || day1.size() < 3 * 0x1E4 || !logf) { std::printf("leg A or probe 92 files missing: skipped\n"); return 77; }
  // Logged generator states: the B81A_RNG line after "B81A Entry n=" (CallerB entry) and after "B81A Exit n=" (exit).
  std::array<std::array<uint32_t, 4>, 4> entry{}, exit{};
  {
    std::string l;
    int n = 0;
    std::array<std::array<uint32_t, 4>, 4>* want = nullptr;
    while (std::getline(logf, l)) {
      if (l.rfind("B81A Entry n=", 0) == 0) { n = std::stoi(l.substr(13)); want = &entry; continue; }
      if (l.rfind("B81A Exit n=", 0) == 0) { n = std::stoi(l.substr(12)); want = &exit; continue; }
      if (want && l.rfind("B81A_RNG ", 0) == 0 && n >= 1 && n <= 3) {
        std::sscanf(l.c_str() + 9, "%x %x %x %x", &(*want)[n][0], &(*want)[n][1], &(*want)[n][2], &(*want)[n][3]);
        want = nullptr;
      }
    }
  }
  const std::string exe = std::string(data) + "/../PES2021.exe";
  const ml::MlTables base = platform::read_ml_tables(exe);
  CHECK(base.transfers.scout.filter_loaded, "the scout filter rows did not load from the exe");
  // Day 1's block: leg A's records, probe 92's tracked table (records equal apart from the entries' pad bytes).
  std::vector<uint8_t> blk(nat);
  std::copy(day1.begin(), day1.begin() + 3 * 0x1E4, blk.begin());
  scout::ScoutBlock block = platform::load_scout_block(blk);
  const std::array<uint32_t, 15> post_d080 = {90, 91, 86, 89, 86, 85, 0, 0, 0, 89, 89, 0, 87, 91, 88};  // B81A PostD080 n=1
  for (int d = 1; d <= 3; ++d) {
    const auto edit = slurp(dir + "edit81a_" + std::to_string(d) + ".bin"), want = slurp(dir + "recs81a_" + std::to_string(d) + "_exit.bin");
    if (edit.empty() || want.size() < 3 * 0x1E4) { CHECK(false, "day %d files missing", d); continue; }
    ml::World w = platform::load_ml_world(edit);
    ml::MlTables t = base;
    const auto st = platform::load_scout_edit_tables(edit);
    t.transfers.scout.country_region = st.country_region;
    t.transfers.scout.first_country_region = st.first_country_region;
    w.scout = block;
    competition::Xorshift128 rng;
    rng.s = entry[d];
    const scout::ScoutDayReport r = scout::scout_day(w, t, false, rng);  // B81A_ED c950d=0 on all three days
    for (const auto& s : r.issues) std::printf("W2 day %d issue: %s\n", d, s.c_str());
    std::vector<uint8_t> got(3 * 0x1E4);
    for (size_t i = 0; i < 3; ++i) platform::store_scout_record(w.scout->records[i], &got[i * 0x1E4]);
    const bool rec_ok = std::equal(got.begin(), got.end(), want.begin());
    std::printf("W2 day %d: gated %d, draws %zu, steps %zu, generator %s, records %s, list %zu\n", d, int(r.gated), r.draws, r.steps,
                rng.s == exit[d] ? "equal" : "DIFFERS", rec_ok ? "equal" : "DIFFER", w.scout->found.size());
    CHECK(r.gated && r.issues.empty(), "day %d: not gated or issues", d);
    CHECK(r.draws == 1 && r.steps == (d == 3 ? 1u : 0u), "day %d: draws %zu steps %zu", d, r.draws, r.steps);
    CHECK(rng.s == exit[d], "day %d: generator at exit differs from the log", d);
    CHECK(rec_ok, "day %d: records differ from recs81a_%d_exit", d, d);
    if (d == 1) CHECK(w.scout->ratings == post_d080, "day 1: ratings differ from the logged PostD080 array");
    block = *w.scout;
    if (d == 3) {  // W3: the block survives a save and a load, both kinds
      for (int kind = 1; kind <= 2; ++kind) {
        const ml::WorldSave back = ml::load_world(kind == 1 ? ml::save_career(w) : ml::save_session(w, rng, nullptr));
        const auto& a = *w.scout;
        bool same = back.world.scout.has_value() && back.world.contract_gate == w.contract_gate &&
                    back.world.season_start == w.season_start && back.world.user_wake_date == w.user_wake_date;
        if (same) {
          const auto& b = *back.world.scout;
          std::vector<uint8_t> x(3 * 0x1E4), y(3 * 0x1E4);
          for (size_t i = 0; i < 3; ++i) { platform::store_scout_record(a.records[i], &x[i * 0x1E4]); platform::store_scout_record(b.records[i], &y[i * 0x1E4]); }
          // the ratings are runtime state: a career save drops them (zero after a load, probe 81 leg A), a session snapshot keeps them
          same = x == y && b.ratings == (kind == 1 ? std::array<uint32_t, 15>{} : a.ratings) && a.found.size() == b.found.size();
          for (size_t i = 0; same && i < 32; ++i) same = a.tracked[i].ref == b.tracked[i].ref && a.tracked[i].date == b.tracked[i].date && a.tracked[i].pad == b.tracked[i].pad;
        }
        CHECK(same, "W3: the scout block differs after a save/load round trip (kind %d)", int(kind));
      }
    }
  }
  // The new career's block against what probe 92's block still holds from its creation: record 0's settings, records 1 and 2 entirely.
  {
    const scout::ScoutBlock made = scout::scout_creation_block(ml::make_date(2020, 8, 1)), held = platform::load_scout_block(nat);
    for (size_t i = 0; i < 3; ++i) {
      const auto &m = made.records[i], &h = held.records[i];
      CHECK(m.position == h.position && m.kind == h.kind && m.flags == h.flags && m.mode == h.mode && uint8_t(m.w1c) == uint8_t(h.w1c), "creation: record %zu settings", i);
      if (i) CHECK(m.last_day == h.last_day && m.ref == h.ref && m.w8 == h.w8, "creation: record %zu date or ref", i);
    }
  }
  // S1c C (rows 115, 118, 119): the user club's own dealings reach the scouts. A find whose player the user negotiates for is wiped; a
  // signed player whose deal waits for its date raises the ratings the finds are measured by. No draw changes.
  {
    ml::World w = platform::load_ml_world(slurp(dir + "edit81a_1.bin"));
    const ml::Team* u = w.user_team();
    std::vector<uint32_t> foreigners;  // two players of other clubs
    for (const ml::Team& t : w.teams)
      if (ml::is_club_team(t) && t.handle != u->handle && !t.roster.empty() && !(w.players[t.roster[0]].w13c >> 26 & 1)) foreigners.push_back(t.roster[0]);
    if (foreigners.size() < 2) { std::printf("no players of other clubs\n"); return 1; }
    const uint32_t star = foreigners[0], other = foreigners[1];
    const auto run = [&](const ml::UserDeals& deals) {
      ml::World v = w;
      v.scout = block;
      v.scout->ratings.fill(0);
      v.scout->records[1].slots[0] = scout::ScoutEntry{};
      v.scout->records[1].slots[0].ref = scout::native_ref(v, other);
      v.scout->records[1].slots[0].club = v.players[other].team0;
      v.scout->records[1].slots[0].date = v.date;
      v.deals = deals;
      competition::Xorshift128 rng;
      rng.s = entry[1];
      CHECK(scout::scout_day(v, base, false, rng).issues.empty(), "user dealings: issues");
      return std::pair{*v.scout, rng.s};
    };
    const auto plain = run({});
    ml::UserDeals talks, signed_deal, foreign;
    ml::Contract c;
    c.subject = other;
    c.buyer = u->handle;
    talks.lists[0].push_back({{ml::Negotiation{{{ml::register_contract(talks.station, c, 1), 1}}}}});
    c.subject = star;
    signed_deal.queued.push_back({ml::register_contract(signed_deal.station, c, 4)});
    c.buyer = w.players[other].team0;
    foreign.queued.push_back({ml::register_contract(foreign.station, c, 4)});
    const auto wiped = run(talks), raised = run(signed_deal), same = run(foreign);
    CHECK(plain.first.records[1].slots[0].ref == scout::native_ref(w, other), "the find vanished without a negotiation");
    CHECK(!scout::ref_valid(wiped.first.records[1].slots[0].ref), "the find under negotiation stays");
    CHECK(plain.first.ratings[6] == 0 && raised.first.ratings[6] != 0, "the signed player does not raise a position outside the XI");
    for (size_t p = 0; p < 14; ++p) CHECK(raised.first.ratings[p] >= plain.first.ratings[p], "position %zu fell", p);
    CHECK(same.first.ratings == plain.first.ratings, "another club's deal changed the ratings");
    CHECK(plain.second == wiped.second && plain.second == raised.second, "the generator differs");
  }
  // The day's posting step (ScoutComponent_CallerA) on the leg A world empties the list, unless the gate is closed.
  {
    const auto edit = slurp(dir + "edit81a_3.bin");
    ml::World w = platform::load_ml_world(edit);
    ml::MlTables t = base;
    vfs::Vfs v;
    v.mount_game(data);
    platform::read_scout_countries(v, t.transfers.scout);
    const auto st = platform::load_scout_edit_tables(edit);
    CHECK(!st.country_region.empty() && t.transfers.scout.country_region == st.country_region && t.transfers.scout.first_country_region == st.first_country_region, "Country.bin regions differ from the dump");
    std::vector<std::string> issues;
    w.scout = block;
    w.scout->found.assign(1, scout::ScoutEntry{});
    w.scene_active = false;
    scout::scout_post_day(w, t, w.date, issues);
    CHECK(w.scout->found.size() == 1, "posting step: ran behind a closed gate");
    w.scene_active = true;
    scout::scout_post_day(w, t, w.date, issues);
    CHECK(w.scout->found.empty() && issues.empty(), "posting step: %zu entries left, %zu issues", w.scout->found.size(), issues.size());
    // The day's search with the stops setting 31 no longer reports anything unported.
    w.transfer_stops = 31;
    competition::Xorshift128 rng;
    rng.s = entry[3];
    CHECK(scout::scout_day(w, t, false, rng).issues.empty(), "stops 31: issues");
  }
  std::printf("%s\n", fails ? "scout_day_test: FAILED" : "scout_day_test: ok");
  return fails ? 1 : 0;
}
