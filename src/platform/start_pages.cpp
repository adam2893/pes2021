#include "start_pages.h"

#include <algorithm>
#include <memory>
#include <optional>
#include <utility>

#include "file_window.h"
#include "screens/title_view.h"
#include "setting_pages.h"
#include "system_pages.h"

namespace pes::platform {
namespace {

// Texts of the game.
constexpr const char* kNoServer = "\nCODE:VMEO_0006";   // what the original writes under the message on a computer without the servers
constexpr uint32_t kOk = 0x6C0019, kVersion = 32964855, kDataPack = 2949236, kTwoTypes = 18415716, kSavesItself = 13500675, kUnreachable = 34078725, kTests = 2883702, kNotRated = 34275330;
constexpr uint32_t kTested = 100;   // pictures the window of the test stands, as seen on 1 January 2027
constexpr const char* kSpace = "    ";

// Draws nothing: what lies behind the windows of the start, or between the title and the pages.
class BlankPage : public Page {
 public:
  void act(const MenuInput&, uint32_t) override {}
  ui::DrawList draw(uint32_t, bool) const override { return {}; }
};

void message(Pages& pages, uint32_t text, std::function<void(uint32_t)> then, uint32_t now, const char* below = "") {
  pages.ask({"", pages.text(text) + below, {{pages.text(kOk)}}}, [then = std::move(then)](size_t, uint32_t later) { then(later); }, std::nullopt, now);
}

void finish(Pages& pages, const Start& s, uint32_t now) {
  message(pages, kUnreachable, [s](uint32_t then) { s.done(then); }, now, kNoServer);
}

// Language, type, commands, brightness: back leads to the page before.
void ask_commands(Pages& pages, const Start& s, uint32_t now) {
  menu::SystemSettings& values = s.user.values;
  const size_t depth = pages.depth();
  open_command_types(pages, values.presets[values.preset], true, !s.languages.empty(), [&pages, s, depth](uint32_t then) {
    open_first_brightness(pages, s.user.values, [&pages, s, depth](uint32_t later) {
      pages.close_to(depth, later);
      pages.open(std::make_shared<BlankPage>());
      message(pages, kSavesItself, [&pages, s](uint32_t last) {
        s.user.values.started = true;
        s.user.write();
        finish(pages, s, last);
      }, later);
    }, then);
  }, now);
  message(pages, kTwoTypes, [](uint32_t) {}, now);
}

void ask_language(Pages& pages, const Start& s, uint32_t now) {
  if (s.languages.empty()) { ask_commands(pages, s, now); return; }
  open_first_languages(pages, s.languages, [&pages, s](const std::string& folder, uint32_t then) {
    if (folder != pages.lib().language()) s.speak(folder); else ask_commands(pages, s, then);
  }, now);
}

class TitlePage : public Page {
 public:
  TitlePage(Pages& pages, Start s, const screens::Background& b, uint32_t now)
      : pages_(pages), s_(std::move(s)), background_(b), sign_(pages.lib()), begins_(now + screens::SignView::kLasts) {}

  void act(const MenuInput& in, uint32_t now) override {
    if (!view_) {
      if (now >= begins_) show_title(begins_ = now);
      return;
    }
    const bool any = in.step || in.confirm || in.back || in.x || in.y || in.help || in.turn || in.trigger || in.stick_pressed || in.menu;
    if (!leaves_ && any) {
      pages_.sound(kTitleLeft);
      view_->leave(now);
      leaves_ = now + screens::TitleView::kLeaves;
    } else if (leaves_ && !gone_ && now >= *leaves_) {
      gone_ = true;
      if (s_.user.values.started) finish(pages_, s_, now); else ask_language(pages_, s_, now);
    }
  }
  ui::DrawList draw(uint32_t now, bool) const override {
    if (!view_) return sign_.draw(now + screens::SignView::kLasts - begins_);
    const float dark = 1 - float(now - begins_) / screens::TitleView::kFromBlack;
    return dark > 0 ? ui::DrawList{ui::veil(uint8_t(255 * dark))} : ui::DrawList{};
  }
  Behind behind() const override { return view_ ? Behind::moving : Behind::own; }

 private:
  void show_title(uint32_t now) {
    view_.emplace(pages_.lib(), background_, pages_.text(kVersion) + " 1.01.00" + kSpace + pages_.text(kDataPack) + " 1.00", now);
    pages_.stand_before(view_->scene());
    pages_.play(kMusicOfTitle);   // 0x140A98F00
  }

  Pages& pages_;
  Start s_;
  screens::Background background_;
  screens::SignView sign_;
  uint32_t begins_;   // of the title
  std::optional<screens::TitleView> view_;
  std::optional<uint32_t> leaves_;
  bool gone_ = false;
};

}  // namespace

void open_title(Pages& pages, Start s, const screens::Background& background, uint32_t now) { pages.open(std::make_shared<TitlePage>(pages, std::move(s), background, now)); }

void open_questions(Pages& pages, Start s, const screens::Background& background, uint32_t now) {
  screens::TitleView title(pages.lib(), background, "", now);
  title.leave(now - std::min(now, screens::TitleView::kLeaves));
  pages.stand_before(title.scene());
  pages.open(std::make_shared<BlankPage>());
  ask_language(pages, s, now);
  ask_commands(pages, s, now);
}

void open_unreachable(Pages& pages, std::function<void(uint32_t)> back, uint32_t now) {
  pages.open(std::make_shared<BlankPage>());
  pages.open(std::make_shared<FileWindow>(pages, pages.text(kTests) + "\n" + pages.text(kNotRated), now + kTested, [&pages, back = std::move(back)](uint32_t then) {
    message(pages, kUnreachable, back, then, kNoServer);
  }, now));
}

}  // namespace pes::platform
