// The original's page at the end of a season: the clubs that go down and those that come up change places between two divisions.
// Evidence: FINDINGS 2027-01-01 (the pages at the end of a season); capture of an English career's 30 June 2021.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "ui/scene.h"

namespace pes::screens {

class PromotionView {
 public:
  struct Team { uint32_t emblem = 0; std::string name; };
  struct Division { uint32_t emblem = 0; std::vector<Team> teams; };   // of the season that ends, from the top; the page has four places
  static constexpr uint32_t kWaits = 90, kChanges = 90;                // a second and a half before they change places, and as long until one can go on
  PromotionView(ui::Library& lib, const std::array<Division, 2>& divisions, uint32_t now);
  bool over(uint32_t now) const { return now >= since_ + kWaits + kChanges; }
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const { return scene_.draw(now, report); }

 private:
  uint32_t since_;
  ui::Scene scene_;
};

}  // namespace pes::screens
