// The menus as a stack of pages: what the user presses goes to the topmost one, which may open another one over it or close itself. Below a page lies
// the original's moving background, at its foot the buttons it names. No window here: menu_app.h joins the pages to a program, menu_window.h shows it.
#pragma once
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "menu/help_topics.h"
#include "menu_window.h"
#include "screens/dialog_view.h"
#include "screens/list_dialog_view.h"
#include "ui/library.h"
#include "ui/shared_parts.h"

namespace pes::platform {

class Pages;

class Page {
 public:
  virtual ~Page() = default;
  virtual void act(const MenuInput& in, uint32_t now) = 0;
  virtual ui::DrawList draw(uint32_t now, bool covered) const = 0;   // covered: a page that lies over it is open
  virtual ui::DrawList head(uint32_t) const { return {}; }           // the badge and the name at its top left, in place of the game's name
  virtual std::vector<ui::ButtonHint> hints() const { return {}; }
  virtual const menu::HelpTopic* help() const { return nullptr; }     // what the page explains by itself; the button for it is then named first
  virtual bool explains() const { return help() != nullptr; }        // the button for help does something here
  virtual void explain(Pages& pages, uint32_t now);                  // opens that explanation
  virtual bool bare() const { return false; }                        // no buttons are named, not even those of a question over it
  virtual bool types() const { return false; }                       // letters are typed: keys of the menus that are letters are none here
  virtual void again(uint32_t) {}                                    // the page over it has been closed
  virtual void arrives(uint32_t) {}                                  // when it begins to come in, after the page before it has gone
  virtual bool moves_itself() const { return false; }                // its own picture has the page's movements in it
  // What the original has behind it: a picture of its own, the moving background, that and the game's name, or the page below.
  enum class Behind : uint8_t { own, moving, named, page };
  virtual Behind behind() const { return Behind::named; }
  virtual std::shared_ptr<const ui::Scene> backdrop() const { return nullptr; }   // instead of the usual moving background
};

// A page with a head of its own, which may bring its background with it; without one it has the game's name.
class HeadedPage : public Page {
 public:
  explicit HeadedPage(std::optional<ui::PageHead> head) : head_(std::move(head)) {}
  Behind behind() const override { return head_ ? Behind::moving : Behind::named; }
  std::shared_ptr<const ui::Scene> backdrop() const override { return head_ ? head_->backdrop : nullptr; }

  ui::DrawList head(uint32_t now) const override { return head_ ? head_->scene.draw(now) : ui::DrawList{}; }

 private:
  std::optional<ui::PageHead> head_;
};

class Pages {
 public:
  explicit Pages(ui::Library& lib) : lib_(lib), background_(std::make_shared<ui::Scene>(ui::moving_background(lib))), header_(ui::header(lib)) {}

  ui::Library& lib() { return lib_; }
  std::string text(uint32_t number) const { return std::string(lib_.text(number).value_or("")); }

  void open(std::shared_ptr<Page> page) { stack_.push_back(std::move(page)); }
  void close(uint32_t now);
  size_t depth() const { return stack_.size(); }
  bool seen(const Page& page) const;           // it is the topmost, or lies below windows only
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

  // While pages or dialogs come and go, nothing is taken: what is pressed then is lost, as in the original.
  void act(const MenuInput& in, uint32_t now);
  ui::DrawList draw(uint32_t now) const;

 private:
  using Stack = std::vector<std::shared_ptr<Page>>;
  // A picture in the layers that move by themselves, from back to front. `veil` and `dialog`: of the topmost page, if it lies over another one.
  struct Layers { Page::Behind behind = Page::Behind::own; std::shared_ptr<const ui::Scene> backdrop; ui::DrawList header, page, veil, dialog, footer; };
  // From one picture at rest to the next. Times are pictures; what does not happen has its time at `begin`.
  struct Change {
    Layers from;
    bool pages = false, back = false;          // the page changes, not only what lies over it; back: to one that was open already
    bool dialog_goes = false, veil_stays = false, dialog_comes = false, own_way = false;
    uint32_t begin = 0, page_goes = 0, page_gone = 0, page_comes = 0, dialog_at = 0, footer_at = 0, taken_from = 0, end = 0;
  };

  static size_t lowest(const Stack& s);        // the page that the topmost one lies over, or itself
  Layers layers(const Stack& s, uint32_t now) const;
  void change(Layers from, const Stack& before, uint32_t now);
  ui::DrawList background(const ui::Scene& backdrop, uint32_t now) const;

  ui::Library& lib_;
  std::shared_ptr<const ui::Scene> background_;
  ui::Scene header_;
  Stack stack_;
  std::optional<Change> change_;
  std::string notice_;
  bool over_ = false;
};

}  // namespace pes::platform
