// T7b: ComAgent_SearchPassLayers against probe 69 (1 July 2022; log run69.log, EditData dumps at the pass's entry and end).
// Checks (brief_t7b_port.md):
//   1. NextClubBatch: from the logged layer objects the clubs and sets handed out equal the logged C lines.
//   2. The club plan (build_club_plan on edit69_lay.bin): tier, average, starters, lowest ratings and squad entries equal the logged plan.
//      A club whose plan differs is reported (the game caches plans between squad changes), not fitted.
//   3-5. Per-club and whole-pass results, generator and listing bits (see each check).
//   6. T7c: the accepted deals flushed (scout::flush_deals) equal the players' records in the next day's entry dump edit69_181.
//   7. Exit 4: a deal that would put a 41st player in a squad is refused at the flush and leaves its player intact.
//   8. The agents' persistent search index (World::agents.index): stale buckets, lasting marks, the event-day rebuild.
// Needs PES_DATA and PES_PRIVATE (77 otherwise; 77 also when the probe 69 files are missing or a dump is still incomplete).
#include <array>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "ml/ml_day.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"
#include "ml/date.h"
#include "scout/club_pass.h"
#include "scout/club_plan.h"
#include "scout/player_search.h"
#include "scout/search_layers.h"

using namespace pes;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

namespace {

constexpr size_t kDumpSize = 25653352;

std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), {});
}

struct LogEntry {  // one logged SQ entry (0x20 bytes)
  uint32_t index = 0, rating = 0, reg_pos = 0, form_pos = 0, age = 0, flags = 0;
};
struct LogResult { uint32_t index = 0, club = 0, process = 0, kind = 0; };
struct LogClub {
  int n = 0, set = 0;
  std::array<uint32_t, 4> s{};  // generator at Layer_Select entry
  std::vector<uint8_t> header;  // the plan's 0x1C0 bytes
  std::vector<LogEntry> squad;
  std::vector<LogResult> results;
  uint32_t handle() const { return uint32_t(header[0]) | uint32_t(header[1]) << 8 | uint32_t(header[2]) << 16 | uint32_t(header[3]) << 24; }
};
struct LogLayer { uint32_t cursor = 0, set = 0, n = 0; std::vector<uint32_t> clubs; };
struct Log {
  std::array<LogLayer, 4> layers;
  std::array<uint32_t, 4> s_layers{}, s_end{};
  std::vector<LogClub> clubs;
  std::vector<uint32_t> used;  // the club pass's results (R st=1): the players already handed out
};

std::array<uint32_t, 4> parse_s(const std::string& l) {
  std::array<uint32_t, 4> s{};
  for (size_t k = 0; k < 4; ++k) s[k] = uint32_t(std::stoul(l.substr(2 + 9 * k, 8), nullptr, 16));
  return s;
}

// A memory dump line ("00000000`6085be98  00000009`002b400b 00000000`040729a0" or dd form): the data dwords in memory order.
bool dump_dwords(const std::string& l, std::vector<uint32_t>& out) {
  if (l.size() < 20 || l[8] != '`' || l[17] != ' ') return false;
  size_t i = 19;
  while (i < l.size()) {
    while (i < l.size() && l[i] == ' ') ++i;
    size_t j = i;
    while (j < l.size() && l[j] != ' ') ++j;
    if (j == i) break;
    const std::string tok = l.substr(i, j - i);
    const size_t q = tok.find('`');
    if (q == std::string::npos) {
      out.push_back(uint32_t(std::stoul(tok, nullptr, 16)));
    } else {
      out.push_back(uint32_t(std::stoul(tok.substr(q + 1), nullptr, 16)));
      out.push_back(uint32_t(std::stoul(tok.substr(0, q), nullptr, 16)));
    }
    i = j;
  }
  return true;
}

bool parse_log(const std::string& path, Log& g) {
  std::ifstream f(path);
  if (!f) return false;
  enum { kNone, kLayers, kHeader, kSquad } mode = kNone;
  int cur_layer = -1;
  size_t squad_left = 0;
  std::vector<uint32_t> dw;
  bool in_layers = false, want_s_layers = false, want_s_club = false, ended = false, want_s_end = false;
  for (std::string l; std::getline(f, l);) {
    if (!l.empty() && l.back() == 13) l.pop_back();
    if (l.rfind("LAYERS ", 0) == 0) { in_layers = true; want_s_layers = true; continue; }
    if (!in_layers) {
      unsigned a1 = 0;
      if (std::sscanf(l.c_str(), "R %*u st=1 e=%x", &a1) == 1 && l.rfind("R ", 0) == 0) g.used.push_back(a1);
      continue;
    }
    if (l.rfind("LAYERS_END", 0) == 0) { ended = true; want_s_end = true; mode = kNone; continue; }
    if (l.rfind("S ", 0) == 0) {
      if (want_s_layers) { g.s_layers = parse_s(l); want_s_layers = false; }
      else if (want_s_end) { g.s_end = parse_s(l); want_s_end = false; }
      else if (want_s_club) { g.clubs.back().s = parse_s(l); want_s_club = false; mode = kHeader; dw.clear(); }
      continue;
    }
    unsigned a = 0, b = 0, c = 0, d = 0, e = 0;
    char h[16] = {};
    if (std::sscanf(l.c_str(), "LAYER %u obj=%*s d0=%*s cursor=%u kind=%u batch=%*u n=%u", &a, &b, &c, &d) == 4) {
      cur_layer = int(a);
      g.layers[a].cursor = b;
      g.layers[a].set = c;
      g.layers[a].n = d;
      continue;
    }
    if (std::sscanf(l.c_str(), "L %u %8s", &a, h) == 2 && l.size() == 12 && l[1] == ' ') { g.layers[a].clubs.push_back(uint32_t(std::stoul(h, nullptr, 16))); continue; }
    if (std::sscanf(l.c_str(), "C %u kind=%u plan=%*s", &a, &b) == 2 && l[0] == 'C' && l[1] == ' ') {
      LogClub lc;
      lc.n = int(a);
      lc.set = int(b);
      g.clubs.push_back(lc);
      want_s_club = true;
      mode = kNone;
      continue;
    }
    if (g.clubs.empty() || ended) continue;
    LogClub& lc = g.clubs.back();
    if (std::sscanf(l.c_str(), "SQ %u", &a) == 1 && l.rfind("SQ", 0) == 0) {
      for (uint32_t w : dw) for (int k = 0; k < 4; ++k) lc.header.push_back(uint8_t(w >> (8 * k)));
      dw.clear();
      mode = kSquad;
      squad_left = a * 8;
      if (a == 0) mode = kNone;
      continue;
    }
    if (mode == kHeader || mode == kSquad) {
      if (!dump_dwords(l, dw)) { if (mode == kSquad && dw.size() >= squad_left) mode = kNone; }
      if (mode == kSquad && dw.size() >= squad_left) {
        for (size_t k = 0; k + 8 <= dw.size(); k += 8) lc.squad.push_back({dw[k], dw[k + 3], dw[k + 4], dw[k + 5], dw[k + 6], dw[k + 7]});
        dw.clear();
        mode = kNone;
      }
      continue;
    }
    if (std::sscanf(l.c_str(), "R %*u st=2 e=%x %*x %x %x %x", &a, &b, &c, &d) == 4 && l.rfind("R ", 0) == 0) {
      (void)e;
      lc.results.push_back({a, b, c & 0xFF, d});
    }
  }
  (void)cur_layer;
  (void)mode;
  return ended && g.clubs.size() == 30;
}

}  // namespace

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  const std::string root = std::string(priv) + "/probe69/out/";
  Log log;
  if (!parse_log(root + "run69.log", log)) { std::printf("probe 69 log missing or incomplete: skipped\n"); return 77; }
  const ml::MlTables t = platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  CHECK(t.transfers.search.loaded);
  std::printf("log: %zu clubs; layers cursor/set/n: ", log.clubs.size());
  for (const auto& l : log.layers) std::printf("%u/%u/%u(%zu) ", l.cursor, l.set, l.n, l.clubs.size());
  std::printf("\n");

  // The difficulty byte (EditData +0x1789485) is read from the entry dump when it is complete; the probe's batch sizes 3, 6, 9, 12 are
  // the row byte 2 + difficulty of the four layer rows.
  const std::vector<uint8_t> lay = slurp(root + "edit69_lay.bin");
  uint8_t difficulty = 0;
  if (lay.size() == kDumpSize) difficulty = lay[0x1789485];
  else if (lay.size() > 0x1789485) difficulty = lay[0x1789485];
  std::printf("difficulty %u (dump %zu bytes)\n", unsigned(difficulty), lay.size());

  // ---- check 1: NextClubBatch ----
  {
    std::array<scout::SearchLayer, 4> layers;
    for (int k = 0; k < 4; ++k) {
      layers[size_t(k)].layer = k;
      layers[size_t(k)].clubs = log.layers[size_t(k)].clubs;
      layers[size_t(k)].cursor = log.layers[size_t(k)].cursor;
      layers[size_t(k)].set = int(log.layers[size_t(k)].set);
    }
    competition::Xorshift128 rng;
    rng.s = log.s_layers;
    size_t at = 0, ok = 0;
    for (int k = 0; k < 4; ++k) {
      const scout::ClubBatch b = scout::next_club_batch(layers[size_t(k)], t.transfers.search, difficulty, rng);
      for (uint32_t club : b.clubs) {
        if (at < log.clubs.size()) {
          const LogClub& lc = log.clubs[at];
          const bool same = lc.handle() == club && lc.set == b.set;
          if (same) ++ok;
          else std::printf("check 1: C%d: ours club %08x set %d, logged %08x set %d\n", lc.n, club, b.set, lc.handle(), lc.set);
        }
        ++at;
      }
    }
    std::printf("check 1 (NextClubBatch): %zu of %zu clubs and sets equal (ours handed out %zu)\n", ok, log.clubs.size(), at);
    CHECK(ok == log.clubs.size() && at == log.clubs.size());
  }

  // ---- check 2: the plans ----
  if (lay.size() != kDumpSize) { std::printf("edit69_lay.bin incomplete (%zu of %zu bytes): checks 2.. skipped\n", lay.size(), kDumpSize); return fails ? 1 : 77; }
  const ml::World w0 = platform::load_ml_world(lay);
  ml::World w = w0;
  {
    size_t ok = 0;
    for (const LogClub& lc : log.clubs) {
      size_t ti = w.teams.size();
      for (size_t k = 0; k < w.teams.size(); ++k) if (w.teams[k].handle == lc.handle()) ti = k;
      if (ti == w.teams.size()) { std::printf("check 2: C%d club %08x not in the dump\n", lc.n, lc.handle()); continue; }
      const scout::ClubPlan p = scout::build_club_plan(w, t, ti);
      std::string why;
      auto bad = [&](const std::string& s) { if (why.empty()) why = s; };
      if (p.tier != lc.header[4]) bad("tier ours " + std::to_string(p.tier) + " logged " + std::to_string(lc.header[4]));
      if (p.average != lc.header[0x1A2]) bad("average ours " + std::to_string(p.average) + " logged " + std::to_string(lc.header[0x1A2]));
      for (size_t i = 0; i < 13; ++i) {
        if (p.starters_at[i] != lc.header[0x188 + i]) bad("starters_at[" + std::to_string(i) + "]");
        if (p.low[i] != lc.header[0x195 + i]) bad("low[" + std::to_string(i) + "]");
      }
      if (p.squad.size() != lc.squad.size()) bad("squad size ours " + std::to_string(p.squad.size()) + " logged " + std::to_string(lc.squad.size()));
      else
        for (size_t i = 0; i < p.squad.size(); ++i) {
          const scout::PlanEntry& e = p.squad[i];
          const LogEntry& g = lc.squad[i];
          if (e.player != g.index || e.rating != g.rating || uint32_t(e.reg_pos) != g.reg_pos || uint32_t(e.slot_pos) != g.form_pos ||
              uint32_t(e.age) != g.age || e.flags != g.flags) {
            bad("entry " + std::to_string(i) + " ours " + std::to_string(e.player) + "/" + std::to_string(e.rating) + "/" + std::to_string(e.reg_pos) + "/" +
                std::to_string(e.slot_pos) + "/" + std::to_string(e.age) + "/" + std::to_string(e.flags) + " logged " + std::to_string(g.index) + "/" +
                std::to_string(g.rating) + "/" + std::to_string(g.reg_pos) + "/" + std::to_string(g.form_pos) + "/" + std::to_string(g.age) + "/" +
                std::to_string(g.flags));
            break;
          }
        }
      if (why.empty()) ++ok;
      else std::printf("check 2: C%d club %08x: %s\n", lc.n, lc.handle(), why.c_str());
    }
    std::printf("check 2 (plans): %zu of %zu equal\n", ok, log.clubs.size());
    CHECK(ok == log.clubs.size());
  }

  // ---- check 3: per club (sets 2 and 3), seeded with the C's logged S ----
  {
    const uint32_t today = ml::make_date(2022, 7, 1);
    w.date = today;
    w.day = ml::day_of_year(today);
    std::array<scout::SearchLayer, 4> layers;
    for (int k = 0; k < 4; ++k) {
      layers[size_t(k)].layer = k;
      layers[size_t(k)].clubs = log.layers[size_t(k)].clubs;
      layers[size_t(k)].cursor = log.layers[size_t(k)].cursor;
      layers[size_t(k)].set = int(log.layers[size_t(k)].set);
    }
    competition::Xorshift128 rng;
    rng.s = log.s_layers;
    const std::vector<uint32_t>& used = log.used;  // the club pass's results; the layers' own marks are ours
    size_t at = 0, ok = 0, tried = 0;
    scout::LayerPassHooks hooks;
    hooks.before = [&](const scout::LayerClubEvent&, competition::Xorshift128& g) {
      if (at < log.clubs.size()) g.s = log.clubs[at].s;
    };
    hooks.after = [&](const scout::LayerClubEvent& ev, const std::vector<scout::SearchResult>& res, competition::Xorshift128& g) {
      const LogClub& lc = log.clubs[at];
      const std::array<uint32_t, 4>& want = at + 1 < log.clubs.size() ? log.clubs[at + 1].s : log.s_end;
      ++at;
      ++tried;
      std::string why;
      if (res.size() != lc.results.size()) why = "result count ours " + std::to_string(res.size()) + " logged " + std::to_string(lc.results.size());
      for (size_t i = 0; why.empty() && i < res.size(); ++i) {
        const LogResult& r = lc.results[i];
        if (res[i].player != r.index || res[i].process != r.process || res[i].kind != r.kind)
          why = "result " + std::to_string(i) + " ours player " + std::to_string(res[i].player) + " process " + std::to_string(res[i].process) + " kind " +
                std::to_string(res[i].kind) + ", logged player " + std::to_string(r.index) + " process " + std::to_string(r.process) + " kind " + std::to_string(r.kind);
      }
      if (why.empty() && g.s != want) why = "generator after the club differs";
      if (why.empty()) ++ok;
      std::printf("check 3: C%d set %d club %08x: %s%s%s\n", lc.n, ev.set, ev.club, why.empty() ? "pass" : "FAIL ", why.c_str(), "");
    };
    const scout::ClubPassReport rep = scout::run_layer_pass(w, t, rng, layers, difficulty, used, hooks);
    for (const std::string& s : rep.issues) std::printf("issue: %s\n", s.c_str());
    std::printf("check 3 (per club): %zu of %zu equal\n", ok, tried);
    CHECK(at == log.clubs.size());
    CHECK(ok == tried && tried == 30);
  }

  // ---- checks 4 and 5: the whole pass seeded once with the LAYERS S ----
  {
    ml::World w4 = w0;
    w4.date = ml::make_date(2022, 7, 1);
    w4.day = ml::day_of_year(w4.date);
    std::array<scout::SearchLayer, 4> layers;
    for (int k = 0; k < 4; ++k) {
      layers[size_t(k)].layer = k;
      layers[size_t(k)].clubs = log.layers[size_t(k)].clubs;
      layers[size_t(k)].cursor = log.layers[size_t(k)].cursor;
      layers[size_t(k)].set = int(log.layers[size_t(k)].set);
    }
    competition::Xorshift128 rng;
    rng.s = log.s_layers;
    size_t at = 0, same = 0;
    scout::LayerPassHooks hooks;
    hooks.after = [&](const scout::LayerClubEvent& ev, const std::vector<scout::SearchResult>& res, competition::Xorshift128&) {
      const LogClub& lc = log.clubs[at++];
      bool eq = res.size() == lc.results.size();
      for (size_t i = 0; eq && i < res.size(); ++i)
        eq = res[i].player == lc.results[i].index && res[i].process == lc.results[i].process && res[i].kind == lc.results[i].kind;
      if (eq) ++same;
      else std::printf("check 4: C%d set %d club %08x: results differ (ours %zu, logged %zu)\n", lc.n, ev.set, ev.club, res.size(), lc.results.size());
    };
    const scout::ClubPassReport rep = scout::run_layer_pass(w4, t, rng, layers, difficulty, log.used, hooks);
    for (const std::string& s : rep.issues) std::printf("issue: %s\n", s.c_str());
    const bool gen = rng.s == log.s_end;
    std::printf("check 4 (whole pass): %zu of %zu clubs' results equal; generator at the end %s LAYERS_END's S\n", same, log.clubs.size(), gen ? "equals" : "DIFFERS from");
    CHECK(at == log.clubs.size() && same == log.clubs.size() && gen);

    const std::vector<uint8_t> endd = slurp(root + "edit69_layend.bin");
    if (endd.size() != kDumpSize) { std::printf("edit69_layend.bin incomplete: check 5 skipped\n"); return fails ? 1 : 77; }
    const ml::World we = platform::load_ml_world(endd);
    size_t moved = 0, hit = 0, extra = 0, missed = 0;
    for (size_t i = 0; i < w4.players.size() && i < we.players.size(); ++i) {
      const uint32_t before = (w0.players[i].f14a & 6), game = (we.players[i].f14a & 6), ours = (w4.players[i].f14a & 6);
      if (before != game) {
        ++moved;
        if (ours == game) ++hit; else { ++missed; if (missed <= 5) std::printf("check 5: player %zu bits lay %x layend %x ours %x\n", i, before, game, ours); }
      } else if (ours != before) {
        ++extra;
        if (extra <= 5) std::printf("check 5: player %zu changed by us only: lay %x ours %x\n", i, before, ours);
      }
    }
    std::printf("check 5 (listing bits): %zu players change in the game; ours equal on %zu, differ on %zu; %zu players change only in ours\n", moved, hit, missed, extra);
    CHECK(hit == moved && extra == 0);

    // ---- check 6 (T7c): the deals flushed (scout::flush_deals, ComAgent_FlushDeals at the step's last agent component) against the next
    // day's entry dump edit69_181: each deal's player at the buyer and no longer at the seller, with the offer's contract and the move's
    // record fields. Nothing else of the step (the season switch, the user club's sales, free-agent moves) touches these players.
    const std::vector<uint8_t> d181 = slurp(root + "edit69_181.bin");
    if (d181.size() != kDumpSize) { std::printf("edit69_181.bin incomplete: check 6 skipped\n"); return fails ? 1 : 77; }
    const ml::World wn = platform::load_ml_world(d181);
    const ml::World w4_pre = w4;  // check 7 starts from the World before the flush
    const scout::ClubPassReport fr = scout::flush_deals(w4, t, rep.deals);
    for (const std::string& s : fr.issues) std::printf("issue (flush): %s\n", s.c_str());
    std::printf("flush: %zu executed, %zu refused by the re-check\n", fr.deals.size(), fr.refused);
    auto in_roster = [](const ml::World& x, uint32_t team, uint32_t p) {
      const ml::Team* tm = x.team_of(team);
      return tm && std::find(tm->roster.begin(), tm->roster.end(), p) != tm->roster.end();
    };
    size_t equal = 0;
    for (const scout::PassDeal& d : rep.deals) {
      const ml::Player &o = w4.players[d.player], &q = wn.players[d.player];
      std::string why;
      auto cmp = [&](const char* name, uint64_t ours, uint64_t game) {
        if (ours != game) why += std::string(" ") + name + " ours " + std::to_string(ours) + " game " + std::to_string(game);
      };
      cmp("at buyer", in_roster(w4, d.buyer, d.player), in_roster(wn, d.buyer, d.player));
      if (d.seller != 0xFFFFFFFFu) cmp("at seller", in_roster(w4, d.seller, d.player), in_roster(wn, d.seller, d.player));
      cmp("slot0", o.team0, q.team0);
      cmp("contract", uint64_t(o.contract_year) * 100 + o.contract_month, uint64_t(q.contract_year) * 100 + q.contract_month);
      cmp("wage", o.wage, q.wage);
      cmp("+0x160", o.loan_owner, q.loan_owner);
      cmp("+0x148", o.f148, q.f148);
      cmp("+0x14A", o.f14a, q.f14a);
      cmp("+0x13C", o.w13c, q.w13c);
      cmp("loan end", o.loan_end, q.loan_end);
      if (why.empty()) ++equal;
      else std::printf("check 6: player %u (%s to %08x):%s\n", d.player, d.loan ? "loan" : "transfer", d.buyer, why.c_str());
    }
    std::printf("check 6 (flushed deals): %zu of %zu players equal to edit69_181\n", equal, rep.deals.size());
    CHECK(rep.deals.size() == 29 && equal == rep.deals.size());

    // ---- check 7 (exit 4 regression): accepted offers into a nearly full squad. The flush re-checks each deal on the World as the
    // earlier deals left it (ComAgent_Offer_Check from ComAgent_SendNegotiation's slot 14), so the deal that would be the 41st is refused
    // and its player stays at his club with his record intact. A control flush of that deal alone (squad not filled) executes it.
    {
      const uint32_t kNone = 0xFFFFFFFFu;
      auto blocked = [](const ml::Player& x) { return (x.w13c >> 26 & 1) || (x.age & 0xFF) >= 45 || (x.w13c & 0xF) == 4; };
      const ml::Team* buyer = nullptr;
      const ml::Team* seller = nullptr;
      for (const ml::Team& tm : w4_pre.teams) {
        if (!scout::agent_club(tm) || tm.user || !ml::is_club_team(tm)) continue;
        if (!buyer && tm.roster.size() >= 30 && tm.roster.size() < 40) buyer = &tm;
        else if (!seller && tm.roster.size() >= 25 && tm.roster.size() <= 39) seller = &tm;
      }
      CHECK(buyer && seller);
      if (buyer && seller) {
        uint32_t moved = kNone;  // the seller's first own player (not loaned in or out, not blocked)
        for (uint32_t x : seller->roster)
          if (!(w4_pre.players[x].f14a & 1) && (w4_pre.players[x].w13c & 0xF) == 0 && !blocked(w4_pre.players[x])) { moved = x; break; }
        std::vector<scout::PassDeal> deals;
        const size_t room = 40 - buyer->roster.size();
        for (uint32_t x = 0; x < w4_pre.players.size() && deals.size() < room; ++x) {
          const ml::Player& pl = w4_pre.players[x];
          if (pl.team0 != kNone || (pl.w13c & 0xF) != 2 || blocked(pl) || pl.loan_owner != kNone) continue;
          scout::PassDeal d;  // a free agent's contract offer (state 2: no transfer offer)
          d.player = x;
          d.buyer = buyer->handle;
          d.seller = kNone;
          d.contract_end = ml::make_date(2024, 6, 30);
          d.wage = pl.wage;
          deals.push_back(d);
        }
        CHECK(moved != kNone && deals.size() == room);
        scout::PassDeal last;  // the 41st: a club player's transfer and contract offers
        last.player = moved;
        last.buyer = buyer->handle;
        last.seller = seller->handle;
        last.transfer = true;
        last.contract_end = ml::make_date(2024, 6, 30);
        last.wage = w4_pre.players[moved].wage;
        for (scout::PassDeal& d : deals) d.plan_kind = 1;
        last.plan_kind = 1;

        ml::World ctl = w4_pre;
        const scout::ClubPassReport c = scout::flush_deals(ctl, t, {last});
        CHECK(c.deals.size() == 1 && c.refused == 0);

        ml::World wf = w4_pre;
        deals.push_back(last);
        const scout::ClubPassReport f = scout::flush_deals(wf, t, deals);
        const ml::Player &a = w4_pre.players[moved], &b = wf.players[moved];
        const bool intact = in_roster(wf, seller->handle, moved) && !in_roster(wf, buyer->handle, moved) && b.team0 == a.team0 &&
                            b.w13c == a.w13c && b.contract_year == a.contract_year && b.contract_month == a.contract_month &&
                            b.wage == a.wage && b.loan_owner == a.loan_owner && b.f148 == a.f148 && b.f14a == a.f14a;
        size_t slot0_outside = 0;  // dup_player_12c_set_without_club for the buyer
        for (uint32_t x = 0; x < wf.players.size(); ++x)
          if (wf.players[x].team0 == buyer->handle && !in_roster(wf, buyer->handle, x)) ++slot0_outside;
        const size_t squad = wf.team_of(buyer->handle)->roster.size();
        std::printf("check 7 (squad cap at the flush): buyer %08x from %zu, %zu executed, %zu refused, squad %zu, refused player intact %d, "
                    "slot 0 outside the squad %zu; control %zu executed\n", buyer->handle, buyer->roster.size(), f.deals.size(), f.refused,
                    squad, int(intact), slot0_outside, c.deals.size());
        CHECK(f.deals.size() == room && f.refused == 1 && squad == 40 && intact && slot0_outside == 0);
      }
      {  // 8. The persistent index: a record whose abilities change after the rebuild (a regen) stays in its old bucket; a mark lasts
         //    over later passes; the next rebuild puts him in his current bucket with live flags.
        ml::World wi = w4_pre;
        pes::competition::Xorshift128 r8;
        r8.s = {1u, 2u, 3u, 4u};
        const auto where = [&](uint32_t p, uint32_t& flags) {
          for (size_t b = 0; b < wi.agents.index.buckets.size(); ++b)
            for (const ml::SearchIndexEntry& e : wi.agents.index.buckets[b]) if (e.player == p) { flags = e.flags; return int(b); }
          return -1;
        };
        scout::Searcher(wi, t, r8).prepare();
        uint32_t p = kNone, q = kNone, fl = 0;
        int bp = -1, bq = -1;
        for (const auto& bk : wi.agents.index.buckets)
          for (const ml::SearchIndexEntry& e : bk) if (p == kNone && e.flags && wi.players[e.player].team0 == kNone) p = e.player;
        bp = where(p, fl);
        for (size_t b = 0; b < wi.agents.index.buckets.size() && q == kNone; ++b)
          if (std::abs(int(b) - bp) >= 3 && !wi.agents.index.buckets[b].empty()) { q = wi.agents.index.buckets[b][0].player; bq = int(b); }
        CHECK(p != kNone && q != kNone);
        if (p != kNone && q != kNone) {
          wi.dev[p].f = wi.dev[q].f;  // his abilities change after the rebuild
          scout::Searcher(wi, t, r8).prepare();
          const int b1 = where(p, fl);
          const bool stale = b1 == bp && fl != 0;
          { scout::Searcher s(wi, t, r8); s.prepare(); s.mark_used(p); }
          scout::Searcher(wi, t, r8).prepare();
          const int b2 = where(p, fl);
          const bool marked = b2 == bp && fl == 0;
          scout::Searcher(wi, t, r8).rebuild_index();
          scout::Searcher(wi, t, r8).prepare();
          const int b3 = where(p, fl);
          const bool rebuilt = b3 == bq && fl != 0;
          std::printf("check 8 (persistent index): player %u bucket %d -> after the change %d (stale %d), marked next pass %d, rebuilt %d -> %d (%d)\n",
                      p, bp, b1, int(stale), int(marked), bq, b3, int(rebuilt));
          CHECK(stale && marked && rebuilt);
        }
      }
    }
  }
  std::printf(fails ? "FAILED\n" : "ok\n");
  return fails ? 1 : 0;
}
