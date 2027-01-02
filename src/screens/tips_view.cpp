#include "screens/tips_view.h"

#include <cmath>
#include <numbers>
#include <utility>

#include "ui/shared_parts.h"

namespace pes::screens {
namespace {

constexpr uint32_t kTitle = 7078203;   // text of the game
constexpr float kWidth = 1421.92f;     // of the window in the layout
// The ring is not in the layout: the program draws it. Its centre from a captured picture, its turn of a second from six pictures 12 frames apart.
constexpr double kRingX = 169, kRingY = 950;
constexpr uint32_t kTurn = 60;

ui::Library& opened(ui::Library& lib) {
  for (const char* p : {"loadingBg", "cmnTexture"}) lib.open(std::string("common/menu/system/") + p + ".bin");
  return lib;
}

}  // namespace

TipsView::TipsView(ui::Library& lib, const std::string& title, const std::string& text, uint32_t now) : tip_(opened(lib), "loadingBg") {
  tip_.part("main/window").label = "text_show";
  tip_.part("main/window").since = now;
  ui::headline(tip_, "main/window/headline", std::string(lib.text(kTitle).value_or("")), kWidth, true);
  tip_.part("main/window/text_headline").text = ui::pad_text(title);
  tip_.part("main/window/text_body").text = ui::pad_text(text);
  const afp::Package& own = *lib.layout("loadingBg")->package;
  for (const auto& [name, turns] : {std::pair{"cmnBgLoading-circleBg", false}, {"cmnBgLoading-0", true}})
    if (auto plate = lib.plate(own, name, "common/menu/system/cmnTexture.bin")) ring_.push_back({std::move(*plate), turns});
}

ui::DrawList TipsView::draw(uint32_t now) const {
  ui::DrawList all = tip_.draw(now);
  for (const auto& [plate, turns] : ring_) {
    const double turn = turns ? double(now % kTurn) / kTurn * 2 * std::numbers::pi : 0;
    const auto corner = [&](int right, int down) {
      const double x = (right - 0.5) * plate.width, y = (down - 0.5) * plate.height;
      return ui::Vertex{float(kRingX + x * std::cos(turn) - y * std::sin(turn)), float(kRingY + x * std::sin(turn) + y * std::cos(turn)),
                        right ? plate.u1 : plate.u0, down ? plate.v1 : plate.v0};
    };
    ui::Draw d;
    d.image = plate.image;
    d.vertices = {corner(0, 0), corner(0, 1), corner(1, 0), corner(0, 1), corner(1, 1), corner(1, 0)};
    d.node = "ring";
    all.push_back(std::move(d));
  }
  return all;
}

}  // namespace pes::screens
