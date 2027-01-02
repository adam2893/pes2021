// A stadium of the original put together from its packages: stands, roof and surroundings for the hour and the weather, its boards, flags at the corners, screens
// and the people and cameras round the pitch. What belongs together and where it stands is written in the packages' scene files (formats/fox2). Which files,
// and which questions are open: docs/formats/stadium.md.
#pragma once
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "formats/fox2/fox2.h"
#include "scene/assets.h"

namespace pes::scene {

// The match a stadium is made ready for; the boards depend on who plays for what.
struct Occasion {
  bool night = false, rain = false, snow = false, winter = false;
  int competition = -1, home = -1;
  bool people = true;  // the stewards' and cameramen's places round the pitch
};

// From words as a user gives them: "st002", "st002:night", "st002:night:rain:winter". Throws on any other word.
std::pair<std::string, Occasion> ground_of(const std::string& words);

// Where an entity of a scene file stands, with everything it hangs on. Throws when they hang on each other in a ring.
Affine place_of(const fox2::File& scene, const fox2::Entity& entity, int depth = 0);

struct Stadium {
  std::vector<Instance> instances;
  std::vector<std::string> missing;  // models that a scene file names and no package has, and packages that are not there
};

// `name`: e.g. "st002". Mounts the archive of the stadium and those all stadiums share. Throws when there is no stadium of that name or a file is damaged.
Stadium stadium(vfs::Vfs& files, Assets& assets, const std::string& name, const Occasion& occasion = {});

// Every stadium there is, also those that only a mod has: the archives Asset/model/bg/st*.cpk.
std::vector<std::string> stadiums(const vfs::Vfs& files);

// Which set of boards: the first rule of common/bg/model/bg/bill/config/config.xml that fits; empty when none does.
std::string board_set(std::string_view rules, int stadium, const Occasion& occasion);

}  // namespace pes::scene
