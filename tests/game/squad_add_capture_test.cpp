// In-season Team_Squad_AddPlayer against the game (T10): probe 47's daily dumps 12 to 25 (1 to 14 July 2022, the summer window).
// For every club whose squad between two consecutive dumps only gains players (the old squad is a prefix of the new one), the old
// team gets the new players in order through ml::add_and_rebuild, with the later dump's player states, and its 40 slots and captain
// are compared with the later dump. The control is the append-only edit (roster_add on the Team alone), the behaviour before T10.
// Acceptance (stated before the first run, 2026-11-30): the port matches at least 90 percent of those clubs and more than the control.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "ml/ml_day.h"
#include "ml/squad.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

using namespace pes::ml;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { std::printf("FAIL %s:%d %s ", __FILE__, __LINE__, #c); std::printf(__VA_ARGS__); std::printf("\n"); ++fails; } } while (0)

static std::vector<uint8_t> read_file(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !priv) return 77;
  const auto tab = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  if (!tab.development.rating.complete()) { std::printf("rating tables incomplete\n"); return 1; }
  size_t clubs = 0, port_ok = 0, control_ok = 0, adds = 0, manager_clubs = 0;
  std::vector<uint8_t> prev = read_file(std::string(priv) + "/probe47/edit47_12.bin");
  CHECK(!prev.empty(), "probe 47 dump 12 missing");
  for (int n = 12; n < 25 && !prev.empty(); ++n) {
    const std::vector<uint8_t> next = read_file(std::string(priv) + "/probe47/edit47_" + std::to_string(n + 1) + ".bin");
    CHECK(!next.empty(), "probe 47 dump %d missing", n + 1);
    if (next.empty()) break;
    const World a = pes::platform::load_ml_world(prev);
    World b = pes::platform::load_ml_world(next);
    size_t day_clubs = 0, day_ok = 0;
    for (size_t k = 0; k < a.teams.size() && k < b.teams.size(); ++k) {
      const Team& ta = a.teams[k];
      const Team& tb = b.teams[k];
      if (!is_club_team(ta) || tb.roster.size() <= ta.roster.size()) continue;
      if (!std::equal(ta.roster.begin(), ta.roster.end(), tb.roster.begin())) continue;  // only appended players
      Team port = ta, control = ta;
      for (size_t i = ta.roster.size(); i < tb.roster.size(); ++i) {
        add_and_rebuild(b, port, tb.roster[i], tab.development.rating);
        roster_add(control, tb.roster[i]);
        ++adds;
      }
      const Team* m = b.team_of(b.manager_club);
      manager_clubs += m && m->handle == ta.handle;
      ++clubs; ++day_clubs;
      const bool p = port.slots == tb.slots && port.captain == tb.captain;
      port_ok += p; day_ok += p;
      control_ok += control.slots == tb.slots && control.captain == tb.captain;
      if (!p && clubs - port_ok <= 5) {
        std::printf("  differs: dump %d team %u roster %zu -> %zu, slots:", n + 1, ta.handle >> 14, ta.roster.size(), tb.roster.size());
        for (size_t s = 0; s < 18; ++s) std::printf(" %d/%d", port.slots[s] == 0xFF ? -1 : port.slots[s], tb.slots[s] == 0xFF ? -1 : tb.slots[s]);
        std::printf(" captain %d/%d\n", port.captain, tb.captain);
      }
    }
    std::printf("dump %d -> %d (date %08x): %zu clubs only gained players, port %zu equal\n", n, n + 1, b.date, day_clubs, day_ok);
    prev = next;
  }
  std::printf("total: %zu clubs (%zu manager's), %zu added players; port %zu of %zu equal (40 slots and captain), control %zu\n", clubs, manager_clubs,
              adds, port_ok, clubs, control_ok);
  CHECK(clubs > 0 && port_ok * 10 >= clubs * 9 && port_ok > control_ok, "port %zu, control %zu of %zu", port_ok, control_ok, clubs);
  std::printf(fails ? "FAILED\n" : "OK\n");
  return fails ? 1 : 0;
}
