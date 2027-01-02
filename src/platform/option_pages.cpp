#include "option_pages.h"

#include <algorithm>
#include <memory>
#include <optional>
#include <utility>

#include "file_window.h"
#include "formats/playlist/playlist.h"
#include "formats/strtab/strtab.h"
#include "help_page.h"
#include "menu/credits.h"
#include "screens/command_views.h"
#include "screens/credits_view.h"
#include "screens/list_dialog_view.h"
#include "screens/option_views.h"
#include "screens/settings_view.h"
#include "text_page.h"

namespace pes::platform {
namespace {

using menu::PadSet;
using menu::PresetRow;
using screens::CommandsView;
using screens::SettingsView;

// Texts of the game.
constexpr uint32_t kConfirm = 0x6C0023, kReturn = 0x6C0029, kNo = 0x6C0007, kYes = 0x6C0006, kOk = 0x6C0019, kReset = 7078207, kProceed = 7077914;
constexpr uint32_t kSystemFile = 3473609, kSaving = 16318505, kOverwrite = 15728677;
constexpr uint32_t kUser = 4521995, kMainPreset = 4522048, kIsMain = 18219398, kEditPreset = 4522016, kPresetName = 4521987, kPresetNameHelp = 18415703, kResetSettings = 13500716;
constexpr uint32_t kMenuSongs = 3276827, kHighlightSongs = 720918, kRevert = 15990784, kPlay = 2490486, kStop = 1638990, kRecord = 43254035;
constexpr uint32_t kDataVersion = 19661384, kVersion = 32964855, kDataPack = 2949236, kAssetData = 60948788, kUnimplemented = 13500684;
constexpr menu::HelpTopic kPresetHelp{7864385, 7995444}, kSongHelp{19661380, 7995569};   // the table at 0x1427CD610

int sideways(const MenuInput& in) {
  if (!in.step) return 0;
  return in.step->direction == ui::Direction::right ? 1 : in.step->direction == ui::Direction::left ? -1 : 0;
}

// --- writing

class SavingPage : public Page {
 public:
  SavingPage(Pages& pages, UserSettings user, std::function<void(uint32_t)> done) : pages_(pages), user_(std::move(user)), done_(std::move(done)) {}
  void act(const MenuInput&, uint32_t) override {}
  void again(uint32_t now) override {
    if (written_) return;
    written_ = true;
    user_.write();
    pages_.writes(now, now + kFolderStays);
    pages_.open(std::make_shared<FileWindow>(pages_, pages_.text(kSystemFile) + "\n" + pages_.text(kSaving), now + kFileNamed, [this](uint32_t then) {
      if (done_) done_(then); else pages_.close(then);
    }, now));
  }
  ui::DrawList draw(uint32_t, bool) const override { return {}; }

 private:
  Pages& pages_;
  UserSettings user_;
  std::function<void(uint32_t)> done_;
  bool written_ = false;
};

// --- command configuration

class CommandsPage : public Page {
 public:
  CommandsPage(Pages& pages, menu::Preset& preset, bool with_ok, std::function<void(uint32_t)> done, uint32_t now)
      : pages_(pages), preset_(preset), done_(std::move(done)), with_ok_(with_ok), view_(pages.lib(), with_ok, set(), preset.cross, preset.custom, now) {}

  void act(const MenuInput& in, uint32_t now) override {
    if (view_.list_open()) { act_in_list(in, now); return; }
    if (in.step && view_.move(*in.step, now)) return;
    if (in.back) {
      if (with_ok_) pages_.close(now); else done_(now);
      return;
    }
    if (view_.focus() == CommandsView::movement) {
      if (sideways(in)) { pages_.own_sound(kValue); preset_.cross = !preset_.cross; show(now); }
    } else if (in.confirm && view_.focus() == CommandsView::ok) {
      done_(now);
    } else if (in.confirm) {
      preset_.rows[size_t(PresetRow::commands)] = uint8_t(view_.focus() - CommandsView::standard);
      show(now);
      if (view_.focus() == CommandsView::custom) view_.open_list(true, now);
    }
  }
  ui::DrawList draw(uint32_t now, bool covered) const override { return view_.draw(now, nullptr, covered); }
  std::vector<ui::ButtonHint> hints() const override {
    if (!view_.list_open() && view_.focus() == CommandsView::movement) return {{ui::kReturnButton, pages_.text(kReturn)}};
    return {{ui::kConfirmButton, pages_.text(kConfirm)}, {ui::kReturnButton, pages_.text(kReturn)}};
  }

 private:
  PadSet set() const { return PadSet(preset_.rows[size_t(PresetRow::commands)]); }
  void show(uint32_t now) { view_.values(set(), preset_.cross, preset_.custom, now); }

  // Two places are confirmed one after the other and exchange their commands (0x140AC25D0). While one waits, the other half of the set is out of reach.
  void act_in_list(const MenuInput& in, uint32_t now) {
    if (in.step && view_.move(*in.step, now)) return;
    if (in.back) {
      if (view_.taken()) view_.take(std::nullopt, now); else view_.open_list(false, now);
    } else if (in.turn && !view_.taken()) {
      view_.turn(now);
    } else if (in.confirm && !view_.taken()) {
      view_.take(view_.focus(), now);
    } else if (in.confirm) {
      const auto places = menu::pad_list_order();
      if (*view_.taken() != view_.focus()) preset_.custom.exchange(view_.defending(), places[*view_.taken()], places[view_.focus()]);
      view_.take(std::nullopt, now);
      show(now);
    }
  }

  Pages& pages_;
  menu::Preset& preset_;
  std::function<void(uint32_t)> done_;
  bool with_ok_;
  CommandsView view_;
};

class CommandTypesPage : public Page {
 public:
  CommandTypesPage(Pages& pages, menu::Preset& preset, bool with_ok, bool way_back, std::function<void(uint32_t)> done, uint32_t now)
      : pages_(pages), preset_(preset), with_ok_(with_ok), way_back_(way_back), done_(std::move(done)), view_(pages.lib(), 0, now) {}

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step && view_.move(*in.step, now)) return;
    if (in.back && way_back_) { pages_.close(now); return; }
    if (!in.confirm) return;
    menu::begin_commands(preset_, view_.focus() ? PadSet::alternate : PadSet::standard);
    pages_.open(std::make_shared<CommandsPage>(pages_, preset_, with_ok_, done_, now));
  }
  ui::DrawList draw(uint32_t now, bool covered) const override { return view_.draw(now, nullptr, covered); }
  std::vector<ui::ButtonHint> hints() const override {
    std::vector<ui::ButtonHint> all{{ui::kConfirmButton, pages_.text(kConfirm)}};
    if (way_back_) all.push_back({ui::kReturnButton, pages_.text(kReturn)});
    return all;
  }

 private:
  Pages& pages_;
  menu::Preset& preset_;
  bool with_ok_, way_back_;
  std::function<void(uint32_t)> done_;
  screens::CommandTypeView view_;
};

// --- presets

class PresetPage : public Page {
 public:
  PresetPage(Pages& pages, menu::SystemSettings& settings, size_t number, uint32_t now)
      : pages_(pages), settings_(settings), number_(number), view_(pages.lib(), {pages.text(kEditPreset), "", "", 3}, rows(), now) { row_help(); }

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step && view_.move(*in.step, now)) { row_help(); return; }
    if (in.back) { pages_.close(now); return; }
    const size_t row = view_.focus();
    if (in.y) {
      pages_.ask({"", pages_.text(kResetSettings) + "\n" + pages_.text(kProceed), {{pages_.text(kNo)}, {pages_.text(kYes)}}}, [this](size_t answer, uint32_t then) {
        if (!answer) return;
        menu::Preset fresh = menu::first_preset();
        fresh.name = preset().name;
        fresh.custom = preset().custom;
        preset() = fresh;
        show(then);
      }, 0, now);
    } else if (in.confirm && row == 0) {
      open_text(pages_, pages_.text(kPresetName), preset_name(pages_, settings_, number_), [this](std::string text, uint32_t then) {
        if (!text.empty()) preset().name = std::move(text);
        show(then);
      }, now);
    } else if (in.confirm && row == 1) {
      open_command_types(pages_, preset(), false, true, [this, depth = pages_.depth()](uint32_t then) { pages_.close_to(depth, then); }, now);
    } else if (const int by = sideways(in); by && row > 1) {
      const auto& r = menu::preset_rows()[row - 1];
      const int count = r.most + 1;
      pages_.own_sound(kValue);
      preset().rows[row - 1] = uint8_t((preset().rows[row - 1] + by + count) % count);
      show(now);
    }
  }
  void again(uint32_t now) override { show(now); }
  ui::DrawList draw(uint32_t now, bool covered) const override { return view_.draw(now, nullptr, covered); }
  const menu::HelpTopic* help() const override { return &kPresetHelp; }
  std::vector<ui::ButtonHint> hints() const override {
    std::vector<ui::ButtonHint> all;
    if (view_.focus() < 2) all.push_back({ui::kConfirmButton, pages_.text(kConfirm)});
    all.push_back({ui::kReturnButton, pages_.text(kReturn)});
    all.push_back({ui::kYButton, pages_.text(kReset)});
    return all;
  }

 private:
  menu::Preset& preset() const { return settings_.presets[number_]; }
  void row_help() {
    const auto text = [this](uint32_t n) { return pages_.text(n); };
    const size_t row = view_.focus();
    view_.help(row ? words(menu::preset_help(PresetRow(row - 1), preset().rows[row - 1]), text) : pages_.text(kPresetNameHelp));
  }
  void show(uint32_t now) {
    view_.rows(rows(), now);
    row_help();
  }
  std::vector<SettingsView::Row> rows() const {
    const auto text = [this](uint32_t n) { return pages_.text(n); };
    std::vector<SettingsView::Row> out{{pages_.text(kPresetName), preset_name(pages_, settings_, number_), SettingsView::Row::Kind::typed}};
    for (size_t i = 0; i < menu::kPresetRows; ++i) {
      const menu::Setting& r = menu::preset_rows()[i];
      out.push_back({words(r.name, text), words(r.choices[preset().rows[i]], text), i ? SettingsView::Row::Kind::choice : SettingsView::Row::Kind::page});
    }
    return out;
  }

  Pages& pages_;
  menu::SystemSettings& settings_;
  size_t number_;
  SettingsView view_;
};

class PresetListPage : public Page {
 public:
  PresetListPage(Pages& pages, menu::SystemSettings& settings, uint32_t now) : pages_(pages), settings_(settings), view_(pages.lib(), names(), settings.preset, now) {}

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step && view_.move(*in.step, now)) return;
    if (in.back) { pages_.close(now); return; }
    if (in.y && view_.focus() != settings_.preset) {
      pages_.own_sound(kPresetTaken);
      settings_.preset = uint8_t(view_.focus());
      again(now);
      std::string text = pages_.text(kIsMain);
      if (const size_t at = text.find("%s"); at != std::string::npos) text.replace(at, 2, preset_name(pages_, settings_, settings_.preset));
      pages_.ask({"", std::move(text), {{pages_.text(kOk)}}}, [](size_t, uint32_t) {}, std::nullopt, now);
    } else if (in.confirm) {
      pages_.open(std::make_shared<PresetPage>(pages_, settings_, view_.focus(), now));
    }
  }
  void again(uint32_t now) override { view_.names(names(), settings_.preset, now); }
  ui::DrawList draw(uint32_t now, bool covered) const override { return view_.draw(now, nullptr, covered); }
  std::vector<ui::ButtonHint> hints() const override {
    std::vector<ui::ButtonHint> all{{ui::kConfirmButton, pages_.text(kConfirm)}, {ui::kReturnButton, pages_.text(kReturn)}};
    if (view_.focus() != settings_.preset) all.push_back({ui::kYButton, pages_.text(kMainPreset)});
    return all;
  }

 private:
  std::vector<std::string> names() const {
    std::vector<std::string> out;
    for (size_t i = 0; i < menu::kPresets; ++i) out.push_back(preset_name(pages_, settings_, i));
    return out;
  }

  Pages& pages_;
  menu::SystemSettings& settings_;
  screens::PresetListView view_;
};

// --- songs. What is ticked is kept. The music of the menus is silent here, and one song can be listened to.

class SongsPage : public Page {
 public:
  SongsPage(Pages& pages, menu::SystemSettings& settings, playlist::Playlist songs, uint32_t now) : pages_(pages), settings_(settings), songs_(std::move(songs)) { open(now); }

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step && view_->move(*in.step, now)) {
      hint_ = view_->focus() == heard_ ? kStop : kPlay;   // 0x140CB87D0: also of a song that has been stopped
      return;
    }
    const size_t at = view_->focus();
    if (in.back) {   // 0x140B24F20
      pages_.play_song(std::nullopt, 2000);
      pages_.name_no_song();
      pages_.play(kSongsOfMenus);
      pages_.close(now);
      return;
    }
    if (in.menu && at < ids().size()) {   // 0x140CB8C40
      const bool stops = at == heard_ && plays_;
      plays_ = !stops;
      hint_ = stops ? kPlay : kStop;
      if (stops) { pages_.play_song(std::nullopt, 0); return; }
      heard_ = at;
      pages_.play_song(ids()[at], 500);
      if (const playlist::Song* s = songs_.song(ids()[at])) pages_.name_song(s->title, s->artist, now);
    } else if (in.turn) {
      list_ = 1 - list_;
      pages_.play_song(std::nullopt, 1000);   // 0x140B26D20
      heard_.reset();
      plays_ = false;
      hint_ = kPlay;
      open(now);
    } else if (in.y) {
      pages_.ask({"", pages_.text(kRevert), {{pages_.text(kNo)}, {pages_.text(kYes)}}}, [this](size_t answer, uint32_t then) {
        if (!answer) return;
        settings_.silent[list_].clear();
        view_->rows(rows(), then);
        view_->to_first(then);
      }, 0, now);
    } else if (in.confirm && view_->focus() < ids().size()) {
      const int id = ids()[view_->focus()];
      pages_.own_sound(kTicked);
      if (!settings_.silent[list_].erase(id)) settings_.silent[list_].insert(id);
      view_->rows(rows(), now);
    }
  }
  ui::DrawList draw(uint32_t now, bool covered) const override { return view_->draw(now, nullptr, covered); }
  const menu::HelpTopic* help() const override { return &kSongHelp; }
  std::vector<ui::ButtonHint> hints() const override {
    return {{ui::kMenuButton, pages_.text(hint_)}, {ui::kConfirmButton, pages_.text(kConfirm)}, {ui::kReturnButton, pages_.text(kReturn)}, {ui::kYButton, pages_.text(kReset)}};
  }

 private:
  const std::vector<int>& ids() const {
    static const std::vector<int> none;
    const auto* list = songs_.list(list_ ? "Highlight" : "Menu");
    return list ? list->ids : none;
  }
  std::vector<screens::TrackListView::Row> rows() const {
    std::vector<screens::TrackListView::Row> out;
    for (const int id : ids()) {
      const playlist::Song* s = songs_.song(id);
      out.push_back({s ? s->title : "", s ? s->artist : "", !settings_.silent[list_].contains(id)});
    }
    return out;
  }
  void open(uint32_t now) { view_.emplace(pages_.lib(), pages_.text(list_ ? kHighlightSongs : kMenuSongs), list_ + 1, 2, rows(), now); }

  Pages& pages_;
  menu::SystemSettings& settings_;
  playlist::Playlist songs_;
  size_t list_ = menu::SystemSettings::in_menus;
  std::optional<screens::TrackListView> view_;
  std::optional<size_t> heard_;   // the song played last
  bool plays_ = false;
  uint32_t hint_ = kPlay;
};

class RecordPage : public Page {
 public:
  explicit RecordPage(Pages& pages) : pages_(pages), view_(pages.lib(), pages.text(kRecord), rows(pages)) {}
  void act(const MenuInput& in, uint32_t now) override {
    if (in.step) view_.move(*in.step);
    else if (in.back) pages_.close(now);
  }
  ui::DrawList draw(uint32_t now, bool covered) const override { return view_.draw(now, nullptr, covered); }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kReturnButton, pages_.text(kReturn)}}; }

 private:
  static std::vector<screens::RecordView::Row> rows(const Pages& pages) {
    std::vector<screens::RecordView::Row> out;
    for (const menu::RecordRow& r : menu::com_record_rows()) out.push_back({pages.text(r.name), std::string(r.empty)});
    return out;
  }
  Pages& pages_;
  screens::RecordView view_;
};

class CreditsPage : public Page {
 public:
  CreditsPage(Pages& pages, const strtab::TextTable& words, uint32_t now) : pages_(pages), view_(pages.lib(), words), begins_(now + menu::kCreditWaits + uint32_t(std::size(menu::kCredits))) {}

  void act(const MenuInput& in, uint32_t now) override {
    if (now < begins_) return;   // the original takes nothing while it lays its lines out
    if (in.back || (stands_ && now >= *stands_ + menu::kCreditStays)) { pages_.close(now); return; }
    if (!stands_ && !view_.step(in.held)) stands_ = now;
  }
  ui::DrawList draw(uint32_t now, bool covered) const override { return now < begins_ ? ui::DrawList{} : view_.draw(now, nullptr, covered); }
  bool bare() const override { return true; }
  Behind behind() const override { return Behind::moving; }

 private:
  Pages& pages_;
  screens::CreditsView view_;
  uint32_t begins_;
  std::optional<uint32_t> stands_;   // since when the last block has been in its place
};

class VersionPage : public Page {
 public:
  VersionPage(Pages& pages, uint32_t now)
      : pages_(pages), view_(pages.lib(), {pages.text(kDataVersion), {{pages.text(kVersion), false, "1.01.00"}, {pages.text(kDataPack), false, "1.00"}, {pages.text(kAssetData), false, pages.text(kUnimplemented)}}}, now) {}
  void act(const MenuInput& in, uint32_t now) override { if (in.back) pages_.close(now); }
  ui::DrawList draw(uint32_t now, bool covered) const override { return view_.draw(now, nullptr, covered); }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kReturnButton, pages_.text(kReturn)}}; }

 private:
  Pages& pages_;
  screens::ListDialogView view_;   // of the game's version this program reads
};

}  // namespace

void open_saving(Pages& pages, const UserSettings& user, std::function<void(uint32_t)> done) { pages.open(std::make_shared<SavingPage>(pages, user, std::move(done))); }

void save_now(Pages& pages, const UserSettings& user, uint32_t now) {
  const auto page = std::make_shared<SavingPage>(pages, user, nullptr);
  pages.open(page);
  page->again(now);
}

void ask_to_save(Pages& pages, const UserSettings& user, uint32_t now) {
  pages.ask({"", pages.text(kSystemFile) + "\n" + pages.text(kOverwrite), {{pages.text(kNo)}, {pages.text(kYes)}}}, [&pages, user](size_t answer, uint32_t then) {
    if (answer) save_now(pages, user, then);
  }, 0, now);
}

std::string preset_name(const Pages& pages, const menu::SystemSettings& s, size_t i) {
  return s.presets[i].name.empty() ? menu::words({kUser, 0, int(i) + 1}, [&](uint32_t n) { return pages.text(n); }) : s.presets[i].name;
}

void open_preset(Pages& pages, menu::SystemSettings& settings, size_t number, uint32_t now) { pages.open(std::make_shared<PresetPage>(pages, settings, number, now)); }

void open_presets(Pages& pages, const UserSettings& user, uint32_t now) {
  open_saving(pages, user);
  pages.open(std::make_shared<PresetListPage>(pages, user.values, now));
}

void open_soundtrack(Pages& pages, const UserSettings& user, uint32_t now) {
  const auto bytes = user.read("common/sound/menu/playlist/Playlist.xml");
  auto songs = playlist::parse({reinterpret_cast<const char*>(bytes.data()), bytes.size()});
  open_saving(pages, user);
  pages.open(std::make_shared<SongsPage>(pages, user.values, std::move(songs), now));
  pages.play(kSilence);
}

void open_com_record(Pages& pages, uint32_t) { pages.open(std::make_shared<RecordPage>(pages)); }

void open_credits(Pages& pages, const UserSettings& user, uint32_t now) {
  const auto bytes = user.read(pages.lib().language() + "/string/staff_list.str");
  strtab::TextTable words;
  words.add(bytes.data(), bytes.size());
  pages.open(std::make_shared<CreditsPage>(pages, words, now));
}

void open_data_version(Pages& pages, uint32_t now) { pages.open(std::make_shared<VersionPage>(pages, now)); }

void open_command_types(Pages& pages, menu::Preset& preset, bool with_ok, bool way_back, std::function<void(uint32_t)> done, uint32_t now) {
  pages.open(std::make_shared<CommandTypesPage>(pages, preset, with_ok, way_back, std::move(done), now));
}

}  // namespace pes::platform
