// The original's menus as a program without a window: the main menu, and behind it the career. Buttons and the time go in, pictures come out, so that
// a test can operate it as a person does.
#pragma once
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "career_session.h"
#include "menu_pages.h"
#include "menu_sound.h"
#include "profile.h"
#include "screens/main_menu_view.h"
#include "start_pages.h"
#include "system_pages.h"

namespace pes::platform {

class MenuApp {
 public:
  struct Options {
    std::string data_dir, saves_dir;       // the game's Data folder; the careers of this program (the typed commands use the same)
    std::string language;                  // folder of the game's texts; empty: the one the user chose in the settings, at first "eng"
    screens::Background background;        // the pictures are those of the theme the user has chosen
    std::optional<uint32_t> chance;        // for tests: what everything left to chance in a career comes from
    std::string mods_dir;                  // the folder of the user's mods (vfs/mods.h); empty or not there: none
    std::function<void(const std::string&)> tell_of_mod_file;   // a sentence about a file of a mod that cannot be used as it is
    bool title = false;                    // begins with the title, and with the questions of a first start; otherwise with the main menu
    std::optional<uint32_t> sound;         // the menus are to be heard (sound()); the order of the songs comes from this number
  };
  // Throws std::runtime_error when the game's files cannot be used.
  explicit MenuApp(const Options& options);
  ~MenuApp();

  bool act(const MenuInput& in, uint32_t now);   // false: the user has left the program
  ui::DrawList draw(uint32_t now) const { return pages_->draw(now); }
  bool types() const { return pages_->types(); }
  std::string title() const;
  size_t depth() const { return pages_->depth(); }           // pages that lie on each other; 1: the main menu alone
  const vfs::ModSet& mods() const { return mods_; }
  // What the pages asked for with the last call of act, by the original's numbers, whether or not it is played.
  const std::vector<int>& asked_sounds() const { return asked_; }
  int music() const { return pages_->music(); }
  MenuSound* sound() const { return sound_.get(); }          // null without Options::sound, or when the game's sound files cannot be used
  CareerSession* career() const { return career_.get(); }   // null until one has been asked for

 private:
  class MainPage;
  CareerSession& session();
  enum class From : uint8_t { title, questions, menu, languages };   // languages: of the system settings, over the main menu
  void begin(From from, uint32_t now);
  void open_menu(bool settings, uint32_t now);
  UserSettings user();
  bool has_played() const;             // a match outside a career
  SettingsMenu settings_menu();
  Start start();
  void change_language(uint32_t now);

  Options o_;
  vfs::Vfs files_;
  vfs::ModSet mods_;
  std::vector<TextLanguage> languages_;       // whose texts are installed
  menu::SystemSettings settings_;
  bool live_update_asked_ = false;            // before a local match, since the program began
  std::optional<std::string> to_language_;    // chosen on a page just now
  std::optional<ui::Library> lib_;
  std::optional<Pages> pages_;
  std::unique_ptr<CareerSession> career_;
  std::unique_ptr<MenuSound> sound_;
  std::vector<int> asked_;
};

}  // namespace pes::platform
