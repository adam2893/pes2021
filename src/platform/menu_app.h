// The original's menus as a program without a window: the main menu, and behind it the career. Buttons and the time go in, pictures come out, so that
// a test can operate it as a person does.
#pragma once
#include <memory>
#include <optional>
#include <string>

#include "career_session.h"
#include "menu_pages.h"
#include "screens/main_menu_view.h"

namespace pes::platform {

class MenuApp {
 public:
  struct Options {
    std::string data_dir, saves_dir;       // the game's Data folder; the careers of this program (the typed commands use the same)
    std::string language = "eng";          // folder of the game's texts
    screens::MainMenuView::Background background;
    std::optional<uint32_t> chance;        // for tests: what everything left to chance in a career comes from
  };
  // Throws std::runtime_error when the game's files cannot be used.
  explicit MenuApp(const Options& options);
  ~MenuApp();

  bool act(const MenuInput& in, uint32_t now);   // false: the user has left the program
  ui::DrawList draw(uint32_t now) const { return pages_.draw(now); }
  bool types() const { return pages_.types(); }
  std::string title() const;
  size_t depth() const { return pages_.depth(); }           // pages that lie on each other; 1: the main menu alone
  CareerSession* career() const { return career_.get(); }   // null until one has been asked for

 private:
  class MainPage;
  CareerSession& session();
  std::optional<int> last_saved();   // slot of the newest save that can be loaded

  Options o_;
  vfs::Vfs files_;
  ui::Library lib_;
  Pages pages_;
  std::unique_ptr<CareerSession> career_;
};

}  // namespace pes::platform
