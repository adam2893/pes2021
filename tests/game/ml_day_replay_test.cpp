// Master League day driver against the probe logs. For every span between two DAY lines (probe 38 days 75, 76, 79;
// probe 40 days 149-180) one run_day from the span's dump must give the same sequence of system blocks as the log's
// draw sites, and each modelled system, resynchronised to the logged generator state at its block start (the span's
// S state stepped once per logged draw line), must draw the logged bounds. Dump edit<P>_<n>.bin is the state at DAY
// line n; the weekly roll may fall back to dump n + 1 (injuries from the span's matches are not modelled).
// Needs PES_DATA (exe next to the data dir) and PES_PRIVATE; skips otherwise.
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include "pc/editdata.h"
#include "pc/exe_tables.h"
#include "ml/exhibition_sides.h"
#include "ml/ml_day_internal.h"
#include "ml/regulation_queries.h"

using pes::ml::Block;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

using State = std::array<uint32_t, 4>;
struct Draw { uint32_t bound; uint64_t site; };  // Next logs bound 0
struct Mark { size_t at; uint32_t record; };
struct Span {
  int day = 0;
  State s{};
  std::vector<Draw> d;
  std::vector<Mark> marks;
  std::vector<State> st;  // st[i] = state before draw i
};
struct LogBlock { Block kind; size_t start, count; };

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}
static State step(State s) {
  const uint32_t t = s[0] ^ (s[0] << 11);
  return {s[1], s[2], s[3], s[3] ^ (s[3] >> 19) ^ t ^ (t >> 8)};
}

static std::vector<Span> parse_log(const std::string& path, int dropped_span, size_t dropped_at) {
  std::ifstream f(path);
  std::vector<Span> out;
  uint64_t base = 0;
  bool want_state = false;
  for (std::string l; std::getline(f, l);) {
    if (!l.empty() && l.back() == 13) l.pop_back();
    if (l.rfind("DAY ", 0) == 0) {
      out.emplace_back();
      out.back().day = std::stoi(l.substr(l.find("day=") + 4));
      if (!base) base = std::stoull(l.substr(l.find("edit=") + 5), nullptr, 16);
      want_state = true;
    } else if (out.empty()) {
      continue;
    } else if (want_state && l.rfind("S ", 0) == 0) {
      for (size_t k = 0; k < 4; ++k) out.back().s[k] = uint32_t(std::stoul(l.substr(2 + 9 * k, 8), nullptr, 16));
      want_state = false;
    } else if (l.rfind("B ", 0) == 0 && l.size() > 10) {
      const size_t sp = l.find(' ', 2);
      out.back().d.push_back({uint32_t(std::stoull(l.substr(2, sp - 2))), std::stoull(l.substr(sp + 1), nullptr, 16)});
    } else if (l.rfind("N ", 0) == 0) {
      out.back().d.push_back({0, std::stoull(l.substr(2), nullptr, 16)});
    } else if (l.rfind("M ", 0) == 0) {
      const uint64_t off = std::stoull(l.substr(2), nullptr, 16) - base;
      if (off >= 0xE9FF08 && (off - 0xE9FF08) % 0x254 == 0)
        out.back().marks.push_back({out.back().d.size(), uint32_t((off - 0xE9FF08) / 0x254)});
    }
  }
  // A draw line the log lost (a missed breakpoint hit): probe 38 span 3 has no r3 line for one condition draw.
  if (dropped_span > 0 && size_t(dropped_span) <= out.size()) {
    Span& s = out[size_t(dropped_span - 1)];
    if (dropped_at <= s.d.size()) {
      s.d.insert(s.d.begin() + long(dropped_at), Draw{100, 0x14132F531});
      for (auto& m : s.marks) if (m.at > dropped_at) ++m.at;
    }
  }
  for (Span& s : out) {
    s.st.push_back(s.s);
    for (size_t i = 0; i < s.d.size(); ++i) s.st.push_back(step(s.st.back()));
  }
  return out;
}

static std::optional<Block> classify(uint64_t site) {
  switch (site) {
    case 0x141332397: case 0x141331D2F: case 0x141332CA1: case 0x141332CCD: case 0x141332D16: case 0x1413324DA:
    case 0x141332503: case 0x141332527: case 0x14133254C: case 0x141333545: case 0x141332D6C: case 0x141332D8A:
    case 0x141508866: case 0x141332ADC: return Block::Match;
    case 0x1412DE165: return Block::Weekly;
    case 0x1412E0063: return Block::UserPoints;
    case 0x14132895B: case 0x14132890D: case 0x141328285: return Block::DevSample;
    case 0x141321A65: return Block::MonthPass;
    case 0x140F1DDD9: return Block::Scout;
    case 0x14154F70C: return Block::UserMatchRoll;
    case 0x144AEB2F5: return Block::UserMatchRoll;  // 0x144AEB2C0 Below(3), after the pass shuffle
    case 0x14152CD70: return Block::KnockoutDraw;
    case 0x140F621E5: return Block::KnockoutDraw;  // Random_ShuffleMsvc (the reg 105/107 deal)
    case 0x14132FEC7: return Block::Injury;
    case 0x14132F48D: case 0x14132F50A: case 0x14132F531: case 0x14132F55B: return Block::Condition;
    case 0x14153ED80: case 0x14153EE75: return Block::Boost;
    case 0x140F62852: return Block::Transfer;
    case 0x140FD0D4F: return Block::Transfer;  // FUN_140FD0550, the retirement-flag roll (TransferManager message, events 0x10 / 0xE)
    case 0x140FA5D44: return Block::Coaches;  // the clubs that offer the manager a post (ml/manager_offers.h)
    case 0x14154ECEB: case 0x14154EC4B: case 0x14154EC8F: return Block::Filing;  // Competition_Calendar_PickMatchSlot: Below(2) / share / list
  }
  return std::nullopt;
}

// Maximal runs of one system's sites; the boost's shuffle Next belongs to a boost block only right after its draws.
static std::vector<LogBlock> blocks_of(const Span& s) {
  std::vector<LogBlock> out;
  std::optional<Block> prev;
  for (size_t i = 0; i < s.d.size(); ++i) {
    std::optional<Block> c = classify(s.d[i].site);
    if (s.d[i].site == 0x140F19FD5 && prev && *prev == Block::Boost) c = Block::Boost;
    // the user-match pass shuffle (0x14475D910, FUN_141551080), right after the weather roll; the scout step's shuffle uses the same site
    if (s.d[i].site == 0x14475D985 && prev && *prev == Block::UserMatchRoll) c = Block::UserMatchRoll;
    // the venue draw (Competition_Match_PickVenue), right after its slot draw
    if (s.d[i].site == 0x14154F41C && prev && *prev == Block::Filing) c = Block::Filing;
    if (c && prev && *c == *prev && !out.empty() && out.back().start + out.back().count == i) ++out.back().count;
    else if (c) out.push_back({*c, i, 1});
    prev = c;
  }
  return out;
}

static std::vector<Block> collapse(const std::vector<Block>& v) {
  std::vector<Block> o;
  for (Block b : v) if (o.empty() || o.back() != b) o.push_back(b);
  return o;
}
static std::string names(const std::vector<Block>& v) {
  std::string s;
  for (Block b : v) s += std::string(s.empty() ? "" : ",") + pes::ml::block_name(b);
  return s;
}

struct Run {
  pes::ml::DayReport rep;
  std::vector<std::pair<uint32_t, bool>> match_ok;  // record, bounds equal to the log
  std::map<uint32_t, std::string> match_diff;       // record -> "logged n, model m, first difference i" when not equal
  std::map<Block, std::vector<uint32_t>> want;      // concatenated logged bounds per modelled system
  size_t matches_logged = 0;
  pes::ml::World world;
  uint32_t date0 = 0;
  int day0 = 0, year0 = 0;  // the world's clock before the day ran
};

static std::vector<uint32_t> bounds_of(const Span& s, size_t a, size_t n) {
  std::vector<uint32_t> v;
  for (size_t i = a; i < a + n && i < s.d.size(); ++i) v.push_back(s.d[i].bound);
  return v;
}

// stop: the span's end date (0 = the driver's default). clock: world whose date and day replace the dump's (the
// weekly fallback runs the day on the next dump's player state).
static Run replay(const std::vector<uint8_t>& dump, const Span& sp, const pes::ml::MlTables& tab, bool free_run,
                  uint32_t stop = 0, const Run* clock = nullptr) {
  Run r;
  r.world = pes::platform::load_ml_world(dump);
  if (clock) { r.world.date = clock->date0; r.world.day = clock->day0; r.world.year = clock->year0; }
  r.date0 = r.world.date; r.day0 = r.world.day; r.year0 = r.world.year;
  const auto lb = blocks_of(sp);
  std::map<Block, size_t> next;
  std::map<uint32_t, size_t> mark_at;
  for (const Mark& m : sp.marks) mark_at[m.record] = m.at;
  r.matches_logged = sp.marks.size();
  for (const LogBlock& b : lb)
    if (b.kind != Block::Match) {
      auto& w = r.want[b.kind];
      const auto v = bounds_of(sp, b.start, b.count);
      w.insert(w.end(), v.begin(), v.end());
    }
  pes::competition::Xorshift128 rng;
  rng.s = sp.s;
  pes::ml::MlOptions opt;
  opt.stop_date = stop;
  opt.sim_user_matches = true;  // the probe runs simulate the user club's matches too (they have M lines)
  if (!free_run) {
    opt.present = [&](Block k) {
      for (const LogBlock& b : lb) if (b.kind == k) return true;
      return false;
    };
    opt.on_block = [&](Block k, uint32_t item, pes::competition::Xorshift128& g) {
      if (k == Block::Match) {
        auto it = mark_at.find(item);
        if (it != mark_at.end()) g.s = sp.st[it->second];
        return;
      }
      size_t& n = next[k];
      size_t seen = 0;
      for (const LogBlock& b : lb)
        if (b.kind == k && seen++ == n) { g.s = sp.st[b.start]; break; }
      ++n;
    };
  } else {
    rng.s = {1, 2, 3, 4};
  }
  pes::ml::run_day(r.world, tab, rng, &r.rep, opt);
  if (!free_run)
    for (const auto& b : r.rep.blocks) {
      if (b.kind != Block::Match) continue;
      auto it = mark_at.find(b.item);
      bool ok = false;
      if (it != mark_at.end()) {
        size_t n = 0;  // the match's logged draws: match-class lines from its mark up to the next mark
        while (it->second + n < sp.d.size() && classify(sp.d[it->second + n].site) == Block::Match &&
               (n == 0 || !std::any_of(sp.marks.begin(), sp.marks.end(), [&](const Mark& m) { return m.at == it->second + n; })))
          ++n;
        const auto lg = bounds_of(sp, it->second, n);
        ok = lg == b.bounds;
        size_t i = 0;
        while (i < lg.size() && i < b.bounds.size() && lg[i] == b.bounds[i]) ++i;
        char buf[160];
        if (i < lg.size() && i < b.bounds.size())
          std::snprintf(buf, sizeof buf, "logged %zu, model %zu, first difference at %zu (site %llx: logged bound %u, model %u)",
                        lg.size(), b.bounds.size(), i, (unsigned long long)sp.d[it->second + i].site, lg[i], b.bounds[i]);
        else
          std::snprintf(buf, sizeof buf, "logged %zu, model %zu, first difference at %zu", lg.size(), b.bounds.size(), i);
        if (!ok) {
          std::string d = buf;
          for (const auto& m : r.world.matches)
            if (m.record == b.item) d += " model goals " + std::to_string(m.home_goals) + "-" + std::to_string(m.away_goals);
          r.match_diff[b.item] = d;
        }
      }
      r.match_ok.push_back({b.item, ok});
    }
  return r;
}

// Chained: the whole day from the span's logged start state with no resynchronisation. Returns how many leading
// draws equal the log, and the number of logged draws before the first transfer-area draw (the only unmodelled block).
// With `through_events` the daily player-event roll runs too (no pending list, no manager lists: both unknown for these
// probes) and the comparison runs to the end of the logged player-event draws (sites 0x140F62852, 0x140F628D3, 0x140F62B15).
static std::pair<size_t, size_t> chained(const std::vector<uint8_t>& dump, const Span& sp, const pes::ml::MlTables& tab,
                                         uint32_t stop, bool through_events = false) {
  auto w = pes::platform::load_ml_world(dump);
  pes::competition::Xorshift128 rng;
  rng.s = sp.s;
  pes::ml::MlOptions opt;
  opt.stop_date = stop;
  opt.sim_user_matches = true;
  pes::ml::PlayerEventHooks hooks;
  if (through_events) opt.player_events = &hooks;
  pes::ml::DayReport rep;
  pes::ml::run_day(w, tab, rng, &rep, opt);
  std::vector<uint32_t> model;
  for (const auto& b : rep.blocks) model.insert(model.end(), b.bounds.begin(), b.bounds.end());
  size_t want = 0;
  while (want < sp.d.size() && classify(sp.d[want].site) != Block::Transfer) ++want;
  if (through_events)
    for (size_t i = want; i < sp.d.size() && (sp.d[i].site == 0x140F62852 || sp.d[i].site == 0x140F628D3 || sp.d[i].site == 0x140F62B15); ++i) want = i + 1;
  size_t eq = 0;
  while (eq < want && eq < model.size() && model[eq] == sp.d[eq].bound) ++eq;
  if (std::getenv("CHAIN_DUMP") && eq < want) {  // debug: the logged and model bounds around the first difference
    for (size_t i = eq >= 4 ? eq - 4 : 0; i < eq + 8 && i < want; ++i)
      std::printf("    %zu: log %llx %u model %s\n", i, (unsigned long long)sp.d[i].site, sp.d[i].bound,
                  i < model.size() ? std::to_string(model[i]).c_str() : "-");
    size_t at = 0;
    for (const auto& b : rep.blocks) {
      if (at + b.bounds.size() > eq) { std::printf("    model block %d item %u at %zu (%zu draws)\n", int(b.kind), b.item, at, b.bounds.size()); break; }
      at += b.bounds.size();
    }
  }
  return {eq, want};
}

static std::vector<Block> kinds(const pes::ml::DayReport& rep) {
  std::vector<Block> v;
  for (const auto& b : rep.blocks) v.push_back(b.kind);
  return collapse(v);
}

struct Totals {
  int spans = 0, order_ok = 0, free_order_ok = 0, free_italy = 0, stop_ok = 0, stop_n = 0, inj = 0, inj_ok = 0, um = 0, um_ok = 0, mor = 0, mor_ok = 0, chain_n = 0, chain_ok = 0, chain2_ok = 0, offers = 0, offers_ok = 0;
  int m_user_ok = 0, m_user = 0, m_cpu_ok = 0, m_cpu = 0, m_unlogged = 0;
  int ph_n = 0, ph_ok = 0, ph_shown = 0, ph_user = 0;
  int weekly = 0, weekly_ok = 0, weekly_alt = 0, dev = 0, dev_ok = 0, cond = 0, cond_ok = 0, boost = 0, boost_ok = 0;
  long lv_ok = 0, lv_all = 0;
};

static void do_probe(const char* label, const std::string& dir, const std::string& log, const std::string& prefix,
                     const std::vector<int>& days, int dropped_span, size_t dropped_at, const pes::ml::MlTables& tab,
                     Totals& T) {
  const auto spans = parse_log(dir + log, dropped_span, dropped_at);
  std::printf("%s: %zu spans in the log\n", label, spans.size());
  for (size_t n = 1; n <= spans.size(); ++n) {
    const Span& sp = spans[n - 1];
    bool wanted = false;
    for (int d : days) wanted = wanted || d == sp.day;
    if (!wanted) continue;
    const auto A = slurp(dir + "edit" + prefix + "_" + std::to_string(n) + ".bin");
    if (A.empty()) { std::printf("  span %zu dump missing\n", n); ++fails; continue; }
    const auto B = slurp(dir + "edit" + prefix + "_" + std::to_string(n + 1) + ".bin");
    ++T.spans;
    // the last span of a log has no next dump: it ends the day after (probe 42: day 180 -> 181, the season switch)
    const uint32_t today = pes::platform::load_ml_date(A);
    const uint32_t stop = B.empty() ? pes::ml::date_from_day_number(pes::ml::day_number(today) + 1) : pes::platform::load_ml_date(B);
    Run r = replay(A, sp, tab, false, stop);
    const Run fr = replay(A, sp, tab, true);
    {
      const auto [eq, want] = chained(A, sp, tab, stop);
      ++T.chain_n;
      T.chain_ok += eq == want;
      const auto [eq2, want2] = chained(A, sp, tab, stop, true);
      T.chain2_ok += eq2 == want2;
      if (eq != want)
        std::printf("  span %zu chained: %zu of %zu draws before the transfer area equal (logged site there %llx bound %u)\n", n, eq,
                    want, (unsigned long long)sp.d[eq].site, sp.d[eq].bound);
    }
    if (!B.empty()) {  // the driver's own stop rule against the next logged stop
      const auto w0 = pes::platform::load_ml_world(A);
      const int64_t pred = pes::ml::next_stop_day(w0, tab.competitions, pes::ml::day_number(today));
      ++T.stop_n;
      if (pred == pes::ml::day_number(stop)) ++T.stop_ok;
      else std::printf("  span %zu: next stop predicted %lld, logged %lld\n", n, (long long)pred, (long long)pes::ml::day_number(stop));
    }
    std::vector<Block> logk;
    for (const LogBlock& b : blocks_of(sp)) logk.push_back(b.kind);
    logk = collapse(logk);
    const bool order = kinds(r.rep) == logk, free_order = kinds(fr.rep) == logk;
    T.order_ok += order;
    T.free_order_ok += free_order;
    // The free run plays its own results: where its reg 82 table gives an Italy playoff (the game's had an 11 point gap)
    // the model files that bracket and the block list differs by a Filing block. That is not a driver error.
    T.free_italy += !free_order && fr.rep.italy_playoff_entrants > 0;
    if (!free_order) std::printf("  span %zu day %d FREE ORDER log [%s] free run [%s]\n", n, sp.day, names(logk).c_str(), names(kinds(fr.rep)).c_str());
    if (!order) std::printf("  span %zu day %d ORDER log [%s] driver [%s]\n", n, sp.day, names(logk).c_str(), names(kinds(r.rep)).c_str());
    int mok = 0, mn = 0, uok = 0, un = 0;
    for (const auto& [rec, ok] : r.match_ok) {
      bool user = false;
      for (const auto& m : r.world.matches) if (m.record == rec) {
        const auto* h = r.world.team_of(m.home); const auto* a = r.world.team_of(m.away);
        user = (h && h->user) || (a && a->user);
      }
      if (!ok) std::printf("  span %zu match record %u%s: %s\n", n, rec, user ? " (user club)" : "", r.match_diff[rec].c_str());
      (user ? un : mn) += 1;
      (user ? uok : mok) += ok;
    }
    T.m_cpu += mn; T.m_cpu_ok += mok; T.m_user += un; T.m_user_ok += uok;
    T.m_unlogged += int(r.matches_logged) - mn - un;
    // weekly: dump n, or n + 1 when that fits
    auto got = [&](const Run& x, Block k) {
      std::vector<uint32_t> v;
      for (const auto& b : x.rep.blocks) if (b.kind == k) v.insert(v.end(), b.bounds.begin(), b.bounds.end());
      return v;
    };
    std::string rep;
    char buf[160];
    std::snprintf(buf, sizeof buf, "matches cpu %d/%d user %d/%d (logged %zu)", mok, mn, uok, un, r.matches_logged);
    rep += buf;
    if (r.want.count(Block::Weekly)) {
      ++T.weekly;
      bool ok = got(r, Block::Weekly) == r.want[Block::Weekly];
      const char* w = "n";
      if (!ok && !B.empty()) {
        const Run r2 = replay(B, sp, tab, false, stop, &r);
        if (got(r2, Block::Weekly) == r.want[Block::Weekly]) { ok = true; w = "n+1"; ++T.weekly_alt; }
      }
      T.weekly_ok += ok;
      std::snprintf(buf, sizeof buf, "; weekly %zu draws %s (dump %s)", r.want[Block::Weekly].size(), ok ? "exact" : "DIFF", w);
      if (!ok) {
        const auto g = got(r, Block::Weekly);
        const auto& wl = r.want[Block::Weekly];
        size_t i = 0;
        while (i < g.size() && i < wl.size() && g[i] == wl[i]) ++i;
        std::printf("  weekly model %zu draws, first difference at %zu\n", g.size(), i);
      }
      rep += buf;
    }
    if (r.want.count(Block::DevSample)) {
      ++T.dev;
      const bool ok = got(r, Block::DevSample) == r.want[Block::DevSample];
      T.dev_ok += ok;
      std::snprintf(buf, sizeof buf, "; dev %zu %s", r.want[Block::DevSample].size(), ok ? "exact" : "DIFF");
      rep += buf;
      // S1b D2a: phase and bucket after the day against dump n+1, over the records whose pair (phase, bucket) moves in the model or
      // in the game (the daily sample's NextPhase(p, 0, 0) and bucket update, ml::phase_after_step)
      if (!B.empty()) {
        const auto w0 = pes::platform::load_ml_world(A), w1 = pes::platform::load_ml_world(B);
        for (size_t i = 0; i < w0.dev.size() && i < w1.dev.size() && i < r.world.dev.size(); ++i) {
          const auto& a = w0.dev[i]; const auto& g = w1.dev[i]; const auto& m = r.world.dev[i];
          const bool moved = a.phase != g.phase || a.bucket != g.bucket || a.phase != m.phase || a.bucket != m.bucket;
          if (!moved || w0.players[i].id30 != w1.players[i].id30) continue;
          if (a.user_club) { ++T.ph_user; continue; }  // the user team's pass FUN_141328ED0 (S1b D2b) is not ported
          ++T.ph_n;
          const bool e = m.phase == g.phase && m.bucket == g.bucket;
          T.ph_ok += e;
          if (!e && T.ph_shown++ < 6)
            std::printf("  span %zu record %zu%s: phase/bucket %d/%d -> game %d/%d, model %d/%d\n", n, i, a.user_club ? " (user club)" : "", a.phase, a.bucket, g.phase, g.bucket, m.phase, m.bucket);
        }
      }
    }
    if (r.want.count(Block::MonthPass)) {
      ++T.mor;
      const auto g = got(r, Block::MonthPass);
      const bool ok = g == r.want[Block::MonthPass];
      T.mor_ok += ok;
      std::snprintf(buf, sizeof buf, "; morale %zu logged/%zu model %s", r.want[Block::MonthPass].size(), g.size(), ok ? "exact" : "DIFF");
      rep += buf;
    }
    if (r.want.count(Block::Coaches)) {
      ++T.offers;
      const bool ok = got(r, Block::Coaches) == r.want[Block::Coaches];
      T.offers_ok += ok;
      std::snprintf(buf, sizeof buf, "; offers to the manager %zu draws %s", r.want[Block::Coaches].size(), ok ? "exact" : "DIFF");
      rep += buf;
    }
    if (r.want.count(Block::UserMatchRoll)) {  // the user-match pass: weather Below(100), the list shuffle's Next, Below(3)
      ++T.um;
      const auto g = got(r, Block::UserMatchRoll);
      const bool ok = g == r.want[Block::UserMatchRoll];
      T.um_ok += ok;
      std::snprintf(buf, sizeof buf, "; user-match pass %zu logged/%zu model %s", r.want[Block::UserMatchRoll].size(), g.size(), ok ? "exact" : "DIFF");
      rep += buf;
    }
    if (r.want.count(Block::Injury)) {
      ++T.inj;
      const auto g = got(r, Block::Injury);
      const bool ok = g == r.want[Block::Injury];
      T.inj_ok += ok;
      std::snprintf(buf, sizeof buf, "; injury %zu logged/%zu model %s", r.want[Block::Injury].size(), g.size(), ok ? "exact" : "DIFF");
      rep += buf;
    }
    if (r.want.count(Block::Condition)) {
      ++T.cond;
      const auto g = got(r, Block::Condition);
      const auto& wc = r.want[Block::Condition];
      const bool ok = g == wc;
      // a model that is a prefix of the log, up to 3 draws short: the known unmodelled tail of the pass
      const bool tail = !ok && g.size() < wc.size() && wc.size() - g.size() <= 3 && std::equal(g.begin(), g.end(), wc.begin());
      T.cond_ok += ok || tail;
      long eq = 0, all = 0;
      if (!B.empty()) {
        const auto F = pes::platform::load_ml_world(B);
        // players of the teams on the next date; boost raises the user club's levels after the pass, so skip them
        std::vector<char> seen(r.world.players.size(), 0);
        for (const auto& m : F.matches) {
          if (m.date != r.world.date) continue;
          for (uint32_t h : {m.home, m.away}) {
            const auto* t = r.world.team_of(h);
            if (t) for (uint32_t idx : t->roster) if (!seen[idx]) { seen[idx] = 1; ++all; eq += r.world.players[idx].cond == F.players[idx].cond; }
          }
        }
        T.lv_ok += eq; T.lv_all += all;
      }
      std::snprintf(buf, sizeof buf, "; condition %zu logged/%zu model %s, levels %ld/%ld", r.want[Block::Condition].size(), g.size(),
                    ok ? "exact" : tail ? "exact but a tail of draws" : "DIFF", eq, all);
      rep += buf;
    }
    if (r.want.count(Block::Boost)) {
      ++T.boost;
      const bool ok = got(r, Block::Boost) == r.want[Block::Boost];
      T.boost_ok += ok;
      std::snprintf(buf, sizeof buf, "; boost %zu %s (derby %d, N %d)", r.want[Block::Boost].size(), ok ? "exact" : "DIFF",
                    int(r.rep.boost_derby), r.rep.boost_raises);
      rep += buf;
    }
    std::printf("  span %zu day %d +%d: order %s; %s\n", n, sp.day, r.rep.days_passed, order ? "equal" : "DIFFERENT", rep.c_str());
  }
}

int main() {
  {  // Italy's playoff entrants (no game data): rows are {team, points, has_parent}
    auto rows = [](std::vector<int> pts, std::vector<bool> parent = {}) {
      std::vector<pes::ml::PlayoffRow> v;
      for (size_t i = 0; i < pts.size(); ++i) v.push_back({uint32_t(100 + i), pts[i], i < parent.size() && parent[i]});
      return v;
    };
    using V = std::vector<uint32_t>;
    CHECK(pes::ml::italy_playoff_entrants(rows({80, 75, 70, 59, 58, 50, 40})).empty());           // probe 40: 4th is 11 behind 3rd
    CHECK(pes::ml::italy_playoff_entrants(rows({80, 75, 70, 62, 50, 40})) == V({103, 102}));      // one club within 14, [e1, e0]
    CHECK(pes::ml::italy_playoff_entrants(rows({80, 75, 70, 65, 60, 50})) == V({104, 103, 102}));  // 3 entrants: [e2, e1, e0]
    CHECK(pes::ml::italy_playoff_entrants(rows({80, 75, 70, 65, 60, 58, 40})) == V({104, 103, 105, 102}));  // 4 entrants
    CHECK(pes::ml::italy_playoff_entrants(rows({90, 80, 70, 69, 68, 67, 66, 65})) == V({102, 105, 106, 104, 107, 103}));  // capped at 6
    CHECK(pes::ml::italy_playoff_entrants(rows({80, 75, 70, 62, 50}, {true, false, false, false, false})).empty());  // 3rd eligible is 62, 4th 50: gap
    // a club with a parent club does not count towards the two promoted and is not the top entrant
    CHECK(pes::ml::italy_playoff_entrants(rows({80, 78, 75, 70, 66, 40}, {true, false, false, false, false, false})) == V({104, 103}));
  }
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  auto tab = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  tab.competitions.derbies = pes::platform::read_derbies(data);
  CHECK(tab.complete());
  const std::string p38 = std::string(priv) + "/probe38/", p40 = std::string(priv) + "/probe40/";
  if (slurp(p38 + "edit38_2.bin").empty() || slurp(p40 + "edit40_1.bin").empty()) { std::printf("probe 38/40 dumps missing: skipped\n"); return 77; }
  // Probe 67: the two user-club quick sims (records 30 and 40, MatchSim_BuildSquads entry dumps). The CPU side searches with the
  // user-match flag (Lineup_IsTodaysUserMatch): its starters equal Team_AutoSelectLineup emulated with the match id, and both final
  // squads equal MatchSim_BuildSquads emulated from the logged generator state (private-reference/probe67/out/ms_N.txt).
  {
    struct Cap { int n; uint32_t rec; std::array<uint32_t, 4> s; std::array<int, 11> start; std::vector<uint32_t> cpu, user; };
    const Cap caps[] = {
        {1, 30, {0xdaf1e3d1, 0x21af9dfc, 0xf9d109c4, 0x4013002e}, {29, 0, 11, 18, 1, 31, 13, 14, 7, 8, 9},
         {494, 492, 504, 493, 501, 335, 415, 496, 462, 485, 1292}, {302, 303, 304, 875, 299, 300, 297, 296, 298, 295, 294}},
        {2, 40, {0x0c85f566, 0x827babee, 0x9e31a488, 0x72e11875}, {30, 1, 18, 17, 3, 27, 4, 10, 5, 6, 7},
         {11103, 163, 162, 171, 5283, 172, 158, 155, 13981, 3360, 279}, {302, 303, 304, 875, 299, 300, 297, 296, 298, 295, 294}}};
    for (const Cap& c : caps) {
      const auto raw = slurp(std::string(priv) + "/probe67/out/edit67_" + std::to_string(c.n) + ".bin");
      if (raw.empty()) { std::printf("probe 67 dump %d absent: skipped\n", c.n); continue; }
      const auto w = pes::platform::load_ml_world(raw);
      for (const auto& m : w.matches) {
        if (m.record != c.rec) continue;
        const auto *h = w.team_of(m.home), *a = w.team_of(m.away);
        auto sh = pes::ml::sim_team(w, *h), sa = pes::ml::sim_team(w, *a);
        sh.user_match = sh.cpu && a->user;
        sa.user_match = sa.cpu && h->user;
        pes::competition::Xorshift128 rng;
        rng.s = c.s;
        const auto out = pes::match::sim_cpu_match(sh, sa, m.rules, tab.development.rating, rng);
        const bool cpu_home = !h->user;
        auto recs = [&](const pes::ml::Team* t, const std::vector<int>& xi) {
          std::vector<uint32_t> r;
          for (int k : xi) r.push_back(t->roster[size_t(k)]);
          std::sort(r.begin(), r.end());
          return r;
        };
        auto sorted = [](std::vector<uint32_t> v) { std::sort(v.begin(), v.end()); return v; };
        CHECK((cpu_home ? out.start_home : out.start_away) == c.start);
        CHECK(recs(cpu_home ? h : a, cpu_home ? out.xi_home : out.xi_away) == sorted(c.cpu));
        CHECK(recs(cpu_home ? a : h, cpu_home ? out.xi_away : out.xi_home) == sorted(c.user));
        std::printf("probe 67 capture %d: CPU starters and both squads checked\n", c.n);
      }
    }
  }
  // The user-match pass list length (ml_day_internal.h user_match_pass_ids) against FUN_141551080 under emulation on every match record
  // (spec_user_match_draws.py output: record, regulation, home, Next count = length - 1); skipped when the oracle output is absent.
  for (const auto& [dump, tsv] : {std::pair{p38 + "edit38_1.bin", std::string(priv) + "/s1b/um/um38_1.tsv"},
                                  std::pair{p40 + "edit40_1.bin", std::string(priv) + "/s1b/um/um40_1.tsv"}}) {
    std::ifstream in(tsv);
    if (!in) { std::printf("%s absent: pass-list check skipped\n", tsv.c_str()); continue; }
    const auto w = pes::platform::load_ml_world(slurp(dump));
    std::map<uint32_t, const pes::ml::Match*> by_record;
    for (const auto& m : w.matches) by_record[m.record] = &m;
    size_t eq = 0, n = 0, missing = 0;
    uint32_t rec, home;
    int reg;
    std::string cnt;
    while (in >> rec >> reg >> std::hex >> home >> std::dec >> cnt) {
      const auto it = by_record.find(rec);
      if (it == by_record.end()) { ++missing; continue; }
      ++n;
      const int got = pes::ml::detail::user_match_pass_ids(w, *it->second) - 1;
      if (cnt == std::to_string(got)) ++eq;
      else if (n - eq <= 5) std::printf("  record %u reg %d home %x: oracle %s, port %d\n", rec, reg, home, cnt.c_str(), got);
    }
    std::printf("pass list (%s): %zu of %zu records equal (%zu without a dated match)\n", tsv.c_str(), eq, n, missing);
    CHECK(n > 0 && eq == n);
  }
  Totals a, b;
  do_probe("probe 38 (days 75, 76, 79)", p38, "run38.log", "38", {75, 76, 79}, 3, 22034, tab, a);
  std::vector<int> d40;
  for (int d = 149; d <= 180; ++d) d40.push_back(d);
  do_probe("probe 40 (days 149-180)", p40, "run40.log", "40", d40, 0, 0, tab, b);
  {  // ICC entrants and groups (event 0x32, probe 40 day 175 = span 14), generator resynchronised at the block start
    const auto spans = parse_log(p40 + "run40.log", 0, 0);
    const auto A = slurp(p40 + "edit40_14.bin"), B = slurp(p40 + "edit40_15.bin");
    if (spans.size() >= 14 && spans[13].day == 175 && !A.empty() && !B.empty()) {
      const Run r = replay(A, spans[13], tab, false, pes::platform::load_ml_date(B));
      const auto set = [&](int reg) {
        const auto it = r.world.reg_teams.find(reg);
        return it == r.world.reg_teams.end() ? std::set<uint32_t>{} : std::set<uint32_t>(it->second.begin(), it->second.end());
      };
      CHECK(set(105) == (std::set<uint32_t>{0x1B002B, 0x1C804A, 0x2FC063, 0x1AA8164}));
      CHECK(set(107) == (std::set<uint32_t>{0x19C00A, 0x1D0051, 0x1DC01B, 0x1FC1E7}));
      // B5 C7: ICC_SelectEntrants' picks on the dump before the day (static read 2026-12-03). The user club is not picked in
      // probe 40; the user cases are set up on copies (unverified against a capture: no capture has a qualifying user club).
      using pes::ml::detail::icc_picks;
      const pes::ml::World w0 = pes::platform::load_ml_world(A);
      const auto p0 = icc_picks(w0, tab.competitions);
      CHECK(p0.fixed == (std::vector<uint32_t>{0x19C00A, 0x1B002B, 0x1C804A, 0x1DC01B, 0x1FC1E7}));
      CHECK(p0.candidates.size() == 10 && p0.target == 8);
      // A club that is the champion of its own league (row +0x304 bits 30-31 = 01) and IccEligible goes first (a fixed
      // league's champion other than the reg 4 winner).
      int lg = -1;
      uint32_t champ = pes::competition::kInvalidTeamHandle;
      for (int r : {0x11, 0x13, 0x14, 0x12}) {
        const uint32_t h = pes::ml::league_champion(w0, r);
        const auto* rr = pes::ml::reg_of(w0, r);
        if (h == 0x19C00A || pes::ml::first_league_regulation(w0, h) != r || !rr || (rr->w304 & 0xC0000000u) != 0x40000000u ||
            !pes::ml::icc_eligible(w0, tab.competitions, h))
          continue;
        lg = r;
        champ = h;
        break;
      }
      CHECK(lg >= 0);
      pes::ml::World wu = w0;
      for (auto& tm : wu.teams) tm.user = tm.handle == champ;
      const auto pu = icc_picks(wu, tab.competitions);
      CHECK(!pu.fixed.empty() && pu.fixed[0] == champ && pu.fixed[1] == 0x19C00A &&
            std::count(pu.fixed.begin(), pu.fixed.end(), champ) == 1);
      // The same club without bits 01 is not picked by the user branch; it still comes in through the fixed leagues.
      for (auto& [id, rw] : wu.reg_words) if (id == lg) rw.w304 &= ~0xC0000000u;
      const auto pn = icc_picks(wu, tab.competitions);
      CHECK(!pn.fixed.empty() && pn.fixed[0] == 0x19C00A && std::count(pn.fixed.begin(), pn.fixed.end(), champ) == 1);
      // A candidate already picked (the user club as a candidate league's champion) stays in the shuffle input.
      for (uint32_t h : p0.candidates) {
        if (h == pes::competition::kInvalidTeamHandle || pes::ml::first_league_regulation(w0, h) < 0) continue;
        const auto* rr = pes::ml::reg_of(w0, pes::ml::first_league_regulation(w0, h));
        if (!rr || (rr->w304 & 0xC0000000u) != 0x40000000u || !pes::ml::icc_eligible(w0, tab.competitions, h)) continue;
        pes::ml::World wc = w0;
        for (auto& tm : wc.teams) tm.user = tm.handle == h;
        const auto pc = icc_picks(wc, tab.competitions);
        CHECK(!pc.fixed.empty() && pc.fixed[0] == h && pc.candidates == p0.candidates);
        std::printf("ICC picks: user-as-candidate case run with %X\n", h);
        break;
      }
      // The 12 fixtures (records 6011-6022): sides, dates, kick-off hour / minute and venue equal the next dump, and the
      // filing draws (Below(100), Below(list), Below(venues) per record) equal the log.
      auto icc = [](const pes::ml::World& w) {
        std::vector<std::tuple<uint32_t, uint32_t, uint32_t, uint32_t, int, int, int, int>> v;
        for (const auto& m : w.matches)
          if (m.reg == 105 || m.reg == 107) v.emplace_back(m.record, m.date, m.home, m.away, m.hour, m.minute, m.venue, m.round);
        std::sort(v.begin(), v.end());
        return v;
      };
      const auto got = icc(r.world), want = icc(pes::platform::load_ml_world(B));
      std::printf("ICC fixtures after span 14: %zu records, %s\n", got.size(), got == want ? "equal to the next dump" : "DIFFERENT");
      if (got != want)
        for (size_t i = 0; i < std::max(got.size(), want.size()); ++i) {
          for (int side = 0; side < 2; ++side) {
            const auto& g = side ? want : got;
            if (i < g.size())
              std::printf("  %s %u %08x %x %x %d:%02d venue %d round %d\n", side ? "game " : "model", std::get<0>(g[i]), std::get<1>(g[i]),
                          std::get<2>(g[i]), std::get<3>(g[i]), std::get<4>(g[i]), std::get<5>(g[i]), std::get<6>(g[i]), std::get<7>(g[i]));
          }
        }
      CHECK(got.size() == 12 && got == want);
      std::vector<uint32_t> model_filing;
      for (const auto& b : r.rep.blocks) if (b.kind == Block::Filing) model_filing.insert(model_filing.end(), b.bounds.begin(), b.bounds.end());
      CHECK(!model_filing.empty() && r.want.count(Block::Filing) && model_filing == r.want.at(Block::Filing));
      CHECK(model_filing.size() == 36);
    } else { std::printf("ICC span 14 (day 175) missing\n"); ++fails; }
  }
  auto line = [](const char* l, const Totals& t) {
    std::printf("%s: spans %d, block order equal %d (free run %d); CPU matches exact %d of %d, user-club matches %d of %d, "
                "logged matches not replayed %d; weekly %d of %d (dump n+1: %d), dev %d of %d, condition %d of %d "
                "(levels %ld of %ld), boost %d of %d, next stop %d of %d, injury roll %d of %d, morale pass %d of %d, chained day %d of %d, through the player-event roll %d of %d\n",
                l, t.spans, t.order_ok, t.free_order_ok, t.m_cpu_ok, t.m_cpu, t.m_user_ok, t.m_user, t.m_unlogged,
                t.weekly_ok, t.weekly, t.weekly_alt, t.dev_ok, t.dev, t.cond_ok, t.cond, t.lv_ok, t.lv_all, t.boost_ok, t.boost,
                t.stop_ok, t.stop_n, t.inj_ok, t.inj, t.mor_ok, t.mor, t.chain_ok, t.chain_n, t.chain2_ok, t.chain_n);
  };
  line("probe 38", a);
  line("probe 40", b);
  std::printf("user-match pass: probe 38 %d of %d, probe 40 %d of %d spans exact\n", a.um_ok, a.um, b.um_ok, b.um);
  std::printf("dev phase/bucket vs dump n+1 (records that move, CPU clubs): probe 38 %d of %d, probe 40 %d of %d (user club not compared: %d, %d)\n",
              a.ph_ok, a.ph_n, b.ph_ok, b.ph_n, a.ph_user, b.ph_user);
  CHECK(a.ph_ok == a.ph_n && b.ph_ok == b.ph_n && b.ph_n > 0);
  CHECK(a.um_ok == a.um && b.um_ok == b.um && a.um + b.um > 0);
  CHECK(a.spans == 3 && b.spans == 19);
  CHECK(a.order_ok == a.spans && b.order_ok == b.spans);
  CHECK(a.offers_ok == a.offers && b.offers_ok == b.offers && b.offers == 2);  // 13 and 28 June 2021
  {  // Promotion playoffs 83 and 84: created on day 161 (span 6), finals filled on day 168 (span 10).
    const auto spans = parse_log(p40 + "run40.log", 0, 0);
    auto playoff = [](const pes::ml::World& w, int r1 = 83, int r2 = 84) {
      std::vector<std::tuple<uint32_t, uint32_t, uint32_t, uint32_t, int>> v;
      for (const auto& m : w.matches)
        if (m.reg == r1 || m.reg == r2) v.emplace_back(m.record, m.date, m.home, m.away, m.reg);
      std::sort(v.begin(), v.end());
      return v;
    };
    for (size_t n : {6u, 10u}) {
      const auto A = slurp(p40 + "edit40_" + std::to_string(n) + ".bin"), B = slurp(p40 + "edit40_" + std::to_string(n + 1) + ".bin");
      if (spans.size() < n || A.empty() || B.empty()) { std::printf("playoff span %zu missing\n", n); ++fails; continue; }
      const Run r = replay(A, spans[n - 1], tab, false, pes::platform::load_ml_date(B));
      const auto got = playoff(r.world), want = playoff(pes::platform::load_ml_world(B));
      std::printf("playoffs after span %zu: %zu records, %s\n", n, got.size(), got == want ? "equal to the next dump" : "DIFFERENT");
      CHECK(got.size() == 11 && got == want);
    }
    {  // European play-offs 151 and 159: created on day 149 (span 1) when the Champions League final is played.
      const auto A = slurp(p40 + "edit40_1.bin"), B = slurp(p40 + "edit40_2.bin");
      if (spans.empty() || A.empty() || B.empty()) { std::printf("euro playoff span missing\n"); ++fails; }
      else {
        const Run r = replay(A, spans[0], tab, false, pes::platform::load_ml_date(B));
        const auto got = playoff(r.world, 151, 159), want = playoff(pes::platform::load_ml_world(B), 151, 159);
        std::printf("european playoffs after span 1: %zu records, %s\n", got.size(), got == want ? "equal to the next dump" : "DIFFERENT");
        if (got != want) {
          for (const auto& g : got) std::printf("  model %u %08x %x %x reg %d\n", std::get<0>(g), std::get<1>(g), std::get<2>(g), std::get<3>(g), std::get<4>(g));
          for (const auto& g : want) std::printf("  game  %u %08x %x %x reg %d\n", std::get<0>(g), std::get<1>(g), std::get<2>(g), std::get<3>(g), std::get<4>(g));
        }
        CHECK(got.size() == 3 && got == want && r.rep.euro_playoffs_created == 2);
        CHECK(r.rep.italy_playoff_entrants == 0);  // reg 82's table has an 11 point gap after 3rd: no playoff, no reg 85
        CHECK(playoff(r.world, 85, 85).empty());
      }
    }
  }
  {  // Next season's European lists (B5 C8): stored on day 174, reg 83's final (span 13, dump 13 -> 14); reg 2 drawn from the logged state.
    const auto spans = parse_log(p40 + "run40.log", 0, 0);
    const auto A = slurp(p40 + "edit40_13.bin"), B = slurp(p40 + "edit40_14.bin");
    if (spans.size() < 13 || A.empty() || B.empty()) { std::printf("span 13 missing\n"); ++fails; }
    else {
      const Run r = replay(A, spans[12], tab, false, pes::platform::load_ml_date(B));
      const auto game = pes::platform::load_ml_world(B).next_entrants;
      // Floors: places that differ. The old misses (FINDINGS 2026-11-18 probe 47: 5191 / 1195 swapped between regs 2 and 5, reg
      // 115's tie order; 2067 for 1208) are gone since the standings port (C16: split carry from the competition slots); all equal.
      for (const auto& [reg, floor] : {std::pair{3, 0}, std::pair{2, 0}, std::pair{5, 0}}) {
        const auto g = game.find(reg), m = r.world.next_entrants.find(reg);
        size_t diff = 0;
        if (g != game.end() && m != r.world.next_entrants.end() && g->second.size() == m->second.size())
          for (size_t i = 0; i < g->second.size(); ++i) diff += g->second[i] != m->second[i];
        else diff = SIZE_MAX;
        const bool eq = diff <= size_t(floor);
        std::printf("stored next list reg %d after span 13: game %zu model %zu, %zu places differ (floor %d)\n", reg, g == game.end() ? 0 : g->second.size(),
                    m == r.world.next_entrants.end() ? 0 : m->second.size(), diff, floor);
        if (diff && g != game.end() && m != r.world.next_entrants.end()) {
          std::printf("  game ");
          for (uint32_t h : g->second) std::printf(" %u", h >> 14);
          std::printf("\n  model");
          for (uint32_t h : m->second) std::printf(" %u", h >> 14);
          std::printf("\n");
        }
        CHECK(eq);
      }
    }
  }
  CHECK(a.stop_ok == a.stop_n && b.stop_ok == b.stop_n);
  // Regression floors (2026-11-07): every condition level, the fatigue-injury rolls except the two spans that start
  // right after a user match, and the user-club sims fixed by the stored-XI scorer lists.
  CHECK(a.lv_ok == a.lv_all && b.lv_ok == b.lv_all);
  CHECK(a.cond_ok == a.cond && b.cond_ok == b.cond);
  CHECK(a.inj_ok + b.inj_ok >= 12);
  CHECK(a.mor_ok == a.mor && b.mor_ok == b.mor);
  CHECK(a.weekly_ok == a.weekly && b.weekly_alt == 0);
  CHECK(a.chain_ok + b.chain_ok >= 15);  // 15 since the promotion playoffs (2026-11-08)
  CHECK(b.free_order_ok + b.free_italy == b.spans);  // 18 + 1: span 2's free run has its own Italy playoff (2026-11-09)
  CHECK(a.m_user_ok + b.m_user_ok >= 3);
  CHECK(a.m_cpu_ok == a.m_cpu && b.m_cpu_ok + 1 >= b.m_cpu);
  CHECK(b.weekly_ok == b.weekly && b.weekly == 7 && a.weekly == 1);
  CHECK(a.dev_ok == a.dev && b.dev_ok == b.dev);
  // Monthly finance settlement: the transfer budget after the step that reaches the 1st of the month (prize money
  // goes to the wage budget, so the wage budget is compared only where no match income fell in the span).
  {
    // tol: probe 40's span holds the user's CL final, after which the +0x13C income factor of the squad moved (sum
    // 12173 -> 12175); the driver skips user matches and does not move it.
    struct P { const char* a; const char* b; bool wage; int tol; };
    int ok = 0, n = 0;
    for (const P& pr : {P{"probe40/edit40_1.bin", "probe40/edit40_2.bin", false, 2}, P{"probe42/edit42_32.bin", "probe42/edit42_39.bin", false, 0},
                        P{"probe43/edit43_30.bin", "probe43/edit43_31.bin", true, 0}}) {
      const auto A = slurp(std::string(priv) + "/" + pr.a), B = slurp(std::string(priv) + "/" + pr.b);
      if (A.empty() || B.empty()) continue;
      auto w = pes::platform::load_ml_world(A);
      const auto F = pes::platform::load_ml_world(B);
      pes::competition::Xorshift128 rng;
      rng.s = {123456789u, 362436069u, 521288629u, 88675123u};
      pes::ml::MlOptions opt;
      for (int k = 0; k < 20 && pes::ml::day_number(w.date) < pes::ml::day_number(F.date); ++k) pes::ml::run_day(w, tab, rng, nullptr, opt);
      const bool good = std::abs(w.finance.transfer - F.finance.transfer) <= pr.tol && w.finance.transfer == w.finance.transfer_snapshot &&
                        (!pr.wage || w.finance.wage == F.finance.wage);
      std::printf("finance %s -> %s: transfer %d (game %d), wage %d (game %d)%s\n", pr.a, pr.b, w.finance.transfer, F.finance.transfer,
                  w.finance.wage, F.finance.wage, good ? "" : " DIFFERENT");
      ++n; ok += good;
    }
    CHECK(n == 3 && ok == n);
  }
  // Contract expiry on 1 September (probe 43 31 Aug -> 1 Sep): the players the step releases are the ones the game
  // released (club players whose contract ended in August 2021).
  {
    const auto A = slurp(std::string(priv) + "/probe43/edit43_30.bin"), B = slurp(std::string(priv) + "/probe43/edit43_31.bin");
    if (!A.empty() && !B.empty()) {
      auto w = pes::platform::load_ml_world(A);
      const auto F = pes::platform::load_ml_world(B);
      auto clubbed = [](const pes::ml::World& v) {
        std::set<uint32_t> s;
        for (const auto& tm : v.teams) if (tm.kind != 0 && !tm.non_club) for (uint32_t i : tm.roster) s.insert(i);
        return s;
      };
      const auto before = clubbed(w), game_after = clubbed(F);
      pes::competition::Xorshift128 rng;
      rng.s = {123456789u, 362436069u, 521288629u, 88675123u};
      pes::ml::DayReport rep;
      pes::ml::MlOptions opt;
      while (pes::ml::day_number(w.date) < pes::ml::day_number(F.date)) pes::ml::run_day(w, tab, rng, &rep, opt);
      const auto model_after = clubbed(w);
      std::set<uint32_t> gone_model, gone_game;
      for (uint32_t i : before) { if (!model_after.count(i)) gone_model.insert(i); if (!game_after.count(i)) gone_game.insert(i); }
      std::printf("contract expiry 1 Sep: model releases %zu, game %zu, %s\n", gone_model.size(), gone_game.size(),
                  gone_model == gone_game ? "same players" : "DIFFERENT");
      CHECK(gone_model == gone_game && gone_model.size() >= 100);
    }
    const auto S = slurp(std::string(priv) + "/probe42/edit42_6.bin");
    if (!S.empty()) {
      auto w = pes::platform::load_ml_world(S);
      pes::competition::Xorshift128 rng;
      rng.s = {123456789u, 362436069u, 521288629u, 88675123u};
      const auto sw = pes::ml::run_season_switch(w, tab, rng);
      std::printf("season switch renewals: %zu (game: about 2,900 CPU club contracts extended, 129 of them expiring ones)\n", sw.renewed);
      CHECK(sw.renewed > 2000 && sw.renewed < 4000);
    }
  }
  // Probe 44 (season 2, days 213-226, one dump per day): CPU club stamina after each day, the user's opponent's
  // pre-match setting and post-match reset included. Draws are not logged in probe 44, so the generator is arbitrary.
  {
    const std::string p44 = std::string(priv) + "/probe44/";
    long eq = 0, all = 0, u_eq = 0, u_all = 0;
    int days = 0;
    for (int n = 1; n < 14; ++n) {
      const auto A = slurp(p44 + "edit44_" + std::to_string(n) + ".bin"), B = slurp(p44 + "edit44_" + std::to_string(n + 1) + ".bin");
      if (A.empty() || B.empty()) continue;
      auto w = pes::platform::load_ml_world(A);
      const auto F = pes::platform::load_ml_world(B);
      pes::competition::Xorshift128 rng;
      rng.s = {123456789u, 362436069u, 521288629u, 88675123u};
      pes::ml::MlOptions opt;
      opt.stop_date = pes::platform::load_ml_date(B);
      pes::ml::run_day(w, tab, rng, nullptr, opt);
      ++days;
      long deq = 0, dall = 0;
      for (const auto& tm : w.teams)
        if (tm.user || (!tm.non_club && tm.kind != 0))
          for (uint32_t idx : tm.roster) {
            const bool ok = w.players[idx].stamina == F.players[idx].stamina;
            ++dall; deq += ok;
            if (tm.user) { ++u_all; u_eq += ok; }
          }
      if (deq != dall) std::printf("  probe 44 dump %d: club stamina %ld of %ld\n", n, deq, dall);
      eq += deq; all += dall;
    }
    // The user club's four skipped matches: post-match loss on the stored XI, then the day's recovery (B1 check 3).
    std::printf("probe 44: %d days, club stamina %ld of %ld (user club %ld of %ld)\n", days, eq, all, u_eq, u_all);
    if (days) CHECK(eq == all && u_all == 468);
  }
  // Stamina of every player after each probe 38 / 40 step against the next dump (ML_UserClub_DailyUpdate: the duty window
  // from EditData +0x1789474, then the recovery of every player below 100), by group: players of national teams, of the
  // user club, of CPU clubs. The generator is arbitrary (the fatigue roll injures, it does not move stamina).
  {
    long n_eq = 0, n_all = 0, u_eq = 0, u_all = 0, c_eq = 0, c_all = 0, from_eq = 0, from_all = 0, sides_eq = 0, sides_all = 0;
    for (const auto& [dir, pfx, last] : {std::tuple{std::string(priv) + "/probe38/", std::string("edit38_"), 5},
                                         std::tuple{p40, std::string("edit40_"), 19}})
      for (int n = 1; n < last; ++n) {
        const auto A = slurp(dir + pfx + std::to_string(n) + ".bin"), B = slurp(dir + pfx + std::to_string(n + 1) + ".bin");
        if (A.empty() || B.empty()) continue;
        auto w = pes::platform::load_ml_world(A);
        const auto F = pes::platform::load_ml_world(B);
        pes::competition::Xorshift128 rng;
        rng.s = {123456789u, 362436069u, 521288629u, 88675123u};
        pes::ml::MlOptions opt;
        opt.stop_date = pes::platform::load_ml_date(B);
        pes::ml::run_day(w, tab, rng, nullptr, opt);
        ++from_all; from_eq += w.duty_from == F.duty_from;
        long d_eq = 0, d_all = 0;
        for (const auto& tm : w.teams) {
          long& e = tm.national ? n_eq : tm.user ? u_eq : c_eq;
          long& a = tm.national ? n_all : tm.user ? u_all : c_all;
          if (tm.handle >> 14 == pes::ml::kOldBoys || tm.handle >> 14 == pes::ml::kWorldSelection) {  // their squads come and go on days of the calendar
            const bool same = tm.roster.size() == F.team_of(tm.handle)->roster.size();
            ++sides_all, sides_eq += same;
            if (!same) std::printf("  %s%d: side %u has %zu players, game %zu\n", pfx.c_str(), n, tm.handle >> 14, tm.roster.size(), F.team_of(tm.handle)->roster.size());
          }
          if (!tm.national && !tm.user && (tm.non_club || tm.kind == 0)) continue;
          for (uint32_t idx : tm.roster) {
            ++a; ++d_all; const bool ok = w.players[idx].stamina == F.players[idx].stamina; e += ok; d_eq += ok;
            if (!ok && std::getenv("STAMINA_DUMP"))
              std::printf("    %s%d team %x%s%s player %u: model %d game %d (start %d, f27 %d)\n", pfx.c_str(), n, tm.handle,
                          tm.national ? " national" : "", tm.user ? " user" : "", idx, w.players[idx].stamina,
                          F.players[idx].stamina, pes::platform::load_ml_world(A).players[idx].stamina, w.dev[idx].f[0x27]);
          }
        }
        if (d_eq != d_all) std::printf("  %s%d: stamina %ld of %ld\n", pfx.c_str(), n, d_eq, d_all);
      }
    std::printf("stamina after each probe 38/40 step: national %ld of %ld, user club %ld of %ld, CPU clubs %ld of %ld; +0x1789474 %ld of %ld\n",
                n_eq, n_all, u_eq, u_all, c_eq, c_all, from_eq, from_all);
    // 2026-12-02: the user club is exact since the skipped user match's XI holds all eleven stored starters (it held only
    // slot 0 before). The remaining misses are the user-match opponent of edit38_3 (the opponent-stamina rule) and the same
    // players in their national rosters. Floors, and the stored date predicted on every step.
    CHECK(from_all == 22 && from_eq == from_all);
    // 27 December 2026: 23 fewer players are compared, those of the side that leaves the table on 29 June, as in the next dump; the misses stay eight.
    std::printf("squads of the two exhibition sides: %ld of %ld as in the next dump\n", sides_eq, sides_all);
    CHECK(sides_all == 44 && sides_eq == sides_all);
    CHECK(n_eq >= 51608 && c_all - c_eq <= 8 && c_all >= 353011 && u_eq == u_all);
  }
  // Season switch and a preseason day (approximate systems): smoke only, from the last probe 40 dump.
  {
    auto w = pes::platform::load_ml_world(slurp(p40 + "edit40_19.bin"));
    pes::competition::Xorshift128 rng;
    rng.s = {123456789u, 362436069u, 521288629u, 88675123u};
    const size_t before = w.players.size();
    const auto sw = pes::ml::run_season_switch(w, tab, rng);
    const size_t pre = pes::ml::run_preseason_day(w, tab.development, 181, rng);
    std::printf("season switch: developed %zu, retired %zu, deals %zu (players %zu -> %zu); preseason day 181: %zu deals\n",
                sw.developed, sw.retired, sw.deals, before, w.players.size(), pre);
    CHECK(sw.developed > 10000 && sw.retired > 100 && sw.regens_placed > 100 && sw.loans_returned > 100 && sw.deals > 10 && pre > 0);
  }
  std::printf(fails ? "FAILED\n" : "ml_day_replay ok\n");
  return fails ? 1 : 0;
}
