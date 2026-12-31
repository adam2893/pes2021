#include "menu_app.h"

#include <cstdio>
#include <exception>

#include "career_pages.h"
#include "career_start_pages.h"
#include "save_pages.h"

namespace pes::platform {

using menu::MainChoice;

class MenuApp::MainPage : public Page {
 public:
  MainPage(MenuApp& app, uint32_t now) : app_(app) { again(now); }

  // The original comes back to its first page.
  void again(uint32_t now) override {
    const bool saved = app_.last_saved().has_value();
    menu_.emplace([saved](const MainChoice& c) { return saved || c.kind != MainChoice::Kind::mode_from || c.from != MainChoice::From::automatic_save; });
    view_.emplace(app_.lib_, *menu_, app_.o_.background, now);
  }
  void act(const MenuInput& in, uint32_t now) override {
    if (in.step && view_->move(*in.step, now)) return;   // the original looks at the other buttons only when the focus stays
    if (in.back) view_->back(now);
    if (!in.confirm) return;
    const MainChoice* taken = view_->confirm(now);
    if (!taken) return;
    if (taken->kind == MainChoice::Kind::quit) { app_.pages_.quit(); return; }
    if (taken->mode == menu::kModeMasterLeague) {
      CareerSession& s = app_.session();
      if (taken->from == MainChoice::From::beginning) {
        open_career_start(app_.pages_, s, [this, &s, depth = app_.pages_.depth()](uint32_t then) {
          app_.pages_.close_to(depth, then);
          open_career(app_.pages_, s, then);
        }, now);
      } else if (taken->from == MainChoice::From::save) {
        open_load_page(app_.pages_, s, [this, &s](uint32_t then) { open_career(app_.pages_, s, then); }, now);
      } else if (const auto slot = app_.last_saved()) {
        for (const std::string& note : s.load(*slot)) std::printf("%s\n", note.c_str());
        open_career(app_.pages_, s, now);
      }
      return;
    }
    app_.pages_.missing(app_.pages_.text(taken->text));
  }
  ui::DrawList draw(uint32_t now, bool) const override { return view_->draw(now); }
  Behind behind() const override { return Behind::own; }

 private:
  MenuApp& app_;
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

MenuApp::MenuApp(const Options& options) : o_(options), files_(mounted(o_.data_dir)), lib_(with_shared_parts(files_, o_.language)), pages_(lib_) {
  pages_.open(std::make_shared<MainPage>(*this, 0));
}

MenuApp::~MenuApp() = default;

CareerSession& MenuApp::session() {
  if (!career_) {
    career_ = std::make_unique<CareerSession>(o_.data_dir, o_.saves_dir, o_.language);
    if (o_.chance) career_->chance(*o_.chance);
  }
  return *career_;
}

// The original keeps an automatic save beside those the user makes. This program has none yet: the newest of the user's stands for it (UI-P11).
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
    pages_.act(in, now);
  } catch (const std::exception& e) {   // a career that cannot go on or be loaded stands as it was
    pages_.notice(e.what());
  }
  return !pages_.over();
}

std::string MenuApp::title() const { return pages_.notice().empty() ? "PES 2021" : "PES 2021 - " + pages_.notice(); }

}  // namespace pes::platform
