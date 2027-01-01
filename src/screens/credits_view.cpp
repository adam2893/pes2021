#include "screens/credits_view.h"

#include <algorithm>

#include "menu/credits.h"
#include "ui/shared_parts.h"

namespace pes::screens {
namespace {

constexpr int kLine = 45, kHalf = 540, kTextParts = 32, kLogoParts = 5;   // the stage's middle is the movie's point

ui::Library& opened(ui::Library& lib) {
  lib.open("common/menu/general/credit.bin");
  lib.open("common/menu/general/credit_tex/creditLogo_degidelic.bin");
  lib.open("common/menu/general/credit_tex/creditProductionLogo.bin");
  return lib;
}

}  // namespace

CreditsView::CreditsView(ui::Library& lib, const strtab::TextTable& words) : scene_(opened(lib), "credit") {
  int y = 0, last = 0;
  for (const menu::CreditBlock& b : menu::kCredits) {
    last = y;
    if (b.text < 0) {
      lines_.push_back({"", b.text == menu::kStudioLogo ? "creditLogo-degidelic" : "creditProductionLogo", y, menu::kCreditLogo});
      y += menu::kCreditLogo;
      continue;
    }
    std::string text(words.find(menu::kCreditTexts + uint32_t(b.text)).value_or(""));
    for (size_t from = 0, to = 0; to != std::string::npos; from = to + 1, y += kLine) {
      to = text.find('\n', from);
      lines_.push_back({text.substr(from, to == std::string::npos ? to : to - from), "", y, kLine});
    }
    y += kLine * b.blank_after;
  }
  end_ = last + kHalf - menu::kCreditEnd;
  show();
}

bool CreditsView::step(bool hurry) {
  if (at_ >= end_) return false;
  at_ = std::min(end_, at_ + menu::kCreditStep + (hurry ? menu::kCreditHurry : 0));
  show();
  return at_ < end_;
}

void CreditsView::show() {
  int texts = 0, studio = 0, production = 0;
  for (const Line& l : lines_) {
    const int y = l.y + kHalf - at_;
    if (y + l.height < -kHalf || y > kHalf || (l.text.empty() && l.logo.empty())) continue;
    const bool words = l.logo.empty(), small = l.logo != "creditProductionLogo";
    if (words && texts == kTextParts) break;
    int& used = words ? texts : small ? studio : production;
    ui::Part& p = scene_.part(std::string("main/") + (words ? "text_" : small ? "loaderTex_256_256_" : "loaderTex_512_256_") + std::to_string(used++));
    p.visible = true;
    p.text = l.text;
    p.picture = l.logo;
    p.spot = ui::Part::Spot{.x = {}, .y = float(y), .width = {}};
  }
  for (; texts < kTextParts; ++texts) scene_.part("main/text_" + std::to_string(texts)).visible = false;
  for (; studio < kLogoParts; ++studio) scene_.part("main/loaderTex_256_256_" + std::to_string(studio)).visible = false;
  for (; production < kLogoParts; ++production) scene_.part("main/loaderTex_512_256_" + std::to_string(production)).visible = false;
}

ui::DrawList CreditsView::draw(uint32_t now, ui::SceneReport* report, bool covered) const { return covered ? ui::draw_covered(scene_, now, report) : scene_.draw(now, report); }

}  // namespace pes::screens
