// The squads of the two exhibition sides (ml/exhibition_sides.h) in captured careers: picked by the port from the players of the capture they must be the
// captured squad, player by player in the same order. The line-up is compared where the capture shows the moment of the pick; it depends on the
// players' conditions, which are rolled anew every day. The World Selection is compared on the day it is picked only (its players' ratings move
// afterwards), its line-up not at all: the conditions of that day are rolled after the pick. Then the days: which calendar days pick and empty the
// squads, and the match that empties the Old Boys.
// Skips (77) without PES_DATA / PES_PRIVATE.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include "ml/calendar.h"
#include "ml/exhibition_sides.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

using namespace pes::ml;

static int bad = 0;
static void expect(bool ok, const std::string& what) {
  if (!ok) ++bad, std::printf("FAIL %s\n", what.c_str());
}

static World load(const std::string& path) {
  std::ifstream f(path, std::ios::binary);
  const std::vector<uint8_t> e{std::istreambuf_iterator<char>(f), {}};
  return pes::platform::load_ml_world(e);
}

static Team& side(World& w, uint32_t id) {
  return *std::find_if(w.teams.begin(), w.teams.end(), [&](const Team& t) { return t.handle >> 14 == id; });
}

int main() {
  const char *data = std::getenv("PES_DATA"), *priv = std::getenv("PES_PRIVATE");
  if (!data || !priv) return 77;
  const MlTables t = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  const std::string dir = std::string(priv) + "/";
  struct Capture { uint32_t team; bool at_pick; const char* file; };
  const Capture captures[] = {
      {kOldBoys, false, "probe40/edit40_10.bin"}, {kOldBoys, true, "probe42/edit42_6.bin"}, {kOldBoys, true, "probe47/edit47_10.bin"},
      {kOldBoys, false, "probe51/edit51_8.bin"}, {kOldBoys, true, "s1e/cap/r1_20230131.bin"}, {kOldBoys, false, "s1e/cap/r1_20230628.bin"},
      {kOldBoys, false, "s1e/cap/r3_20230201.bin"}, {kOldBoys, true, "s1e/cap/r3_20230629.bin"},
      {kWorldSelection, false, "s1e/cap/r1_20230613.bin"}, {kWorldSelection, false, "s1e/cap/r3_20230613.bin"}};
  for (const auto& [id, at_pick, file] : captures) {
    World w = load(dir + file);
    Team& team = side(w, id);
    const Team ref = team;
    team.roster.clear(), team.slots.fill(0xFF);  // the captain stays: the original keeps his place in the list as the first proposal
    if (id == kOldBoys) pick_old_boys(w, t, team);
    else expect(pick_world_selection(w, t.development, team), std::string(file) + ": formation");
    size_t same = 0;
    for (size_t k = 0; k < team.roster.size() && k < ref.roster.size(); ++k) same += team.roster[k] == ref.roster[k];
    std::printf("%s team %u: %zu of %zu players at their place%s\n", file, id, same, ref.roster.size(), team.slots == ref.slots ? ", line-up equal" : "");
    expect(ref.roster.size() == 23 && team.roster == ref.roster, std::string(file) + ": squad");
    expect(team.tactics.positions() == ref.tactics.positions(), std::string(file) + ": positions");
    if (at_pick) expect(team.slots == ref.slots && team.captain == ref.captain, std::string(file) + ": line-up");
  }

  const auto days = [&](const char* file, uint32_t until) {  // the days that change a squad: "+" picked, "-" emptied
    World w = load(dir + file);
    const Team &old_boys = side(w, kOldBoys), &selection = side(w, kWorldSelection);
    std::string seen;
    const auto note = [&](const char* name, const Team& team, size_t before) {
      if (team.roster.size() != before) seen += std::string(team.roster.empty() ? "-" : "+") + name + std::to_string(w.date >> 24) + "." + std::to_string(w.date >> 16 & 0xFF) + " ";
    };
    for (int64_t d = day_number(w.date); d <= day_number(until); ++d) {
      w.date = date_from_day_number(d);
      size_t before = selection.roster.size();
      exhibition_sides_day(w, t.development, w.date);
      note("selection ", selection, before);
      before = old_boys.roster.size();
      exhibition_sides_leave(w);
      note("old boys ", old_boys, before);
      before = old_boys.roster.size();
      old_boys_day(w, t);
      note("old boys ", old_boys, before);
    }
    return seen;
  };
  const std::string spring = days("s1e/cap/r3_20230124.bin", make_date(2023, 6, 5)), june = days("s1e/cap/r3_20230606.bin", make_date(2023, 6, 30));
  std::printf("%s| %s\n", spring.c_str(), june.c_str());
  expect(spring == "+old boys 31.1 -selection 25.4 ", "the days of spring");
  expect(june == "+selection 13.6 -old boys 29.6 ", "the days of June");
  std::printf(bad ? "%d failures\n" : "ok\n", bad);
  return bad != 0;
}
