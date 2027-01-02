// The menus as a stack of pages: what the user presses goes to the topmost one, which may open another one over it or close itself. Below a page lies
// the original's moving background, at its foot the buttons it names. No window here: menu_app.h joins the pages to a program, menu_window.h shows it.
#pragma once
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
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
  virtual std::pair<std::vector<ui::ButtonHint>, float> footer(uint32_t) const { return {hints(), 1.0f}; }   // the same at a moment, and how strongly they stand there
  virtual const menu::HelpTopic* help() const { return nullptr; }     // what the page explains by itself; the button for it is then named first
  virtual bool explains() const { return help() != nullptr; }        // the button for help does something here
  virtual void explain(Pages& pages, uint32_t now);                  // opens that explanation
  virtual bool bare() const { return false; }                        // no buttons are named, not even those of a question over it
  virtual bool types() const { return false; }                       // letters are typed: keys of the menus that are letters are none here
  virtual void again(uint32_t) {}                                    // the page over it has been closed
  virtual void arrives(uint32_t) {}                                  // when it begins to come in, after the page before it has gone
  virtual bool moves_itself() const { return false; }                // its own picture has the page's movements in it
  // When another page takes its place: it goes on by itself for so many pictures and is then gone at once, only its dark sheet fades (the career's menu with
  // an open list). 0: it leaves as every page does.
  virtual uint32_t ends_itself(uint32_t) const { return 0; }
  virtual bool sheet_goes_first() const { return false; }            // of a window: when it closes, the dark sheet begins to go before it, not after
  // What the original has behind it: a picture of its own, the moving background, that and the game's name, or the page below.
  enum class Behind : uint8_t { own, moving, named, page };
  virtual Behind behind() const { return Behind::named; }
  virtual std::shared_ptr<const ui::Scene> backdrop() const { return nullptr; }   // instead of the usual moving background
  virtual bool european() const { return false; }                                 // ui::PageHead::european
  virtual std::optional<int> comes_with() const { return std::nullopt; }          // the sound it makes by itself when it begins to come in, not when it is come back to
  std::optional<int> music;                                          // see Pages::play
};

// Kinds of music by the original's numbers, where a page names one.
enum MenuMusic : int { kSongsOfMenus = 0, kMusicOfResults = 21, kMusicOfTitle = 32, kSilence = 36 };
// Sounds of the menus by the original's numbers (the order of its table of cues, 0x1427B6660).
enum MenuCue : int { kRefused = 0, kConfirmed = 1, kCancelled = 2, kPopUp = 3, kXButton = 4, kMoved = 5, kValue = 6, kPageTurned = 7, kTriggered = 11, kStickPressed = 12, kTicked = 13,
  kTextComes = 8, kLetterComes = 10, kMonthComes = 31, kLastDayComes = 32, kChoiceComes = 164,                                      // windows that open by themselves
  kChosen = 16, kTitleLeft = 19, kKickOff = 20, kSubmenuOpened = 21, kSubmenuLeft = 23, kMenuMoved = 24, kSubmenuMoved = 25,   // of the title, the match menu and the main menu
  kHelpConfirmed = 66, kHelpCancelled = 67, kHelpMoved = 68, kAmount = 72, kCalendarComes = 85, kDivisionsChange = 109, kDayPasses = 110,
  kPresetTaken = 58, kSidesCome = 59, kPresetOpens = 61, kDrawn = 70, kGroupsDrawn = 71, kTalksBegin = 87, kTalksEnd = 88, kModeOpens = 100, kFavouritesCome = 136, kNewThing = 169 };

// The background alone: what lies below a question that has no page of its own.
class EmptyPage : public Page {
 public:
  void act(const MenuInput&, uint32_t) override {}
  ui::DrawList draw(uint32_t, bool) const override { return {}; }
  Behind behind() const override { return Behind::moving; }
};

// A page with a head of its own, which may bring its background with it; without one it has the game's name.
class HeadedPage : public Page {
 public:
  explicit HeadedPage(std::optional<ui::PageHead> head) : head_(std::move(head)) {}
  Behind behind() const override { return head_ ? Behind::moving : Behind::named; }
  std::shared_ptr<const ui::Scene> backdrop() const override { return head_ ? head_->backdrop : nullptr; }

  bool european() const override { return head_ && head_->european; }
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

  // The folder at the bottom right of whatever is shown, while a file is written: from one picture until another, and a little longer.
  void writes(uint32_t from, uint32_t until);

  // The strip at the bottom right with what begins to play now.
  void name_song(const std::string& title, const std::string& artist, uint32_t now);
  void name_no_song() { song_.reset(); }

  // Not a message of the original: it stands outside its picture, in the window's title (placeholder PH-6).
  void notice(std::string text);
  void missing(const std::string& what) { notice("\"" + what + "\" is not available in this program yet"); }
  const std::string& notice() const { return notice_; }

  bool types() const { return !stack_.empty() && stack_.back()->types(); }
  // A picture behind the pages in place of the moving shapes and the game's name, until it is taken away with nullptr: the title's, at the start.
  void stand_before(std::shared_ptr<const ui::Scene> picture, bool european = false) { picture_ = std::move(picture); european_ = european; }   // european: ui::PageHead::european
  void quit() { over_ = true; }

  // What is to be heard, for whoever plays it. What the user presses makes the sound of its button by itself (0x140E3C810); a page asks for others.
  void sound(int number, uint32_t at = 0) { sounds_.push_back({number, at}); }   // at: not before that moment
  void own_sound(int number) { own_ = number; }                     // in place of that, when the button did something (0x140E41880)
  std::vector<int> take_sounds(uint32_t now);                       // what is due
  // The kind of music of the topmost page, by the original's number: from now on, and again when that page is come back to. Of any other page what played goes on.
  void play(int kind) { stack_.back()->music = music_ = kind; }
  int music() const { return music_; }
  // One song of the playlist by itself, or none any more. The one before it dies away within fade_ms. The kind of music should be silence then.
  struct SongAsked { std::optional<int> id; uint32_t fade_ms; };
  void play_song(std::optional<int> id, uint32_t fade_ms) { song_asked_ = {id, fade_ms}; }
  std::optional<SongAsked> take_song() { return std::exchange(song_asked_, std::nullopt); }
  bool over() const { return over_; }

  // While pages or dialogs come and go, nothing is taken: what is pressed then is lost, as in the original.
  void act(const MenuInput& in, uint32_t now);
  ui::DrawList draw(uint32_t now) const;

 private:
  using Stack = std::vector<std::shared_ptr<Page>>;
  // A picture in the layers that move by themselves, from back to front. The dark sheet lies directly below the topmost window.
  struct Window { ui::DrawList draws, footer; bool sheet = false, sheet_goes_first = false; };
  struct Layers { Page::Behind behind = Page::Behind::own; std::shared_ptr<const ui::Scene> backdrop; ui::DrawList header, page, footer; std::vector<Window> windows; };
  // From one picture at rest to the next. Times are pictures; what does not happen has its time at `begin`.
  struct Change {
    Layers from;
    bool pages = false, back = false;          // the page changes, not only what lies over it; back: to one that was open already
    bool sheet_stays = false, opens = false, own_way = false, confirmed = false;   // confirmed: by the button for that, which closes a question by another movement; sheet_stays: a window goes with its page, below which it stays open
    size_t stays = 0;                          // so many windows of `from` stay open
    std::shared_ptr<Page> ends;                // the page before, while it ends itself
    bool sheet = false;                        // a dark sheet goes
    std::vector<uint32_t> closes;              // when each of the others begins to go
    uint32_t window_out = 0;                   // how long that takes
    uint32_t sheet_goes = 0, page_goes = 0, page_gone = 0, page_comes = 0, window_at = 0, footer_at = 0, taken_from = 0, end = 0;
  };

  ui::DrawList draw_pages(uint32_t now) const;
  static size_t lowest(const Stack& s);        // the page that the topmost one lies over, or itself
  Layers layers(const Stack& s, uint32_t now) const;
  void change(Layers from, const Stack& before, bool confirmed, uint32_t now);
  static bool same(const Layers& a, const Layers& b);
  std::optional<int> button_sound(const MenuInput& in, const std::vector<ui::ButtonHint>& named, bool effect) const;
  std::vector<std::pair<const Window*, ui::Place>> closing(const Change& c, uint32_t now) const;   // the windows not yet gone, the topmost last
  ui::DrawList background(const ui::Scene& backdrop, uint32_t now) const;

  ui::Library& lib_;
  std::shared_ptr<const ui::Scene> background_, picture_;
  bool european_ = false;
  ui::Scene header_;
  Stack stack_;
  std::optional<Change> change_;
  std::optional<ui::Scene> folder_;
  uint32_t writes_from_ = 0, writes_until_ = 0;
  std::optional<ui::Scene> song_;
  uint32_t song_from_ = 0;
  std::string notice_;
  struct Asked { int number; uint32_t at; };
  std::vector<Asked> sounds_;
  std::optional<int> own_;                     // during act
  int music_ = kSilence;
  std::optional<SongAsked> song_asked_;
  bool over_ = false;
};

}  // namespace pes::platform
