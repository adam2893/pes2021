// Which picture file of the game shows a club, a national team or a competition: the original's own rules for the name, the size and the version for
// a dark or a light ground. A picture that a mod adds under the same name is found the same way.
// Evidence: FINDINGS 2026-12-29 (the career's main menu).
#pragma once
#include <cstdint>
#include <string>

#include "ui/library.h"
#include "ui/scene.h"

namespace pes::screens {

enum class Ground : uint8_t { dark, light };   // what the emblem stands on

// `team`: the number in the game's files, 0 = none. `width`: of the part it fills, in stage pixels.
std::string team_emblem(ui::Library& lib, uint32_t team, float width, Ground ground = Ground::dark);
// `competition`: the emblem's number (of the competition's record), 0 = none.
std::string competition_emblem(ui::Library& lib, uint32_t competition, float width, Ground ground = Ground::dark);

// A country's flag.
std::string flag_picture(uint32_t country, float width);

// A player's portrait by his number; a player the career has made shows the one of the player he is made from, one without a portrait the original's
// picture for that (0x140E6C600).
std::string player_picture(ui::Library& lib, uint32_t player);
// The same of one of the managers a new career offers.
std::string manager_picture(uint32_t manager);
// And of a club's manager by his number in the files; the original's blank one for the others.
std::string coach_picture(ui::Library& lib, uint32_t coach);

// A manager as the pages about him name him. country: 0 = none.
struct Manager {
  std::string name, picture;
  bool own_figure = false;                     // the picture is of the one the career's manager was chosen as: it has a frame of its own
  int country = 0;
  std::string country_name;
};
// His portrait in the part `at`, whose layout has the two frames.
void manager_portrait(ui::Scene& s, const std::string& at, const Manager& m);

// Whether a club's colour is so light that what stands on it has to be black.
struct ClubColour { uint8_t r = 0, g = 0, b = 0; };
Ground ground_of(ClubColour c);

}  // namespace pes::screens
