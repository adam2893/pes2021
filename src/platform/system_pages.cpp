#include "system_pages.h"

#include <algorithm>
#include <memory>
#include <optional>
#include <utility>

#include "setting_pages.h"
#include "submenu_page.h"

namespace pes::platform {
namespace {

using menu::SettingPage;

// Texts of the game; the rows as the flow files Option/SysSettings/Menu and TopMenu/TopMenuOptionSub name them.
constexpr uint32_t kSystemSettings = 60948493, kThemeSettings = 19661448, kLanguageSettings = 589824, kInGameText = 589835, kInGameTextTitle = 64880708, kOptions = 7864576;
constexpr SettingPage kSystemPages[] = {SettingPage::cameras, SettingPage::match_screen, SettingPage::audio, SettingPage::game_speed, SettingPage::brightness,
                                        SettingPage::video, SettingPage::vibration, SettingPage::official};   // between the themes and the languages
// "Help" (05_xb1help) leads to TopMenu/TopMenu; it is a program of its own on that console.
enum OptionRow : size_t { presets, soundtrack, com_record, credits, help, data_version, save };
constexpr uint32_t kOptionRows[] = {4521985, 19661380, 43254035, 458758, 7077936, 19661384, 196612};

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
  open_submenu(pages, kInGameTextTitle, names(pages, s.languages), is.value_or(0), [&pages, s](size_t row, uint32_t then) {
    const std::string folder = s.languages[row].folder;
    if (folder != pages.lib().language()) s.speak(folder); else pages.close(then);
  }, SubmenuLook{.ticked = is.value_or(s.languages.size())}, now);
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
  open_submenu(pages, kSystemSettings, std::move(rows), languages ? last : 0, [&pages, s, last](size_t row, uint32_t then) {
    if (row == 0) open_themes(pages, s.user.values, s.club, then);
    else if (row == last) open_languages(pages, s, then);
    else open_setting_page(pages, s.user.values, kSystemPages[row - 1], then);
  }, SubmenuLook{.marked = [&values] { return values.theme_seen ? std::nullopt : std::optional<size_t>(0); }}, now);
  if (languages) open_languages(pages, s, now);
}

void open_options(Pages& pages, const UserSettings& user, std::function<void(uint32_t now)> leave, uint32_t now) {
  std::vector<std::string> rows;
  for (const uint32_t r : kOptionRows) rows.push_back(pages.text(r));
  open_submenu(pages, kOptions, std::move(rows), 0, [&pages, user, leave = std::move(leave)](size_t row, uint32_t then) {
    switch (OptionRow(row)) {
      case presets: open_presets(pages, user, then); break;
      case soundtrack: open_soundtrack(pages, user, then); break;
      case com_record: open_com_record(pages, then); break;
      case credits: open_credits(pages, user, then); break;
      case help: leave(then); break;
      case data_version: open_data_version(pages, then); break;
      case save: ask_to_save(pages, user, then); break;
    }
  }, SubmenuLook{}, now);
}

void open_first_languages(Pages& pages, const std::vector<TextLanguage>& languages, std::function<void(const std::string&, uint32_t)> taken, uint32_t now) {
  open_submenu(pages, kInGameTextTitle, names(pages, languages), spoken(pages, languages).value_or(0),
                                        [languages, taken = std::move(taken)](size_t row, uint32_t then) { taken(languages[row].folder, then); }, SubmenuLook{.returns = false}, now);
}

}  // namespace pes::platform
