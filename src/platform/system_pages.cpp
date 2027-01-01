#include "system_pages.h"

#include <algorithm>
#include <memory>
#include <optional>
#include <utility>

#include "screens/submenu_view.h"
#include "setting_pages.h"

namespace pes::platform {
namespace {

using menu::SettingPage;

// Texts of the game; the rows as the flow files Option/SysSettings/Menu and TopMenu/TopMenuOptionSub name them.
constexpr uint32_t kConfirm = 0x6C0023, kReturn = 0x6C0029;
constexpr uint32_t kSystemSettings = 60948493, kThemeSettings = 19661448, kLanguageSettings = 589824, kInGameText = 589835, kInGameTextTitle = 64880708, kOptions = 7864576;
constexpr SettingPage kSystemPages[] = {SettingPage::cameras, SettingPage::match_screen, SettingPage::audio, SettingPage::game_speed, SettingPage::brightness,
                                        SettingPage::video, SettingPage::vibration, SettingPage::official};   // between the themes and the languages
// "Help" (05_xb1help) leads to TopMenu/TopMenu; it is a program of its own on that console.
enum OptionRow : size_t { presets, soundtrack, com_record, credits, help, data_version, save };
constexpr uint32_t kOptionRows[] = {4521985, 19661380, 43254035, 458758, 7077936, 19661384, 196612};

class ListPage : public Page {
 public:
  using Taken = std::function<void(size_t row, uint32_t now)>;
  struct Look { std::optional<size_t> ticked = {}; std::function<std::optional<size_t>()> marked = {}; bool returns = true; };
  ListPage(Pages& pages, uint32_t title, std::vector<std::string> rows, size_t focus, Taken taken, Look look, uint32_t now)
      : pages_(pages), title_(title), rows_(std::move(rows)), taken_(std::move(taken)), look_(std::move(look)) { show(focus, now); }

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step && view_->move(*in.step, now)) return;
    if (in.back && look_.returns) pages_.close(now);
    else if (in.confirm) taken_(view_->focus(), now);
  }
  void again(uint32_t now) override { if (look_.marked) show(view_->focus(), now); }
  ui::DrawList draw(uint32_t now, bool covered) const override { return view_->draw(now, nullptr, covered); }
  std::vector<ui::ButtonHint> hints() const override {
    std::vector<ui::ButtonHint> all{{ui::kConfirmButton, pages_.text(kConfirm)}};
    if (look_.returns) all.push_back({ui::kReturnButton, pages_.text(kReturn)});
    return all;
  }

 private:
  void show(size_t focus, uint32_t now) { view_.emplace(pages_.lib(), pages_.text(title_), rows_, look_.ticked, focus, now, look_.marked ? look_.marked() : std::nullopt); }

  Pages& pages_;
  uint32_t title_;
  std::vector<std::string> rows_;
  Taken taken_;
  Look look_;
  std::optional<screens::SubmenuView> view_;
};

std::vector<std::string> names(const Pages& pages, const std::vector<TextLanguage>& languages) {
  std::vector<std::string> out;
  for (const TextLanguage& l : languages) out.push_back(pages.text(l.name));
  return out;
}
std::optional<size_t> spoken(Pages& pages, const std::vector<TextLanguage>& languages) {   // none of them, if the program was started with another one
  const auto is = std::find_if(languages.begin(), languages.end(), [&](const TextLanguage& l) { return l.folder == pages.lib().language(); });
  return is == languages.end() ? std::nullopt : std::optional(size_t(is - languages.begin()));
}

void open_languages(Pages& pages, const SettingsMenu& s, uint32_t now) {
  if (s.languages.empty()) { pages.missing(pages.text(kInGameText)); return; }
  const auto is = spoken(pages, s.languages);
  pages.open(std::make_shared<ListPage>(pages, kInGameTextTitle, names(pages, s.languages), is.value_or(0), [&pages, s](size_t row, uint32_t then) {
    const std::string folder = s.languages[row].folder;
    if (folder != pages.lib().language()) s.speak(folder); else pages.close(then);
  }, ListPage::Look{.ticked = is.value_or(s.languages.size())}, now));
}

}  // namespace

// Where one language is spoken, "Language Settings" is the list of the written ones; the original's page of both kinds is left out then, as there.
void open_system_settings(Pages& pages, SettingsMenu s, uint32_t now, bool languages) {
  std::vector<std::string> rows{pages.text(kThemeSettings)};
  for (const SettingPage p : kSystemPages) rows.push_back(pages.text(menu::info(p).title));
  rows.push_back(pages.text(kLanguageSettings));
  const size_t last = rows.size() - 1;
  menu::SystemSettings& values = s.user.values;
  open_saving(pages, s.user);
  pages.open(std::make_shared<ListPage>(pages, kSystemSettings, std::move(rows), languages ? last : 0, [&pages, s, last](size_t row, uint32_t then) {
    if (row == 0) open_themes(pages, s.user.values, s.club, then);
    else if (row == last) open_languages(pages, s, then);
    else open_setting_page(pages, s.user.values, kSystemPages[row - 1], then);
  }, ListPage::Look{.marked = [&values] { return values.theme_seen ? std::nullopt : std::optional<size_t>(0); }}, now));
  if (languages) open_languages(pages, s, now);
}

void open_options(Pages& pages, const UserSettings& user, std::function<void(uint32_t now)> leave, uint32_t now) {
  std::vector<std::string> rows;
  for (const uint32_t r : kOptionRows) rows.push_back(pages.text(r));
  pages.open(std::make_shared<ListPage>(pages, kOptions, std::move(rows), 0, [&pages, user, leave = std::move(leave)](size_t row, uint32_t then) {
    switch (OptionRow(row)) {
      case presets: open_presets(pages, user, then); break;
      case soundtrack: open_soundtrack(pages, user, then); break;
      case com_record: open_com_record(pages, then); break;
      case credits: open_credits(pages, user, then); break;
      case help: leave(then); break;
      case data_version: open_data_version(pages, then); break;
      case save: ask_to_save(pages, user, then); break;
    }
  }, ListPage::Look{}, now));
}

void open_first_languages(Pages& pages, const std::vector<TextLanguage>& languages, std::function<void(const std::string&, uint32_t)> taken, uint32_t now) {
  pages.open(std::make_shared<ListPage>(pages, kInGameTextTitle, names(pages, languages), spoken(pages, languages).value_or(0),
                                        [languages, taken = std::move(taken)](size_t row, uint32_t then) { taken(languages[row].folder, then); }, ListPage::Look{.returns = false}, now));
}

}  // namespace pes::platform
