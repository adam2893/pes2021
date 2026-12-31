#include "screens/promotion_view.h"

#include "screens/emblems.h"
#include "ui/shared_parts.h"

namespace pes::screens {
namespace {

constexpr uint32_t kTitle = 1639008;
constexpr float kWidth = 1422, kCompetition = 141, kTeam = 75;
constexpr uint32_t kDivision[] = {32964626, 32964627};   // texts of the game
// The layout's places from the top: it counts those of the first division from the last club.
constexpr const char* kPlaces[2][4] = {{"team_d1_bottom4", "team_d1_bottom3", "team_d1_bottom2", "team_d1_bottom1"}, {"team_d2_top1", "team_d2_top2", "team_d2_top3", "team_d2_top4"}};

ui::Library& with(ui::Library& lib) {
  lib.open("common/menu/general/divisionExchange.bin");
  return lib;
}

}  // namespace

PromotionView::PromotionView(ui::Library& lib, const std::array<Division, 2>& divisions, uint32_t now) : since_(now), scene_(with(lib), "divisionExchange") {
  ui::headline(scene_, "main/window/headline", std::string(lib.text(kTitle).value_or("")), kWidth, true);
  for (size_t d = 0; d < 2; ++d) {
    const std::string league = "main/window/league_d" + std::to_string(d + 1);
    scene_.part(league + "/side").text = std::string(lib.text(kDivision[d]).value_or(""));
    scene_.part(league + "/emblemCompe").file = competition_emblem(lib, divisions[d].emblem, kCompetition, Ground::light);
    for (size_t i = 0; i < 4; ++i) {
      const std::string at = std::string("main/window/") + kPlaces[d][i];
      const bool there = i < divisions[d].teams.size();
      scene_.part(at + "/teamEmblem").visible = there;
      scene_.part(at + "/teamName").text = there ? divisions[d].teams[i].name : "";
      if (there) scene_.part(at + "/teamEmblem").file = team_emblem(lib, divisions[d].teams[i].emblem, kTeam, Ground::light);
    }
  }
  scene_.part("main/window").label = "anime_start";
  scene_.part("main/window").since = now + kWaits;
}

}  // namespace pes::screens
