// Message kBetterTerms (user_tracker_day, sub_140F03F20 with 0x140EE7A40) on the user club of probe 77 dump 5 (24 June 2022, the league complete). The
// club's contracts are not in the capture (heap), so every player of the squad gets one here; no capture holds the message.
//  1. With an offer value of 1 those ask who are first or second in the league's goals or assists.
//  2. A full squad meter, and a place in the league's eleven of the season, add their player; with the league not complete neither counts.
//  3. An offer value of 0, one of at least the value / 1.4, a requested renewal (state 3) and the retirement flag each keep a player silent.
//  4. Each asks once: the next day posts nothing. After he leaves the mark is gone.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>

#include "ml/awards.h"
#include "ml/career_values.h"
#include "ml/messages.h"
#include "ml/ml_day.h"
#include "ml/regulation_queries.h"
#include "ml/user_tracker.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

using namespace pes::ml;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static std::set<uint32_t> asking(World& w, const MlTables& t) {
  for (auto& m : w.messages) message_clear(m);
  DealsReport r;
  user_tracker_day(w, t, w.date, r);
  std::set<uint32_t> s;
  for (const auto& m : w.messages) if (m.id == msg::kBetterTerms) { CHECK(m.date == w.date); s.insert(uint32_t(m.a & 0xFFFF)); }
  return s;
}

int main() {
  const char* priv = std::getenv("PES_PRIVATE");
  const char* data = std::getenv("PES_DATA");
  if (!priv || !data) { std::printf("skipped: PES_PRIVATE / PES_DATA not set\n"); return 77; }
  std::ifstream f(std::string(priv) + "/probe77/cap/edit77_5.bin", std::ios::binary);
  const std::vector<uint8_t> e{std::istreambuf_iterator<char>(f), {}};
  CHECK(!e.empty());
  if (e.empty()) return 1;
  const MlTables t = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  World w = pes::platform::load_ml_world(e);
  const Team& club = *w.user_team();
  const int league = first_league_regulation(w, club.handle);
  CHECK(regulation_complete(w, league));
  w.squad_meter = {};
  for (uint32_t p : club.roster) {
    w.players[p].w13c &= ~(1u << 26);
    Contract c;
    c.id = uint16_t(w.deals.station.contracts.size());
    c.serial = c.id + 1;
    c.status = 5; c.subject = p; c.offer_value = 1;
    w.deals.station.contracts.push_back(c);
    w.deals.entries.push_back(reference(c));
  }
  w.deals.entries_known = true;

  // 1.
  std::set<uint32_t> leaders;
  for (const bool assists : {false, true})
    for (const ScorerRow& s : scorer_table(w, league, assists)) if (s.rank < 3 && s.team == club.handle) leaders.insert(s.player);
  World x = w;
  std::printf("league %d, leaders of the club:", league);
  for (uint32_t p : leaders) std::printf(" %u", p);
  std::printf("\n");
  CHECK(!leaders.empty() && asking(x, t) == leaders);
  // 4.
  CHECK(asking(x, t).empty() && x.deals.asked_better == leaders);
  // 2.
  std::vector<uint32_t> others;
  for (uint32_t p : club.roster) if (!leaders.count(p)) others.push_back(p);
  x = w;
  x.squad_meter.insert(others[0], 100);
  x.squad_meter.insert(others[1], 99);
  x.awards[league] = {{award::kFirstOfEleven, others[2], club.handle, 2021, 70}, {award::kBestPlayer, others[3], club.handle, 2021, 70}};
  std::set<uint32_t> more = leaders;
  more.insert({others[0], others[2]});
  World open = x;
  CHECK(asking(x, t) == more);
  for (Match& m : open.matches) if (m.reg == league) { m.recorded = m.played = false; break; }
  const std::set<uint32_t> unfinished = asking(open, t);
  CHECK(!unfinished.count(others[0]) && !unfinished.count(others[2]));
  // 3.
  x = w;
  const uint32_t star = *leaders.begin();
  const auto contract = std::find_if(x.deals.station.contracts.begin(), x.deals.station.contracts.end(), [&](const Contract& c) { return c.subject == star; });
  const int32_t value = record_value(x, t.development.rating, star);
  contract->offer_value = 0;
  CHECK(!asking(x, t).count(star));
  contract->offer_value = int32_t(float(value) / 1.4f) + 1;
  CHECK(!asking(x, t).count(star));
  contract->offer_value = int32_t(float(value) / 1.4f) - 1;
  World y = x, z = x;
  y.deals.entry_state[star] = 3;
  z.players[star].w13c |= 1u << 26;
  CHECK(asking(x, t).count(star) && !asking(y, t).count(star) && !asking(z, t).count(star));
  std::printf("better_terms: %s\n", fails ? "FAILED" : "ok");
  return fails ? 1 : 0;
}
