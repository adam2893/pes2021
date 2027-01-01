#include "screens/emblems.h"

#include <cstdio>

namespace pes::screens {
namespace {

const std::string kFolder = "common/render/symbol/";

std::string number(const char* form, uint32_t n) {
  char s[16];
  std::snprintf(s, sizeof s, form, n);
  return s;
}

constexpr uint32_t kAsianChampions = 8;

const char* shade(Ground g) { return g == Ground::light ? "_b" : "_w"; }

}  // namespace

std::string team_emblem(ui::Library& lib, uint32_t team, float width, Ground ground) {
  if (!team) return kFolder + "blank/emblem-blankTeam.png";
  // Seen: 113 pixels and less take the smallest file, 128 and more the next (the captures); the limit between, and the one to the largest, are assumed.
  const std::string size = width < 128 ? ".png" : width <= 256.5f ? "_l.png" : "_ll.png";
  // shortcut: the original asks the team's record whether its real emblem may be shown; here the real one counts if it is there. Five teams have both.
  for (const char kind : {'r', 'f'}) {
    const std::string name = kFolder + "flag/e_" + number("%06u_", team) + kind;
    if (kind == 'r' && lib.file(name + shade(ground) + ".png")) return name + shade(ground) + size;
    if (lib.file(name + size)) return name + size;
  }
  return kFolder + "emblem_dummy.png";
}

std::string competition_emblem(ui::Library& lib, uint32_t competition, float width, Ground ground) {
  if (!competition) return kFolder + "blank/emblem-blankCompetition" + (width < 64 ? ".png" : "_l.png");   // small ones: one capture (a season's empty line)
  const std::string size = width > 256.5f ? "_ll.png" : "_l.png", name = kFolder + "emblemLc/emb_" + number("%04u", competition);
  // One competition has versions of its own, with the year; the layouts choose them by a setting beside the one for all others (that for a light ground
  // is taken from its look and its number, no capture shows it).
  const std::string version = competition == kAsianChampions ? (ground == Ground::dark ? "_e" : "_s1") : shade(ground);
  for (const std::string& file : {name + version + size, name + size}) if (lib.file(file)) return file;
  return kFolder + "emblem_dummy.png";
}

std::string player_picture(ui::Library& lib, uint32_t player) {
  for (const uint32_t id : {player & 0x8FFFFFFFu, player & 0x3FFFFu})
    if (const std::string file = kFolder + "player/" + std::to_string(id) + ".dds"; lib.file(file)) return file;
  return kFolder + "blank/player-dummy.png";
}

std::string coach_picture(ui::Library& lib, uint32_t coach) {
  const std::string file = kFolder + "coach/coach_" + std::to_string(coach) + ".png";
  return lib.file(file) ? file : kFolder + "blank/coach_dummy.png";
}

void manager_portrait(ui::Scene& s, const std::string& at, const Manager& m) {
  s.part(at).label = m.own_figure ? "manager_ml" : "manager_normal";
  s.part(at + (m.own_figure ? "/manager_ml/modelCap" : "/manager")).file = m.picture;
}

std::string manager_picture(uint32_t manager) { return kFolder + "coachML/" + std::to_string(manager) + ".png"; }

Ground ground_of(ClubColour c) { return c.r / 255.0f * 0.299f + c.g / 255.0f * 0.587f + c.b / 255.0f * 0.114f > 0.5f ? Ground::light : Ground::dark; }

std::string flag_picture(uint32_t country, float width) {
  char name[16];
  std::snprintf(name, sizeof name, "flag_%03u", unsigned(country));
  return std::string("common/render/symbol/flag/") + name + (width <= 100 ? ".png" : width <= 256.5f ? "_l.png" : "_ll.png");
}

}  // namespace pes::screens
