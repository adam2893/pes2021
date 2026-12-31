#include "menu_app.h"

#include <algorithm>
#include <cstdio>
#include <exception>
#include <utility>

#include "career_pages.h"
#include "career_start_pages.h"
#include "file_storage.h"
#include "save_pages.h"
#include "system_pages.h"

namespace pes::platform {

using menu::MainChoice;

namespace {
constexpr uint32_t kQuitQuestion = 19661145, kNo = 0x6C0007, kYes = 0x6C0006;   // texts of the game
}

class MenuApp::MainPage : public Page {
 public:
  // `settings`: with the list "Settings" open, below a page of it.
  MainPage(MenuApp& app, bool settings, uint32_t now) : app_(app), settings_(settings) {
    again(now);
    settings_ = settings;
  }

  // The original comes back to its first page, and from a page of its settings to the first row of their list.
  void again(uint32_t now) override {
    if (std::exchange(asked_, false)) return;
    const bool saved = app_.last_saved().has_value();
    menu_.emplace([saved](const MainChoice& c) { return saved || c.kind != MainChoice::Kind::mode_from || c.from != MainChoice::From::automatic_save; });
    const bool list = std::exchange(settings_, false), icon = std::exchange(left_, false);
    if (list || icon) {
      const auto page = menu_->page();
      menu_->set_focus(size_t(std::find_if(page.begin(), page.end(), [](const MainChoice* c) { return c->id == menu::kSettings; }) - page.begin()));
      if (list) menu_->confirm();
    }
    view_.emplace(*app_.lib_, *menu_, app_.o_.background, now);
  }
  void act(const MenuInput& in, uint32_t now) override {
    if (in.step && view_->move(*in.step, now)) return;   // the original looks at the other buttons only when the focus stays
    if (in.back) view_->back(now);
    if (!in.confirm) return;
    const MainChoice* taken = view_->confirm(now);
    if (!taken) return;
    if (taken->kind == MainChoice::Kind::quit) {
      asked_ = true;
      app_.pages_->ask({"", app_.pages_->text(kQuitQuestion), {{app_.pages_->text(kNo)}, {app_.pages_->text(kYes)}}}, [this](size_t answer, uint32_t) { if (answer == 1) app_.pages_->quit(); }, 0, now);
      return;
    }
    settings_ = taken->id == menu::kSystemSettings || taken->id == menu::kOptions;
    if (taken->id == menu::kSystemSettings) { open_system_settings(*app_.pages_, app_.system_settings(), now); return; }
    if (taken->id == menu::kOptions) { open_options(*app_.pages_, [this, depth = app_.pages_->depth()](uint32_t then) { settings_ = false; left_ = true; app_.pages_->close_to(depth, then); }, now); return; }
    if (taken->mode == menu::kModeMasterLeague) {
      CareerSession& s = app_.session();
      if (taken->from == MainChoice::From::beginning) {
        open_career_start(*app_.pages_, s, [this, &s, depth = app_.pages_->depth()](uint32_t then) {
          app_.pages_->close_to(depth, then);
          open_career(*app_.pages_, s, then);
        }, now);
      } else if (taken->from == MainChoice::From::save) {
        open_load_page(*app_.pages_, s, [this, &s](uint32_t then) { open_career(*app_.pages_, s, then); }, now);
      } else if (const auto slot = app_.last_saved()) {
        for (const std::string& note : s.load(*slot)) std::printf("%s\n", note.c_str());
        open_career(*app_.pages_, s, now);
      }
      return;
    }
    app_.pages_->missing(app_.pages_->text(taken->text));
  }
  ui::DrawList draw(uint32_t now, bool) const override { return view_->draw(now); }
  Behind behind() const override { return Behind::own; }
  bool bare() const override { return true; }

 private:
  MenuApp& app_;
  bool settings_, asked_ = false;   // a page of the settings, or a question, lies over this one
  bool left_ = false;               // the settings are left without their list: the focus stays on their picture
  std::optional<menu::MainMenu> menu_;
  std::optional<screens::MainMenuView> view_;
};

namespace {

vfs::Vfs mounted(const std::string& data) {
  vfs::Vfs v;
  v.mount_game(data);
  return v;
}

ui::Library with_shared_parts(const vfs::Vfs& files, const std::string& language) {
  ui::Library lib([&files](const std::string& path) { return files.read(path); }, language);
  for (const char* shared : {"cmnTexture", "cmnTexturePes", "cmnPlate", "cmnPartsPrimitive", "cmnPartsComposite"}) lib.open("common/menu/system/" + std::string(shared) + ".bin");
  return lib;
}

}  // namespace

MenuApp::MenuApp(const Options& options) : o_(options), files_(mounted(o_.data_dir)), languages_(installed_languages(o_.data_dir)) {
  if (o_.language.empty()) {
    FileStorage own(o_.saves_dir);
    const std::string chosen = read_profile(own).language;
    const bool there = std::any_of(languages_.begin(), languages_.end(), [&](const TextLanguage& l) { return l.folder == chosen; });
    o_.language = there ? chosen : "eng";
  }
  begin(false, 0);
}

// The program's first page, with everything in the language of now.
void MenuApp::begin(bool settings, uint32_t now) {
  pages_.reset();
  career_.reset();
  lib_.emplace(with_shared_parts(files_, o_.language));
  pages_.emplace(*lib_);
  pages_->open(std::make_shared<MainPage>(*this, settings, now));
}

SystemSettings MenuApp::system_settings() {
  return {languages_, [this](const std::string& folder) { to_language_ = folder; }};
}

// The pages hold words, letters and pictures of the old language, so they are made again; the user stays at the page the choice comes back to.
void MenuApp::change_language(uint32_t now) {
  FileStorage own(o_.saves_dir);
  o_.language = *std::exchange(to_language_, std::nullopt);
  Profile p = read_profile(own);
  p.language = o_.language;
  write_profile(own, p);
  begin(true, now);
  open_system_settings(*pages_, system_settings(), now);
  open_language_settings(*pages_, system_settings(), now);
}

MenuApp::~MenuApp() = default;

CareerSession& MenuApp::session() {
  if (!career_) {
    career_ = std::make_unique<CareerSession>(o_.data_dir, o_.saves_dir, o_.language);
    if (o_.chance) career_->chance(*o_.chance);
  }
  return *career_;
}

// "Continue": the save written last, whether by the user or by the career itself.
std::optional<int> MenuApp::last_saved() {
  FileStorage files(o_.saves_dir);
  std::optional<int> slot;
  int64_t newest = 0;
  for (const auto& e : ml::list_slots(files))
    for (const auto& f : e.files)
      if (f.which == ml::SlotFile::Current && f.info && (!slot || f.info->saved_at > newest)) { slot = e.slot; newest = f.info->saved_at; }
  return slot;
}

bool MenuApp::act(const MenuInput& in, uint32_t now) {
  try {
    pages_->act(in, now);
    if (to_language_) change_language(now);
  } catch (const std::exception& e) {   // a career that cannot go on or be loaded stands as it was
    pages_->notice(e.what());
  }
  return !pages_->over();
}

std::string MenuApp::title() const { return pages_->notice().empty() ? "PES 2021" : "PES 2021 - " + pages_->notice(); }

}  // namespace pes::platform
