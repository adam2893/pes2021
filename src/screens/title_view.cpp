#include "screens/title_view.h"

#include <algorithm>
#include <stdexcept>

#include "ui/shared_parts.h"

namespace pes::screens {
namespace {

constexpr uint32_t kPressAnyButton = 60293167, kCopyright = 63307777;   // texts of the game
constexpr const char* kYear = "2020";                                   // of the version this program reads
const std::string kBase = "main/base", kRings = kBase + "/bg_vi/bg_vi/dmmBg_vi", kPlayer = kBase + "/bg_player/anime_player";

ui::Library& opened(ui::Library& lib, const Background& b) {
  const std::string title = "common/menu/general/titlePressStart";
  lib.open(title + ".bin");
  for (const std::string& p : {std::string("pes"), std::string("anniversaryLogo"), "partner_" + std::to_string(b.footballer)}) lib.open(title + "_tex/titlePressStart_" + p + ".bin");
  open_background(lib, b.pictures);
  return lib;
}

std::string text(ui::Library& lib, uint32_t number) {
  const auto t = lib.text(number);
  if (!t) throw std::runtime_error("no text " + std::to_string(number));
  return std::string(*t);
}

const std::string kSign = "main/bg/bg", kGround = "main/bg/bgBase";

ui::Library& with_sign(ui::Library& lib) {
  const std::string sign = "common/menu/general/titleCorporate";
  lib.open(sign + ".bin");
  lib.open(sign + "_tex/titleCorporate_konami.bin");
  return lib;
}

}  // namespace

SignView::SignView(ui::Library& lib) : scene_(with_sign(lib), "titleCorporate") {
  scene_.part("main/bg").label = "image_frameIn";
  scene_.part(kGround).label = "bg_red";
  scene_.part(kSign).picture = "titleCorporate-konami";
}

ui::DrawList SignView::draw(uint32_t age) const {
  const auto between = [&](float comes, float in, float goes, float out) { return std::clamp(std::min((float(age) - comes) / in, (goes + out - float(age)) / out), 0.0f, 1.0f); };
  ui::Scene s = scene_;
  s.part(kGround).alpha = between(0, 60, 234, 20);
  s.part(kSign).alpha = between(74, 18, 214, 20);
  ui::DrawList out{ui::veil(255)}, sign = s.draw(60);   // the layout's own way in is over, ground and sign stand in full
  out.insert(out.end(), std::make_move_iterator(sign.begin()), std::make_move_iterator(sign.end()));
  return out;
}

TitleView::TitleView(ui::Library& lib, const Background& b, const std::string& version, uint32_t now)
    : background_(b), scene_(std::make_shared<ui::Scene>(opened(lib, b), "titlePressStart")) {
  const auto play = [&](const char* part, const char* label) {
    scene_->part(part).label = label;
    scene_->part(part).since = now;
  };
  play("main", "wait");
  play("main/base", "title_pes");
  play("main/base/pressStart", "pressStart_on");
  scene_->part(kBase + "/bg/bg").picture = "titlePressStart-pes";
  scene_->part(kBase + "/anniversaryLogo").picture = "titlePressStart-anniversaryLogo";
  scene_->part(kBase + "/partner").picture = "titlePressStart-partner-" + std::to_string(b.footballer);
  scene_->part(kBase + "/pressStart/text").text = text(lib, kPressAnyButton);
  std::string rights = text(lib, kCopyright);
  if (const size_t at = rights.find("%d"); at != std::string::npos) rights.replace(at, 2, kYear);
  scene_->part(kBase + "/copyRight").text = rights;
  scene_->part(kBase + "/dp_value").text = version;
  show_background(*scene_, kRings, kPlayer, b, "titleIn", now);
  for (const char* part : {"/bg_vi", "/bg_player"}) scene_->part(kBase + part).lowest = true;   // the original draws the movies it loads there under the page (capture)
}

void TitleView::leave(uint32_t now) {
  for (const char* part : {"/bg", "/anniversaryLogo", "/partner", "/pressStart", "/copyRight", "/dp_value"}) scene_->part(kBase + part).visible = false;
  show_background(*scene_, kRings, kPlayer, background_, "titleOut", now);
}

}  // namespace pes::screens
