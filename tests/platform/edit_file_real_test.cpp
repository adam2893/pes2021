// Two edit files written by the running game (private-reference/ui12/edit): one just made, one after a known edit (a team imported, the age of player 119638
// raised from 27 to 28). What was not edited has to equal the game's own tables, read by the readers the careers use.
//   edit_file_real_test      needs PES_DATA and PES_PRIVATE; 77 without them or without the files
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

#include "formats/editfile/edit_file.h"
#include "formats/pesdb/pesdb.h"
#include "pc/career_files.h"
#include "team/tactics.h"
#include "vfs/vfs.h"

using namespace pes;
using namespace pes::editfile;

static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)

namespace {
std::vector<uint8_t> bytes_of(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), {}};
}
}  // namespace

int main() {
  const char *data = std::getenv("PES_DATA"), *priv = std::getenv("PES_PRIVATE");
  if (!data || !priv) return 77;
  const std::string folder = std::string(priv) + "/ui12/edit/", key_path = std::string(priv) + "/keys/pes21_master.bin";
  if (!std::filesystem::exists(folder + "EDIT_unedited") || !std::filesystem::exists(key_path)) return 77;
  const auto key_bytes = bytes_of(key_path);
  Key key;
  if (key_bytes.size() != key.size()) return std::printf("FAIL the key has %zu bytes\n", key_bytes.size()), 1;
  std::copy(key_bytes.begin(), key_bytes.end(), key.begin());
  vfs::Vfs files;
  files.mount_game(data);
  const auto table = [&](const char* name) { return files.read(std::string("common/etc/pesdb/") + name + ".bin"); };

  const Container box = open(bytes_of(folder + "EDIT_unedited"), key);
  CHECK(box.kind == "EDIT" && box.game == "eFootball PES 2021 SEASON UPDATE");
  const EditFile e = EditFile::read(box.contents);
  CHECK(e.count(List::players) == 0 && e.count(List::kits) == 0);
  CHECK(e.count(List::teams) == 669 && e.count(List::managers) == 698 && e.count(List::competitions) == 55 && e.count(List::stadiums) == 46);
  CHECK(e.count(List::squads) == 669 && e.count(List::plans) == 669);
  for (const List l : {List::teams, List::managers, List::competitions, List::stadiums})
    for (size_t i = 0; i < e.count(l); ++i)
      for (size_t f = 0; f < fields(l).size(); ++f) CHECK(e.record(l, i).value(f).has_value());

  // Teams and managers.
  const auto tb = table("Team"), cb = table("Coach");
  std::map<uint32_t, pesdb::Team> teams;
  for (auto& t : pesdb::parse_teams(tb.data(), tb.size())) teams.emplace(t.id, t);
  size_t names = 0;
  for (size_t i = 0; i < e.count(List::teams); ++i) {
    const Record r = e.record(List::teams, i);
    const auto t = teams.find(*r.value(team_field::id));
    if (t == teams.end()) { CHECK(!"a team of the file is in the table"); continue; }
    names += r.text(0) == t->second.name;
    CHECK(r.value(team_field::manager) == t->second.coach && r.value(team_field::country) == t->second.country);
    CHECK(r.value(team_field::stadium) == (t->second.stadium ? t->second.stadium : 29u));  // the loader puts 29 for none
  }
  CHECK(names == 666);  // three teams are called "-" in the file
  std::map<uint32_t, pesdb::Coach> coaches;
  for (auto& c : pesdb::parse_coaches(cb.data(), cb.size())) coaches.emplace(c.id, c);
  size_t managers = 0;
  for (size_t i = 0; i < e.count(List::managers); ++i) {
    const Record r = e.record(List::managers, i);
    const auto c = coaches.find(*r.value(manager_field::id));
    if (c == coaches.end()) continue;
    ++managers;
    CHECK(r.text(0) == c->second.name && r.value(manager_field::country) == c->second.country);
  }
  CHECK(managers == 677);  // the 21 others stand in no table we read

  // Squads and game plans.
  const auto ab = table("PlayerAssignment");
  std::map<uint32_t, std::vector<pesdb::PlayerAssignment>> rows;
  for (const auto& a : pesdb::parse_assignments(ab.data(), ab.size())) rows[a.team_id].push_back(a);
  for (size_t i = 0; i < e.count(List::squads); ++i) {
    const Squad s = e.squad(i);
    auto& own = rows[s.team];
    std::stable_sort(own.begin(), own.end(), [](const auto& a, const auto& b) { return a.order < b.order; });
    bool same = own.size() <= Squad::kPlaces;
    for (size_t k = 0; same && k < Squad::kPlaces; ++k)
      same = k < own.size() ? s.players[k] == own[k].player_id && s.shirts[k] == own[k].shirt + 1 : s.players[k] == 0;
    CHECK(same);
  }
  const auto plans = platform::career_tactics(files, std::string(data) + "/../PES2021.exe");
  const auto squads = platform::career_assignments(files);
  size_t captains = 0, asked = 0;
  for (size_t i = 0; i < e.count(List::plans); ++i) {
    const Plan p = e.plan(i);
    const auto at = plans.find(p.team);
    if (at == plans.end()) { CHECK(!"a game plan of the file is one of ours"); continue; }
    for (size_t k = 0; k < p.tactics.size(); ++k) {
      team::TacticBlock b;
      std::copy(p.tactics[k].begin(), p.tactics[k].end(), b.bytes.begin());
      CHECK(b.without_unset() == at->second[k].without_unset());
    }
    if (const auto q = squads.find(p.team); q != squads.end()) { ++asked; captains += p.captain == q->second.captain; }
  }
  CHECK(asked == 667 && captains == asked);
  const auto leagues = e.leagues();
  CHECK(leagues.size() == 30 && leagues[0].teams.size() == 20 && leagues[27].teams.size() == 22 && leagues[28].teams.size() == 25 && leagues[29].teams.empty());

  // The edited player: every value but the age is that of the table.
  const EditFile after = EditFile::read(open(bytes_of(folder + "EDIT_age28_import"), key).contents);
  CHECK(after.count(List::players) == 1 && after.count(List::kits) == 11 && after.count(List::teams) == 669);
  const Record r = after.record(List::players, 0);
  const auto pb = table("Player");
  const auto all = pesdb::parse_players(pb.data(), pb.size());
  const auto p = std::find_if(all.begin(), all.end(), [&](const auto& x) { return x.id == r.value(player_field::id); });
  CHECK(p != all.end() && r.value(player_field::id) == 119638u);
  if (p != all.end()) {
    std::map<int, uint32_t> ours = {{42, 0}};
    const auto g = pesdb::player_getters(*p);
    for (size_t i = 0; i < g.size(); ++i) ours[int(i)] = uint32_t(g[i]);
    ours[41] = p->injury_res; ours[44] = p->field_0x2c; ours[45] = p->age; ours[46] = p->height_cm; ours[47] = p->weight_kg; ours[48] = p->field_0x30;
    for (int k = 0; k < 44; ++k) ours[64 + k] = uint32_t(p->skills >> k & 1);
    constexpr int kPlaces[][3] = {{42, 514, 1}, {43, 509, 1}, {49, 382, 2}, {50, 480, 2}, {51, 441, 3}, {52, 426, 4}, {53, 448, 3}, {54, 430, 4}, {55, 123, 5},
                                  {56, 444, 3}, {57, 422, 4}, {58, 242, 8}, {60, 489, 1}, {61, 531, 1}, {62, 526, 1}, {63, 510, 1}};
    for (const auto& q : kPlaces) ours[q[0]] = pesdb::bit_field(p->raw.data(), pesdb::kPlayerSize, size_t(q[1]), unsigned(q[2]));
    size_t compared = 0;
    for (size_t f = 0; f < fields(List::players).size(); ++f) {
      const int own = player_record_field(f);
      if (own < 0) continue;
      ++compared;
      if (f == player_field::age) { CHECK(r.value(f) == 28u && ours[own] == 27u); continue; }
      if (!r.value(f) || *r.value(f) != ours[own]) { std::printf("FAIL field %zu (%d): %u, ours %u\n", f, own, r.value(f).value_or(0), ours[own]); ++failures; }
    }
    CHECK(compared == 107);
    CHECK(player_style(*r.value(player_field::style)) == p->playing_style && r.value(player_field::nationality) == p->nationality);
    CHECK(r.text(0) == p->names[3] && r.text(1) == p->names[1]);
  }
  std::printf("%s\n", failures ? "failed" : "ok");
  return failures ? 1 : 0;
}
