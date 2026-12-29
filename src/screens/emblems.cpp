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

const char* shade(Ground g) { return g == Ground::light ? "_b" : "_w"; }

}  // namespace

std::string team_emblem(ui::Library& lib, uint32_t team, float width, Ground ground) {
  if (!team) return kFolder + "blank/emblem-blankTeam.png";
  // Seen: 64 pixels and less take the smallest file, 75 and more the next (the captures); the limit between, and the one to the largest, are assumed.
  const std::string size = width <= 64.5f ? ".png" : width <= 256.5f ? "_l.png" : "_ll.png";
  // shortcut: the original asks the team's record whether its real emblem may be shown; here the real one counts if it is there. Five teams have both.
  for (const char kind : {'r', 'f'}) {
    const std::string name = kFolder + "flag/e_" + number("%06u_", team) + kind;
    if (kind == 'r' && lib.file(name + shade(ground) + ".png")) return name + shade(ground) + size;
    if (lib.file(name + size)) return name + size;
  }
  return kFolder + "emblem_dummy.png";
}

std::string competition_emblem(ui::Library& lib, uint32_t competition, float width, Ground ground) {
  if (!competition) return kFolder + "blank/emblem-blankCompetition_l.png";
  const std::string size = width > 256.5f ? "_ll.png" : "_l.png", name = kFolder + "emblemLc/emb_" + number("%04u", competition);
  for (const std::string& file : {name + shade(ground) + size, name + size}) if (lib.file(file)) return file;
  return kFolder + "emblem_dummy.png";
}

Ground ground_of(ClubColour c) { return c.r / 255.0f * 0.299f + c.g / 255.0f * 0.587f + c.b / 255.0f * 0.114f > 0.5f ? Ground::light : Ground::dark; }

}  // namespace pes::screens
