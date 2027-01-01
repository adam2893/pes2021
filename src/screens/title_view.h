// The title of the game: its name, a footballer with the line of his club, and "Press Any Button". When a button has been pressed the letters and the rings
// go; the footballer stays behind the pages of the first start. Evidence: FINDINGS 2027-01-01 (title and first start).
#pragma once
#include <cstdint>
#include <memory>
#include <string>

#include "screens/theme_background.h"
#include "ui/library.h"
#include "ui/scene.h"

namespace pes::screens {

// The sign of the company before the title, over black. Its layout only holds the parts; the program brings them in and takes them away one after the other
// (read off 20 pictures of the running original, to within a picture or two).
class SignView {
 public:
  static constexpr uint32_t kLasts = 254;
  explicit SignView(ui::Library& lib);
  ui::DrawList draw(uint32_t age) const;

 private:
  ui::Scene scene_;
};

class TitleView {
 public:
  static constexpr uint32_t kLeaves = 51;   // the movement titleOut of the layouts
  TitleView(ui::Library& lib, const Background& b, const std::string& version, uint32_t now);   // in the pictures of the game's own theme

  static constexpr uint32_t kFromBlack = 50;   // so long it takes to come out of the dark (measured as the sign)
  void leave(uint32_t now);
  std::shared_ptr<const ui::Scene> scene() const { return scene_; }

 private:
  Background background_;
  std::shared_ptr<ui::Scene> scene_;
};

}  // namespace pes::screens
