// S1d package D: the scorer tables, the award tables and the eleven of the month against probe 77's 8 runtime dumps (EditData with the runtime
// block of the same stop), from World data alone. Runtime block layout: standings_probe77_test.cpp; in an object: goals table +0xAD8, assists
// table +0xE04 (40 rows of 20 bytes {u64 ref, team, rank, u16 value}, count +0x320), award table +0x1130 (92 entries {kind, u64 ref, team, u16
// year, u16 value} from +4, kind 14 = free). A competition has an object per season; the newest one is compared.
// Skips (77) without PES_DATA / PES_PRIVATE.
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>

#include "ml/awards.h"
#include "ml/date.h"
#include "ml/regulation_queries.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

namespace {
std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}
template <class T> T rd(const std::vector<uint8_t>& b, size_t o) { T v; std::memcpy(&v, &b[o], sizeof v); return v; }

std::vector<pes::ml::World::Award> game_awards(const std::vector<uint8_t>& b, size_t o) {
  std::vector<pes::ml::World::Award> out;
  for (size_t e = o + 4; e < o + 4 + 92 * 20; e += 20)
    if (const int kind = rd<int32_t>(b, e); kind != 14) out.push_back({kind, rd<uint32_t>(b, e + 4), rd<uint32_t>(b, e + 12), rd<uint16_t>(b, e + 16), rd<uint16_t>(b, e + 18)});
  return out;
}
}  // namespace

int main(int argc, char**) {
  const bool verbose = argc > 1;
  const char *data = std::getenv("PES_DATA"), *priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE not set: skipped\n"); return 77; }
  const auto t = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  int tables = 0, exact = 0, rows = 0, rows_ok = 0, shared = 0, ordered = 0, awards = 0, awards_ok = 0, same_sets = 0, entries = 0, entries_ok = 0, gate_ok = 0, gates = 0, months = 0, months_ok = 0, gone = 0;
  for (int n = 1; n <= 8; ++n) {
    const std::string dir = std::string(priv) + "/probe77/cap/";
    const auto e = slurp(dir + "edit77_" + std::to_string(n) + ".bin");
    const auto b = slurp(dir + "rt77_" + std::to_string(n) + ".bin");
    if (e.empty() || b.empty()) { std::printf("FAIL: probe 77 dump %d missing\n", n); return 1; }
    pes::ml::World w = pes::platform::load_ml_world(e);
    for (int r = 0; r < 100; ++r) {
      const size_t base = size_t(r) * 0xB4;
      int cur = -1;
      uint16_t best = 0;
      for (int j = 0; j < 2; ++j)
        if (const uint16_t tag = rd<uint16_t>(b, base + 8 + size_t(j) * 0x58); tag != 0xFFFF && (cur < 0 || tag > best)) { cur = j; best = tag; }
      for (size_t k = 0; cur >= 0 && k < 20; ++k) {
        const uint32_t idx = rd<uint32_t>(b, base + 12 + size_t(cur) * 0x58 + 4 * k);
        if (idx >= 600) break;
        const size_t o = 18000 + size_t(idx) * 0x187C;
        const int reg = rd<uint16_t>(b, o);
        if (!pes::ml::reg_of(w, reg)) continue;
        const bool finished = rd<uint32_t>(b, o + 0x314) != 0;
        if (finished && !pes::ml::regulation_complete(w, reg)) { ++gone; continue; }  // the capture holds the next edition's matches, or none
        for (const bool assists : {false, true}) {
          const size_t T = o + (assists ? 0xE04 : 0xAD8);
          const uint32_t count = rd<uint32_t>(b, T + 0x320);
          const auto port = pes::ml::scorer_table(w, reg, assists);
          int same = 0;
          for (size_t i = 0; i < std::min<size_t>(count, port.size()); ++i) {
            const size_t q = T + 20 * i;
            const bool ok = rd<uint32_t>(b, q) == port[i].player && rd<uint32_t>(b, q + 8) == port[i].team && rd<int32_t>(b, q + 12) == port[i].rank && rd<uint16_t>(b, q + 16) == port[i].value;
            same += ok;
            if (!ok && verbose) std::printf("  %d reg %d %s row %zu game %u %x r%d v%d port %u %x r%d v%d\n", n, reg, assists ? "A" : "B", i, rd<uint32_t>(b, q), rd<uint32_t>(b, q + 8), rd<int32_t>(b, q + 12), rd<uint16_t>(b, q + 16), port[i].player, port[i].team, port[i].rank, port[i].value);
          }
          if (count == 0 && port.empty()) continue;
          // The players both tables hold, in the order of each: a player who has changed teams since the game's last rebuild only shifts the rest.
          std::vector<std::array<uint32_t, 2>> ours, theirs;
          for (const auto& p : port)
            for (size_t i = 0; i < count; ++i) if (rd<uint32_t>(b, T + 20 * i) == p.player) { ours.push_back({p.player, uint32_t(p.value)}); break; }
          for (size_t i = 0; i < count; ++i)
            for (const auto& p : port) if (rd<uint32_t>(b, T + 20 * i) == p.player) { theirs.push_back({p.player, rd<uint16_t>(b, T + 20 * i + 16)}); break; }
          shared += int(theirs.size()); ordered += ours == theirs;
          if (verbose && ours != theirs) std::printf("%d reg %d %s order: %zu shared\n", n, reg, assists ? "A" : "B", ours.size());
          ++tables; exact += size_t(same) == port.size() && port.size() == count; rows += int(count); rows_ok += same;
          if (verbose && (port.size() != count || uint32_t(same) != count)) std::printf("%d reg %d type %d %s game %u port %zu same %d\n", n, reg, pes::ml::reg_of(w, reg)->type, assists ? "A" : "B", count, port.size(), same);
        }
        const auto game = game_awards(b, o + 0x1130);
        const uint32_t today = w.date;  // the awards are made on the day of the last match
        bool any = false;
        for (const auto& m : w.matches) if (m.reg == reg && (!any || pes::ml::date_before(w.date, m.date))) { w.date = m.date; any = true; }
        const auto port = pes::ml::season_awards(w, t.competitions, reg);
        w.date = today;
        if (finished) { ++gates; gate_ok += game.empty() == port.empty(); if (verbose && game.empty() != port.empty()) std::printf("%d reg %d awards game %zu port %zu\n", n, reg, game.size(), port.size()); }
        if (game.empty()) continue;
        int same = 0;
        for (size_t i = 0; i < std::min(game.size(), port.size()); ++i) {
          same += game[i] == port[i];
          if (verbose && !(game[i] == port[i])) std::printf("  %d reg %d entry %zu game k%d %u %x %d %d port k%d %u %x %d %d\n", n, reg, i, game[i].kind, game[i].player, game[i].team, game[i].year, game[i].value, port[i].kind, port[i].player, port[i].team, port[i].year, port[i].value);
        }
        ++awards; awards_ok += game == port; entries += int(game.size()); entries_ok += same;
        same_sets += game.size() == port.size() && std::is_permutation(game.begin(), game.end(), port.begin());
        if (verbose && !(game == port)) std::printf("%d reg %d awards game %zu port %zu same %d\n", n, reg, game.size(), port.size(), same);
      }
    }
    if (w.monthly_eleven.reg >= 0) {
      w.date = w.monthly_eleven.date;
      const auto port = pes::ml::month_eleven(w, t, w.monthly_eleven.reg);
      ++months; months_ok += port == w.monthly_eleven.entries;
      if (verbose && port != w.monthly_eleven.entries)
        for (size_t i = 0; i < std::max(port.size(), w.monthly_eleven.entries.size()); ++i) {
          const auto g = i < w.monthly_eleven.entries.size() ? w.monthly_eleven.entries[i] : pes::ml::World::Award{-1}, q = i < port.size() ? port[i] : pes::ml::World::Award{-1};
          std::printf("  month %d: game k%d %u %d  port k%d %u %d%s\n", n, g.kind, g.player, g.value, q.kind, q.player, q.value, g == q ? "" : "  <-");
        }
    }
  }
  std::printf("scorer tables: %d of %d exact, %d of %d rows (%d of the rows hold a player of both tables; %d tables have these in the same order with the same values); awards given or not: %d of %d; award tables: %d of %d exact, %d with the same entries in any order, %d of %d entries in place; elevens of the month: %d of %d; %d finished editions without matches\n",
              exact, tables, rows_ok, rows, shared, ordered, gate_ok, gates, awards_ok, awards, same_sets, entries_ok, entries, months_ok, months, gone);
  // The tables and awards of a finished competition stay as they were on its last day, the World has today's squads. So a scorer who has left the
  // competition's clubs is missing and the rows below him move up; the four tables whose shared players stand in another order have other
  // standings since (reg 115's aggregate table in dump 4, reg 29 after the July build). In nine award tables two players with the same average
  // stand the other way round, because the sort had other players in its input. The eleven of the month in dumps 7 and 8 is of May, whose
  // matches the July build removed; in dump 1 again two pairs of equal averages. On the state of these same dumps the original builders give the
  // port's tables in all cases (src/tools/oracle/spec_awards.py: 0 different).
  const bool ok = exact == 1035 && tables == 1197 && rows_ok == 29293 && rows == 32934 && shared == 32347 && ordered == 1193 && gate_ok == gates && gates == 773 &&
                  awards_ok == 84 && same_sets == awards && awards == 93 && entries_ok == 1411 && entries == 1441 && months_ok == 5 && months == 8 && gone == 48;
  std::printf("%s\n", ok ? "awards_probe77 ok" : "FAIL: other counts than expected");
  return ok ? 0 : 1;
}
