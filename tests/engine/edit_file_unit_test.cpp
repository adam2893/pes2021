// The reader of the original's edit file: a container made by src/tools/save_crypt.py with a key and contents of our own, and contents built here.
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "formats/editfile/edit_file.h"

using namespace pes::editfile;

namespace {
int fails = 0;
void check(bool ok, const char* what) { if (!ok) { ++fails; std::printf("FAIL %s\n", what); } }
template <typename F> bool refused(F f) { try { f(); } catch (const Error&) { return true; } return false; }

constexpr size_t kWrapper = 80, kSize = 10995800;
struct Contents {
  std::vector<uint8_t> b = std::vector<uint8_t>(kSize);
  Contents() { u32(0 - kWrapper, 14); u32(4 - kWrapper, kWrapper); u32(8 - kWrapper, kSize - kWrapper); }
  void u16(size_t at, uint32_t v) { b[kWrapper + at] = uint8_t(v); b[kWrapper + at + 1] = uint8_t(v >> 8); }
  void u32(size_t at, uint32_t v) { u16(at, v & 0xFFFF); u16(at + 2, v >> 16); }
  void text(size_t at, const std::string& s) { std::copy(s.begin(), s.end(), b.begin() + long(kWrapper + at)); }
};
}  // namespace

int main(int argc, char** argv) {
  if (argc < 2) return 2;
  std::ifstream in(std::string(argv[1]) + "/made.save", std::ios::binary);
  std::vector<uint8_t> file{std::istreambuf_iterator<char>(in), {}};
  Key key;
  for (size_t i = 0; i < key.size(); ++i) key[i] = uint8_t(i * 37 + 11);
  const Container c = open(file, key);
  check(c.kind == "EDIT" && c.game == "made here", "what the head says");
  check(std::string(c.description.begin(), c.description.end()) == "about this save" && c.picture.size() == 23 && c.serial.size() == 8, "the small blocks");
  bool same = c.contents.size() == 41;
  for (size_t i = 0; same && i < 41; ++i) same = c.contents[i] == i + 1;
  check(same, "the contents, with a length that is no multiple of four");
  Key other = key;
  other[5] ^= 1;
  check(refused([&] { open(file, other); }), "another key");
  check(refused([&] { open(std::span(file).first(file.size() - 1), key); }), "a file cut short");
  check(refused([&] { open(std::span(file).first(300), key); }), "a file shorter than its head");

  Contents made;
  made.u16(0x10, 1); made.u16(0x14, 2); made.u16(0x20, 1); made.u16(0x24, 1);
  const size_t player = 0x2C, team = 0x8ED2AC + 588, squad = 0x9D45F8, plan = 0xA09830;
  made.u32(player, 119638);
  made.u32(player + 0x20, 1u << 31 | 28u << 7 | 99);  // edited, age, the last ability
  made.b[kWrapper + player + 0x0A] = 189;
  made.u16(player + 0x0E, 39);                         // an ability below its least value
  made.text(player + 0x36, "A Name");
  made.text(player + 0x73, std::string(61, 'x'));      // fills its place to the end
  made.u32(team, 200); made.u32(team + 4, 7001); made.text(team + 0x68, "WE UNITED");
  made.u32(squad, 200); made.u32(squad + 4 + 4 * 39, 55); made.u16(squad + 164 + 2 * 39, 23); made.b[kWrapper + squad + 244 + 39] = 1;
  made.u32(plan, 200); made.b[kWrapper + plan + 4 + 160] = 9; made.b[kWrapper + plan + 484] = 39; made.b[kWrapper + plan + 524] = 5;
  made.b[kWrapper + plan + 533] = 3;
  for (size_t i = 0; i < 27 * 32 + 300; ++i) made.u32(0xA08600 + 4 * i, 0x3FFFF);
  made.u32(0xA08600, 100); made.u32(0xA08600 + 4, 200); made.u32(0xA08600 + 4 * 32, 300); made.u32(0xA08600 + 0xD80, 400);

  const EditFile e = EditFile::read(made.b);
  check(e.count(List::players) == 1 && e.count(List::teams) == 2 && e.count(List::kits) == 0, "counts");
  const Record p = e.record(List::players, 0);
  check(p.value(player_field::id) == 119638u && p.value(player_field::settings_edited) == 1u && p.value(player_field::age) == 28u && p.value(player_field::height) == 189u, "a player");
  check(p.value(42) == 99u && !p.value(18), "an ability, and one outside its bounds");
  check(p.text(0) == "A Name" && p.text(1).size() == 61 && p.text(2).empty(), "texts");
  const Record t = e.record(List::teams, 1);
  check(t.value(team_field::id) == 200u && t.value(team_field::manager) == 7001u && t.text(0) == "WE UNITED", "a team");
  const Squad s = e.squad(0);
  check(s.team == 200 && s.players[39] == 55 && s.shirts[39] == 23 && s.marks[39] == 1 && s.players[0] == 0, "a squad");
  const Plan g = e.plan(0);
  check(g.team == 200 && g.tactics[1].size() == 160 && g.tactics[1][0] == 9 && g.order[0] == 39 && g.takers[0] == 5 && g.captain == 3, "a game plan");
  const auto l = e.leagues();
  check(l.size() == 30 && l[0].competition == 9 && l[0].teams == std::vector<uint32_t>{100, 200} && l[1].teams == std::vector<uint32_t>{300} &&
            l[27].competition == 0 && l[27].teams == std::vector<uint32_t>{400} && l[29].teams.empty(), "leagues");
  check(refused([&] { e.record(List::players, 1); }) && refused([&] { p.value(122); }) && refused([&] { p.text(3); }), "what is not there");

  auto refuses = [&](size_t at, uint32_t v, const char* what) { Contents bad = made; bad.u32(at, v); check(refused([&] { EditFile::read(bad.b); }), what); };
  refuses(0 - kWrapper, 15, "another version");
  refuses(8 - kWrapper, 100, "a size that does not fit");
  refuses(0x14, 751, "more teams than places");
  check(refused([&] { EditFile::read({}); }), "nothing at all");
  check(player_record_field(13) == 45 && player_record_field(64) == -1 && player_style(4) == 13 && player_style(31) == 0, "the game's own numbers");
  std::printf("%s\n", fails ? "failed" : "ok");
  return fails ? 1 : 0;
}
