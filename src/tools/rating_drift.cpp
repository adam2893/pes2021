// Rating-drift metrics of the game's own EditData dumps (Track C). Aggregates only: nothing printed names a player or a club. The same
// library (src/game/ml/rating_metrics.cpp) measures the model in tests/game/ml_audit_test.cpp, so game and model are compared like for like.
// Paths are relative to PES_PRIVATE. One record index is one player (+0x30 is the same dword in every dump of probes 38 to 51: checked), a
// record the switch resets to age 16 is a new player.
//   rating_drift pop:label:dump                        population, age bands, 22-28, starters
//   rating_drift switch:label:pre:post                 30 June -> 1 July: retirees, regens, development by age at start
//   rating_drift span:label:a:b                       development of the club players of a between two dumps, by age in a (resets excluded)
//   rating_drift flag:label:dump                       who carries the retirement flag (+0x13C bit 26) by age: share and rating, club summer contracts and free players
//   rating_drift growth:label:a:b                     records whose growth word (EditData +0x1676324 + 4 * index) differs between two dumps, by field (resets excluded)
//   rating_drift pot:label:dump                        mean potential (growth word bits 17..23) and rating of the club players by age
//   rating_drift year:label:pre1:post1:pre2:post2      regens of switch 1 one year later (post1 -> pre2); development over the year (post1 -> post2)
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>

#include "ml/rating_metrics.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

using namespace pes::ml;
namespace rm = pes::ml::rating_metrics;

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), {});
}
static std::vector<std::string> split(const std::string& s, char c) {
  std::vector<std::string> v;
  size_t a = 0;
  for (size_t i = 0; i <= s.size(); ++i)
    if (i == s.size() || s[i] == c) { v.push_back(s.substr(a, i - a)); a = i + 1; }
  return v;
}
// Clubs that appear in a match record: the audit's "competing clubs".
static std::set<uint32_t> competing(const World& w) {
  std::set<uint32_t> s;
  for (const Match& m : w.matches)
    for (uint32_t h : {m.home, m.away})
      if (const Team* tm = w.team_of(h)) if (is_club_team(*tm)) s.insert(h);
  return s;
}

int main(int argc, char** argv) {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  auto tab = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  if (!tab.development.rating.complete()) { std::printf("rating tables incomplete\n"); return 1; }
  auto load = [&](const std::string& rel) {
    const auto raw = slurp(std::string(priv) + "/" + rel);
    if (raw.empty()) { std::fprintf(stderr, "missing %s\n", rel.c_str()); std::exit(1); }
    return pes::platform::load_ml_world(raw);
  };
  std::printf("window\tmetric\tvalue\n");
  for (int a = 1; a < argc; ++a) {
    const auto p = split(argv[a], ':');
    if (p.size() < 3) continue;
    const std::string& label = p[1];
    if (p[0] == "pop") {
      const World w = load(p[2]);
      const auto act = competing(w);
      rm::print(label, rm::population(w, tab.development, &act));
    } else if (p[0] == "switch" && p.size() == 4) {
      const World b = load(p[2]), c = load(p[3]);
      rm::print(label, rm::switch_flow(b, c, tab.development));
    } else if (p[0] == "flag" && p.size() == 3) {
      const World w = load(p[2]);
      struct Cell { size_t n = 0, f = 0; double rf = 0, ru = 0; } cell[2][46];  // [0 club month 8, 1 free][age]
      std::vector<uint8_t> club(w.players.size(), 0);
      for (const Team& tm : w.teams) if (is_club_team(tm)) for (uint32_t i : tm.roster) club[i] = 1;
      for (uint32_t i = 0; i < w.players.size(); ++i) {
        if (!w.dev[i].present) continue;
        const Player& pl = w.players[i];
        if (club[i] && pl.contract_month != 8) continue;
        if (!club[i] && in_youth_pool(pl)) continue;  // youth pool
        Cell& c = cell[club[i] ? 0 : 1][std::min(std::max(pl.age, 0), 45)];
        const bool fl = ends_career(pl);
        const double r = rm::rating(w, i, tab.development);
        ++c.n; c.f += fl; (fl ? c.rf : c.ru) += r;
      }
      {  // flag share by age band and rating band, club summer contracts and free players pooled
        static const char* ab[] = {"27_29", "30_32", "33_35", "36p"};
        static const char* rb[] = {"le64", "65_66", "67_68", "69_70", "71_72", "73_74", "75p"};
        size_t bn[4][7] = {}, bf[4][7] = {};
        for (uint32_t i = 0; i < w.players.size(); ++i) {
          if (!w.dev[i].present) continue;
          const Player& pl = w.players[i];
          if ((club[i] && pl.contract_month != 8) || (!club[i] && in_youth_pool(pl)) || pl.age < 27) continue;
          const int r = rm::rating(w, i, tab.development), a = pl.age <= 29 ? 0 : pl.age <= 32 ? 1 : pl.age <= 35 ? 2 : 3, b = r <= 64 ? 0 : r >= 75 ? 6 : (r - 63) / 2;
          ++bn[a][b]; bf[a][b] += ends_career(pl);
        }
        for (int a = 0; a < 4; ++a)
          for (int b = 0; b < 7; ++b) std::printf("%s\tbin.%s.%s.n\t%zu\n%s\tbin.%s.%s.flagged\t%zu\n", label.c_str(), ab[a], rb[b], bn[a][b], label.c_str(), ab[a], rb[b], bf[a][b]);
      }
      for (int g = 0; g < 2; ++g)
        for (int a = 26; a <= 45; ++a) {
          const Cell& c = cell[g][a];
          if (!c.n) continue;
          const std::string k = std::string(g ? "free" : "club") + ".a" + std::to_string(a);
          std::printf("%s\t%s.n\t%zu\n%s\t%s.flagged\t%zu\n%s\t%s.rating_flagged\t%g\n%s\t%s.rating_unflagged\t%g\n", label.c_str(), k.c_str(), c.n, label.c_str(), k.c_str(), c.f,
                      label.c_str(), k.c_str(), c.f ? c.rf / double(c.f) : 0.0, label.c_str(), k.c_str(), c.n > c.f ? c.ru / double(c.n - c.f) : 0.0);
        }
    } else if (p[0] == "growth" && p.size() == 4) {
      const World a = load(p[2]), b = load(p[3]);
      std::vector<uint8_t> reset(a.players.size(), 0);
      for (uint32_t i : rm::reset_records(a, b)) reset[i] = 1;
      size_t n = 0, any = 0, grow = 0, decl = 0, pot = 0, adj = 0, resets = 0, resets_changed = 0;
      for (uint32_t i = 0; i < a.players.size() && i < b.players.size(); ++i) {
        if (!a.dev[i].present) continue;
        const uint32_t x = a.players[i].growth, y = b.players[i].growth;
        if (reset[i]) { ++resets; resets_changed += x != y; continue; }
        ++n; any += x != y; grow += (x & 0x1FF) != (y & 0x1FF); decl += (x >> 9 & 0xFF) != (y >> 9 & 0xFF);
        pot += (x >> 17 & 0x7F) != (y >> 17 & 0x7F); adj += (x >> 24 & 0xF) != (y >> 24 & 0xF);
      }
      std::printf("%s\tn\t%zu\n%s\tchanged_any\t%zu\n%s\tgrowth_factor\t%zu\n%s\tdecline_factor\t%zu\n%s\tpotential\t%zu\n%s\tage_adjust\t%zu\n%s\tresets\t%zu\n%s\tresets_changed\t%zu\n",
                  label.c_str(), n, label.c_str(), any, label.c_str(), grow, label.c_str(), decl, label.c_str(), pot, label.c_str(), adj, label.c_str(), resets, label.c_str(), resets_changed);
    } else if (p[0] == "pot" && p.size() == 3) {
      const World w = load(p[2]);
      double sp[46] = {}, sr[46] = {};
      size_t n[46] = {};
      for (uint32_t i : rm::club_players(w)) {
        const int a = std::min(std::max(w.players[i].age, 0), 45);
        ++n[a]; sp[a] += double(w.players[i].growth >> 17 & 0x7F); sr[a] += rm::rating(w, i, tab.development);
      }
      for (int a = 16; a <= 40; ++a)
        if (n[a]) std::printf("%s\ta%d.n\t%zu\n%s\ta%d.pot_mean\t%g\n%s\ta%d.rating_mean\t%g\n", label.c_str(), a, n[a], label.c_str(), a, sp[a] / double(n[a]), label.c_str(), a, sr[a] / double(n[a]));
    } else if (p[0] == "span" && p.size() == 4) {
      const World a = load(p[2]), b = load(p[3]);
      rm::print(label, rm::cohort_change(a, b, rm::club_players(a), tab.development, true));
    } else if (p[0] == "year" && p.size() == 6) {
      const World pre1 = load(p[2]), post1 = load(p[3]), pre2 = load(p[4]), post2 = load(p[5]);
      const auto regens = rm::reset_records(pre1, post1);
      rm::print(label + ".regen_year_later", rm::cohort_change(post1, pre2, regens, tab.development, false));
      rm::print(label + ".regen_year_post", rm::cohort_change(post1, post2, regens, tab.development, false));
      rm::print(label + ".curve", rm::cohort_change(post1, post2, rm::club_players(post1), tab.development, true));
    }
  }
  return 0;
}
