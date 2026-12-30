// The menus as a stack of pages: what the user presses goes to the topmost one, which may open another one over it or close itself. Below a page lies
// the original's moving background, at its foot the buttons it names. No window here: menu_app.h joins the pages to a program, menu_window.h shows it.
#pragma once
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "menu_window.h"
#include "screens/dialog_view.h"
#include "screens/list_dialog_view.h"
#include "ui/library.h"
#include "ui/shared_parts.h"

namespace pes::platform {

class Page {
 public:
  virtual ~Page() = default;
  virtual void act(const MenuInput& in, uint32_t now) = 0;
  virtual ui::DrawList draw(uint32_t now, bool covered) const = 0;   // covered: a page that lies over it is open
  virtual std::vector<ui::ButtonHint> hints() const { return {}; }
  virtual bool types() const { return false; }                       // letters are typed: keys of the menus that are letters are none here
  virtual void again(uint32_t) {}                                    // the page over it has been closed
  // What the original has behind it: a picture of its own, the moving background, that and the game's name, or the page below.
  enum class Behind : uint8_t { own, moving, named, page };
  virtual Behind behind() const { return Behind::named; }
};

class Pages {
 public:
  explicit Pages(ui::Library& lib) : lib_(lib), background_(ui::moving_background(lib)), header_(ui::header(lib)) {}

  ui::Library& lib() { return lib_; }
  std::string text(uint32_t number) const { return std::string(lib_.text(number).value_or("")); }

  void open(std::shared_ptr<Page> page) { stack_.push_back(std::move(page)); }
  void close(uint32_t now);
  size_t depth() const { return stack_.size(); }
  void close_to(size_t depth, uint32_t now);   // until so many are left

  // A question of the original's kind. `taken` gets the number of the answer, after the question is closed; `on_back`: the answer that the button for
  // "return" stands for; without one it does nothing.
  void ask(screens::Question q, std::function<void(size_t answer, uint32_t now)> taken, std::optional<size_t> on_back, uint32_t now);

  // A menu of the original's kind over the page. `taken` gets the number of the chosen row; the menu stays open below what that opens, until "return" or
  // close_to.
  void choose(screens::ListDialog d, std::function<void(size_t row, uint32_t now)> taken, uint32_t now);

  // Not a message of the original: it stands outside its picture, in the window's title (placeholder PH-6).
  void notice(std::string text);
  void missing(const std::string& what) { notice("\"" + what + "\" is not available in this program yet"); }
  const std::string& notice() const { return notice_; }

  bool types() const { return !stack_.empty() && stack_.back()->types(); }
  void quit() { over_ = true; }
  bool over() const { return over_; }

  void act(const MenuInput& in, uint32_t now);
  ui::DrawList draw(uint32_t now) const;

 private:
  ui::Library& lib_;
  ui::Scene background_, header_;
  std::vector<std::shared_ptr<Page>> stack_;
  std::string notice_;
  bool over_ = false;
};

}  // namespace pes::platform
