// Every kit of the installed game: its record is read, its textures and its parts are there, and the names of all players can be printed.
#include <cstdio>
#include <cstdlib>
#include <set>

#include "formats/pesdb/pesdb.h"
#include "scene/player.h"

using namespace pes;

int main() {
  const char* game = std::getenv("PES_DATA");
  if (!game) { std::printf("skipped: PES_DATA is not set\n"); return 77; }
  vfs::Vfs files;
  files.mount_game(game);
  scene::Assets assets(files);
  const scene::Wardrobe wardrobe(assets);
  const std::string folder = "Asset/model/character/uniform/", teams = "common/character0/model/character/uniform/team/";
  size_t own = 0, painted = 0, single = 0, wrong = 0;
  std::set<std::string> missing;
  const auto need = [&](const std::string& path) { if (!files.exists(path)) missing.insert(path); };
  const auto three = [](int n) { char t[8]; std::snprintf(t, sizeof t, "_%03d", n); return std::string(t); };
  constexpr const char* kSleeves[] = {"sleeve_short", "sleeve_long", "sleeve_half", "s_inner"};
  for (const auto& [name, record] : wardrobe.records().all()) {
    // The game has each record a second time, in a file of its own.
    const std::string team = name.substr(0, name.find('_')), path = teams + team + "/" + name;
    if (files.exists(path)) { ++single; const auto alone = fpk::plain(files.read(path)); wrong += !std::ranges::equal(alone, record); }
    const auto k = kit::parse(record);
    if (!k) { ++wrong; continue; }
    ++(k->paint ? painted : own);
    if (k->paint) {
      std::vector<kit::Layer> all = k->paint->cloth;
      all.insert(all.end(), {k->paint->back, k->paint->chest, k->paint->leg, k->paint->name});
      for (const kit::Layer& l : all) {
        const size_t slash = l.picture.find('/');
        need(folder + "edit/" + (slash == std::string::npos ? "" : "font/") + "#windx11/" + l.picture.substr(slash + 1) + ".ftex");
      }
    } else {
      for (const std::string& t : {k->colours, k->colours + "_srm", k->back_file, k->chest_file, k->leg_file, k->name_file}) if (!t.empty()) need(folder + "texture/#windx11/" + t + ".ftex");
    }
    const std::string tight = k->tight ? "_tight" : "";
    for (const kit::Sleeve& s : {k->short_sleeve, k->long_sleeve}) need(folder + "nocloth/#Win/" + kSleeves[size_t(s.kind)] + tight + three(s.number) + ".fmdl");
    for (const int c : {k->short_collar, k->long_collar}) need(folder + "nocloth/#Win/" + (team == "referee" ? "referee_collar" : "collar") + three(c) + ".fmdl");
    need(folder + "nocloth/#Win/pants" + three(k->shorts) + ".fmdl");
  }
  size_t named = 0, empty = 0;
  const auto people = files.read("common/etc/pesdb/Player.bin");
  for (const pesdb::Player& p : pesdb::parse_players(people.data(), people.size())) {
    if (p.names[1].empty()) continue;
    ++named;
    empty += wardrobe.letters().of(p.names[1], 101, false).empty();
  }
  std::printf("%zu kits with textures of their own, %zu painted ones, %zu records also alone, %zu of them different; %zu files missing; %zu names, %zu without a letter\n", own, painted, single, wrong, missing.size(), named, empty);
  size_t shown = 0;
  for (const auto& m : missing) if (shown++ < 10) std::printf("missing %s\n", m.c_str());
  // The game's own list names three kits of team 5392 whose textures it does not have.
  for (const auto& m : missing) if (m.find("/u5392") == std::string::npos) return 1;
  return own != 1424 || painted != 856 || missing.size() != 15 || wrong || empty || !named;
}
