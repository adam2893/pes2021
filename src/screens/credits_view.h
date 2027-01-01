// "Credits": names that roll over the moving background, without a head or a foot. Evidence: FINDINGS 2027-01-01 (credits).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "formats/strtab/strtab.h"
#include "ui/library.h"
#include "ui/scene.h"

namespace pes::screens {

class CreditsView {
 public:
  CreditsView(ui::Library& lib, const strtab::TextTable& words);

  bool step(bool hurry);   // one picture on; whether it still rolls
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr, bool covered = false) const;

 private:
  struct Line { std::string text, logo; int y = 0, height = 0; };   // y: below the first one
  void show();

  std::vector<Line> lines_;
  int at_ = 0, end_ = 0;   // how far the first line is above its beginning; where the last block stops
  ui::Scene scene_;
};

}  // namespace pes::screens
