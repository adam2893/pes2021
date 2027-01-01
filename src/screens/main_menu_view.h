// The original's main menu as a picture that can be moved through: what stands on it, and which of the layouts' own movements run when.
// It draws the state of menu::MainMenu and changes it; it knows no window, no input device and no renderer. Below the menu lies one
// more page, of which the original shows without a connection only a title and a text; it is reached by going down from the lower
// row of the first page.
// Not there yet: the bar beside a page with more choices than places, the pages the original loads from its servers, sounds.
// Evidence: FINDINGS 2026-12-28 (three menu screens) and 2026-12-29 (moving through a menu).
#pragma once
#include <cstdint>
#include <optional>
#include <vector>

#include "menu/main_menu.h"
#include "screens/theme_background.h"
#include "ui/focus.h"
#include "ui/scene.h"

namespace pes::screens {

class MainMenuView {
 public:
  // A hint below a choice's words, with a mark at it and at the one behind it that is meant. Numbers of texts; title and text 0: the choice's own.
  struct Notice { int8_t choice, behind; uint32_t title, text, hint; };
  // What the background shows first. Every new choice on the first page brings the next footballer and the other colours.
  using Background = screens::Background;
  // Times are pictures at 60 a second, counted from any moment
  // before `now`. Opens the menu's packages; the shared ones (cmn...) must be open. Throws std::runtime_error if something is missing.
  MainMenuView(ui::Library& lib, menu::MainMenu& menu, Background background, uint32_t now, std::optional<Notice> notice = {});

  // Whether the focus went to another choice, or to or from the page below. Nothing is taken while that page moves in or out.
  bool move(ui::Step step, uint32_t now);
  const menu::MainChoice* confirm(uint32_t now);       // as menu::MainMenu
  bool back(uint32_t now);
  bool is_below() const { return is_below_; }
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const;

 private:
  std::string text(uint32_t number) const;
  size_t places() const;                               // how many choices the page can show
  std::string choice(size_t place) const;              // the layout's name of a place
  void open_page(uint32_t now);
  void show_choices(uint32_t now);
  void show_title(uint32_t now);
  void show_focus(uint32_t now, bool entering);
  void show_background(uint32_t now);
  void scroll(bool down, uint32_t now);
  void play(const std::string& part, const char* label, uint32_t now);
  void leave(const std::string& left, const std::string& entered, uint32_t now);   // the ways between the first page and a page behind it

  ui::Library& lib_;
  menu::MainMenu& menu_;
  std::optional<Notice> notice_;
  size_t first_ = 0;                                   // the choice in the first place, on a page with more choices than places
  Background background_;
  bool is_below_ = false;
  uint32_t moving_until_ = 0;                          // while the page below moves in or out
  ui::Scene menu_scene_, below_;
};

}  // namespace pes::screens
