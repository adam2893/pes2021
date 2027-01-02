#include "screens/match_settings_view.h"

#include <cstdio>
#include <utility>

#include "ui/shared_parts.h"

namespace pes::screens {
namespace {

using Kind = MatchSettingsView::Kind;
using Look = menu::MatchPlace::Look;
constexpr float kPageWidth = 1422;
const std::string kFolder = "common/menu/general/", kHelp = "main/window/helpBox/main", kBall = "main/window/helpBoxBall", kGround = "main/window/preview";
constexpr const char* kRuleSigns[] = {"icon_matchLevel", "icon_matchTime", "icon_ExtraTime", "icon_PK", "icon_numSubs", "icon_conditionHome", "icon_conditionAway", "icon_injury", "icon_ball"};
constexpr const char* kPlaceSigns[] = {"icon_stadium", "icon_time", "icon_weather", "icon_grassLength", "icon_pitchCondition"};
constexpr const char* kSkies[] = {"random", "sun", "cloud", "rain", "snow"};

std::string choice(size_t row) { return "main/window/page/choice_" + std::to_string(row); }

ui::Library& opened(ui::Library& lib, Kind kind) {
  lib.open(kFolder + (kind == Kind::rules ? "matchMenuSettingList.bin" : "matchMenuStadium.bin"));
  lib.open(lib.language() + "/menu/system/cmnIcon.bin");
  if (kind == Kind::place)
    for (const std::string sky : kSkies)
      for (const std::string look : {"", "_over", "_inactive"})
        if (look != "_inactive" || (sky != "random" && sky != "sun")) lib.open(kFolder + "matchMenuStadium_tex/matchMenuStadium_" + sky + look + ".bin");   // these two are always possible
  return lib;
}

}  // namespace

MatchSettingsView::MatchSettingsView(ui::Library& lib, Kind kind, const std::string& title, std::vector<Row> rows, uint32_t now)
    : kind_(kind), scene_(opened(lib, kind), kind == Kind::rules ? "matchMenuSettingList" : "matchMenuStadium") {
  ui::headline(scene_, "main/window/headline", title, kPageWidth, true);
  if (kind == Kind::rules) {   // 1142 wide with a text of 1070 in the movie, as on the pages of the finances
    ui::Part &plate = scene_.part(kHelp + "/plate"), &words = scene_.part(kHelp + "/text");
    plate.widen = kPageWidth / 1142;
    plate.stretch = 1.4f;                                // 225 high in the movie; measured, as is the text's place
    words.widen = (kPageWidth - 72.5f) / 1070;
    words.move.second = 22;
  }
  const auto boxes = scene_.boxes(0);
  for (size_t i = 0; i < rows.size(); ++i) {
    const std::string c = choice(i);
    scene_.part(c + "/icon").label = kind == Kind::rules ? kRuleSigns[i] : kPlaceSigns[i];
    if (const auto at = boxes.find(c + "/selector"); at != boxes.end()) ui::selector_room(scene_, c + "/selector", at->second.x1 - at->second.x0);
  }
  this->rows(std::move(rows), now);
}

void MatchSettingsView::rows(std::vector<Row> rows, uint32_t now) {
  rows_ = std::move(rows);
  show(now);
}

bool MatchSettingsView::move(ui::Step step, uint32_t now) {
  ui::ListFocus at{.focus = focus_};
  do {
    if (!at.move(step, rows_.size(), rows_.size())) return false;
  } while (rows_[at.focus].locked);
  focus_ = at.focus;
  show(now);
  return true;
}

void MatchSettingsView::help(std::string text) {
  scene_.part("main/window").label = "help_text";
  scene_.part(kHelp + "/text").text = std::move(text);
}

void MatchSettingsView::picture(uint16_t id, size_t number, size_t of) {
  const bool ball = kind_ == Kind::rules;
  if (ball) scene_.part("main/window").label = "help_ball";
  char name[32];
  std::snprintf(name, sizeof name, ball ? "ball/ball_%03u" : "stadium/st%03u", unsigned(id));
  const std::string file = ball && id == menu::kRandomBall ? "ball/ball_randam" : ball ? name : id == menu::kHomeGround ? "stadium/st_home" : id == menu::kRandomGround ? "stadium/st_random" : name;
  const std::string& box = ball ? kBall : kGround;
  scene_.part(box + "/loaderTex").file = "common/render/thumbnail/" + file + ".dds";
  scene_.part(box + "/d_count/number_current").text = std::to_string(number);
  scene_.part(box + "/d_count/number_all").text = std::to_string(of);
}

void MatchSettingsView::signs(const std::array<Look, 5>& looks) {
  for (size_t i = 0; i < looks.size(); ++i)
    scene_.part(kGround + "/d_weather_" + std::to_string(i) + "/loaderTex_weather").picture =
        std::string("matchMenuStadium-") + kSkies[i] + (looks[i] == Look::bright ? "-over" : looks[i] == Look::barred ? "-inactive" : "");
}

void MatchSettingsView::show(uint32_t now) {
  for (size_t i = 0; i < rows_.size(); ++i) {
    const std::string c = choice(i);
    const Row& r = rows_[i];
    const bool here = i == focus_;
    scene_.part(c).alpha = r.locked ? std::optional(ui::kUnavailable) : std::nullopt;
    ui::look(scene_, c, here, now);
    ui::look(scene_, c + "/plate", here, now);
    for (const auto& [part, text] : {std::pair{"/text", &r.name}, {"/selector/main/text", &r.value}}) {
      scene_.part(c + part).text = *text;
      scene_.part(c + part).text_colour = ui::look_colour(here);
    }
    ui::look_arrows(scene_, c + "/selector", here && !r.locked, now);
  }
}

ui::DrawList MatchSettingsView::draw(uint32_t now, ui::SceneReport* report, bool covered) const { return covered ? ui::draw_covered(scene_, now, report) : scene_.draw(now, report); }

}  // namespace pes::screens
