#include "menu_app.h"

#include <algorithm>
#include <cstdio>
#include <exception>
#include <iterator>
#include <set>
#include <utility>

#include "career_pages.h"
#include "career_start_pages.h"
#include "competition_start_pages.h"
#include "file_storage.h"
#include "friendly_pages.h"
#include "ml/save_slots.h"
#include "mode_page.h"
#include "save_pages.h"
#include "system_pages.h"
#include "pc/career_names.h"

namespace pes::platform {

using menu::MainChoice;

namespace {
constexpr uint32_t kQuitQuestion = 19661145, kNo = 0x6C0007, kYes = 0x6C0006;   // texts of the game
// Of the original's four notices (0x140AB00E0, 0x1401C9930) the first stands until a match has been played. The third follows, about the strips to import in "Edit".
// Not followed: the second, about the theme (when it is due is not read and it was not seen), and the fourth, of the mode that needs the server.
constexpr screens::MainMenuView::Notice kWelcome{0, menu::kLocalMatch, 60948761, 13107593, 13107596}, kImport{menu::kSettings, menu::kEdit, 0, 0, 13107597};

// The modes that are begun, continued and loaded.
using Kind = CareerSession::Kind;
constexpr std::pair<uint8_t, Kind> kGames[] = {{menu::kModeMasterLeague, Kind::career}, {menu::kModeLeague, Kind::league}, {menu::kModeCup, Kind::cup}};
ml::SlotFiles slots_of(FileStorage& files, Kind kind) { return {files, kind == Kind::league ? ml::kLeagueFiles : kind == Kind::cup ? ml::kCupFiles : ""}; }
}

class MenuApp::MainPage : public Page {
 public:
  // `settings`: below a page of the settings, so with "Settings" in focus.
  MainPage(MenuApp& app, bool settings, uint32_t now)
      : app_(app), menu_([this](const MainChoice& c) { return menu::can_be_taken(c, continues_.contains(c.mode)); }) {
    const auto page = menu_.page();
    if (settings) menu_.set_focus(size_t(std::find_if(page.begin(), page.end(), [](const MainChoice* c) { return c->id == menu::kSettings; }) - page.begin()));
    again(now);
  }

  // The original comes back to its first page, with the picture in focus that the user went in by.
  void again(uint32_t now) override {
    if (std::exchange(asked_, false)) return;
    while (menu_.back()) {}
    continues_.clear();
    FileStorage files(app_.o_.saves_dir);
    for (const auto& [mode, kind] : kGames) {
      auto slots = slots_of(files, kind);
      if (ml::newest_slot(slots)) continues_.insert(mode);
    }
    screens::Background background = app_.o_.background;
    background.pictures = menu::kThemes[app_.settings_.theme].pictures;
    view_.emplace(*app_.lib_, menu_, background, now, !app_.o_.title ? std::nullopt : std::optional(app_.has_played() ? kImport : kWelcome));
  }
  void act(const MenuInput& in, uint32_t now) override {
    Pages& pages = *app_.pages_;
    if (in.step) pages.own_sound(menu_.in_submenu() ? kSubmenuMoved : kMenuMoved);
    if (in.step && view_->move(*in.step, now)) return;   // the original looks at the other buttons only when the focus stays
    if (in.back) pages.own_sound(kSubmenuLeft);
    if (in.back) view_->back(now);
    if (!in.confirm) return;
    pages.own_sound(kSubmenuOpened);
    const MainChoice* taken = view_->confirm(now);
    if (!taken) return;
    pages.own_sound(kChosen);
    if (taken->kind == MainChoice::Kind::quit) {
      asked_ = true;
      app_.pages_->ask({"", app_.pages_->text(kQuitQuestion), {{app_.pages_->text(kNo)}, {app_.pages_->text(kYes)}}}, [this](size_t answer, uint32_t) { if (answer == 1) app_.pages_->quit(); }, 0, now);
      return;
    }
    if (taken->id == menu::kSystemSettings) { open_system_settings(*app_.pages_, app_.settings_menu(), now); return; }
    if (taken->id == menu::kOptions) { open_options(*app_.pages_, app_.user(), [this, depth = app_.pages_->depth()](uint32_t then) { app_.pages_->close_to(depth, then); }, now); return; }
    if (menu::needs_server(*taken)) {
      open_unreachable(*app_.pages_, [this, depth = app_.pages_->depth()](uint32_t then) { app_.pages_->close_to(depth, then); }, now);
      return;
    }
    const auto game = std::find_if(std::begin(kGames), std::end(kGames), [&](const auto& g) { return g.first == taken->mode && taken->kind == MainChoice::Kind::mode_from; });
    if (game != std::end(kGames)) {
      const Kind kind = game->second;
      CareerSession& s = app_.session();
      const auto goes_on = [this, &s, kind](uint32_t then) {
        if (kind == Kind::career) open_career(*app_.pages_, s, app_.settings_menu(), then);
        else open_competition_mode(*app_.pages_, s, app_.settings_menu(), then);
      };
      if (taken->from == MainChoice::From::beginning) {
        const auto begun = [this, goes_on, depth = app_.pages_->depth()](uint32_t then) { app_.pages_->close_to(depth, then); goes_on(then); };
        if (kind == Kind::career) open_career_start(*app_.pages_, s, begun, now);
        else open_competition_start(*app_.pages_, s, app_.user(), kind, begun, now);
      } else if (taken->from == MainChoice::From::save) {
        open_load_page(*app_.pages_, s, kind, goes_on, now);
      } else if (const auto slot = ml::newest_slot(s.slots(kind))) {
        for (const std::string& note : s.load(*slot, ml::SlotFile::Current, nullptr, kind)) std::printf("%s\n", note.c_str());
        goes_on(now);
      }
      return;
    }
    if (taken->id == menu::kLocalMatch || taken->id == menu::kEuropeanMatch || taken->id == menu::kRandomSelection) {
      using Kind = LocalMatch::Kind;
      open_local_match(*app_.pages_, app_.session(), {app_.settings_menu(), [this, depth = app_.pages_->depth()](uint32_t then) { app_.pages_->close_to(depth, then); }, taken->id == menu::kEuropeanMatch ? Kind::european : taken->id == menu::kRandomSelection ? Kind::random_selection : Kind::ordinary}, app_.live_update_asked_, now);
      return;
    }
    app_.pages_->missing(app_.pages_->text(taken->text));
  }
  ui::DrawList draw(uint32_t now, bool) const override { return view_->draw(now); }
  Behind behind() const override { return Behind::own; }
  bool bare() const override { return true; }

 private:
  MenuApp& app_;
  bool asked_ = false;   // a question lies over this one
  std::set<uint8_t> continues_;   // the modes with a save for "Continue"
  menu::MainMenu menu_;
  std::optional<screens::MainMenuView> view_;
};

namespace {

vfs::Vfs mounted(const std::string& data) {
  vfs::Vfs v;
  v.mount_game(data);
  return v;
}

ui::Library with_shared_parts(const vfs::Vfs& files, const std::string& language, const std::function<void(const std::string&)>& tell) {
  ui::Library lib([&files](const std::string& path) { return files.read(path); }, language,
                  ui::Library::Mods{[&files](const std::string& path) { return files.from_mod(path); }, [&files](const std::string& path) { return files.read_game(path); },
                                    [tell](const std::string& sentence) { if (tell) tell(sentence); }});
  for (const char* shared : {"cmnTexture", "cmnTexturePes", "cmnPlate", "cmnPartsPrimitive", "cmnPartsComposite"}) lib.open("common/menu/system/" + std::string(shared) + ".bin");
  return lib;
}

}  // namespace

MenuApp::MenuApp(const Options& options) : o_(options), files_(mounted(o_.data_dir)), mods_(vfs::mount_mods(files_, o_.mods_dir)), languages_(installed_languages(o_.data_dir)) {
  FileStorage own(o_.saves_dir);
  const Profile profile = read_profile(own);
  settings_ = profile.settings;
  if (o_.language.empty()) {
    const bool there = std::any_of(languages_.begin(), languages_.end(), [&](const TextLanguage& l) { return l.folder == profile.language; });
    o_.language = there ? profile.language : "eng";
  }
  begin(o_.title ? From::title : From::menu, 0);
  if (o_.sound) try {
    sound_ = std::make_unique<MenuSound>(files_, read_sound_tables(o_.data_dir + "/../PES2021.exe"), *o_.sound);
    for (const std::string& f : sound_->failed()) std::printf("no sound from %s\n", f.c_str());
  } catch (const std::exception& e) {   // the menus go on without
    std::printf("no sound: %s\n", e.what());
  }
}

// The pages from a place on, with everything in the language of now.
void MenuApp::begin(From from, uint32_t now) {
  pages_.reset();
  career_.reset();
  lib_.emplace(with_shared_parts(files_, o_.language, o_.tell_of_mod_file));
  pages_.emplace(*lib_);
  switch (from) {
    case From::title: open_title(*pages_, start(), o_.background, now); break;
    case From::questions: open_questions(*pages_, start(), o_.background, now); break;
    case From::menu: open_menu(false, now); break;
    case From::languages:
      open_menu(true, now);
      open_system_settings(*pages_, settings_menu(), now, true);
      break;
  }
}

void MenuApp::open_menu(bool settings, uint32_t now) {
  pages_->open(std::make_shared<MainPage>(*this, settings, now));
  pages_->play(kSongsOfMenus);   // 0x140AAFE10
}

bool MenuApp::has_played() const {
  FileStorage own(o_.saves_dir);
  return !read_profile(own).matches.places.empty();
}

UserSettings MenuApp::user() {
  return {settings_, [this] {
    FileStorage own(o_.saves_dir);
    Profile p = read_profile(own);   // other pages keep things of theirs in it
    p.settings = settings_;
    write_profile(own, p);
  }, [this](const std::string& path) { return files_.read(path); }};
}

SettingsMenu MenuApp::settings_menu() {
  return {user(), languages_, [this](const std::string& folder) { to_language_ = folder; }, [this, names = std::shared_ptr<CareerNames>()](uint32_t team) mutable {
    if (!names) names = std::make_shared<CareerNames>(files_, o_.language);
    return names->team(team << 14);
  }};
}

Start MenuApp::start() {
  return {user(), languages_, [this](const std::string& folder) { to_language_ = folder; }, [this](uint32_t now) {
    pages_->close_to(0, now);
    pages_->stand_before(nullptr);
    open_menu(false, now);
  }};
}

// The pages hold words, letters and pictures of the old language, so they are made again; the user stays at the list of languages, as in the original, or
// goes on with the questions of the first start.
void MenuApp::change_language(uint32_t now) {
  FileStorage own(o_.saves_dir);
  o_.language = *std::exchange(to_language_, std::nullopt);
  Profile p = read_profile(own);
  p.language = o_.language;
  write_profile(own, p);
  begin(o_.title && !settings_.started ? From::questions : From::languages, now);
}

MenuApp::~MenuApp() = default;

CareerSession& MenuApp::session() {
  if (!career_) {
    career_ = std::make_unique<CareerSession>(o_.data_dir, o_.saves_dir, o_.language, o_.mods_dir);
    if (o_.chance) career_->chance(*o_.chance);
  }
  return *career_;
}

bool MenuApp::act(const MenuInput& in, uint32_t now) {
  try {
    pages_->act(in, now);
    if (to_language_) change_language(now);
  } catch (const std::exception& e) {   // a career that cannot go on or be loaded stands as it was
    pages_->notice(e.what());
  }
  asked_ = pages_->take_sounds(now);
  if (sound_) {
    sound_->follow(settings_);
    if (const auto one = pages_->take_song()) sound_->play_song(one->id, one->fade_ms);
    sound_->step(asked_, pages_->music(), now);
    if (const auto* song = sound_->begun()) pages_->name_song(song->title, song->artist, now);
  }
  return !pages_->over();
}

std::string MenuApp::title() const { return pages_->notice().empty() ? "PES 2021" : "PES 2021 - " + pages_->notice(); }

}  // namespace pes::platform
