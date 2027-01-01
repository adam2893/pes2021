#include "system_pages.h"

#include <algorithm>
#include <memory>
#include <optional>
#include <utility>

#include "screens/submenu_view.h"

namespace pes::platform {
namespace {

// Texts of the game; the rows as the flow files Option/SysSettings/Menu and TopMenu/TopMenuOptionSub name them.
constexpr uint32_t kConfirm = 0x6C0023, kReturn = 0x6C0029;
constexpr uint32_t kSystemSettings = 60948493, kLanguageSettings = 589824, kInGameText = 589835, kInGameTextTitle = 64880708, kOptions = 7864576;
constexpr uint32_t kSystemRows[] = {19661448, 3211317, 3211274, 393217, 3211280, 3211314, 3211315, 3211312, 3211316, kLanguageSettings};
constexpr uint32_t kHelp = 7077936;   // TopMenu/TopMenuOptionSub: "05_xb1help" leads to TopMenu/TopMenu; it is a program of its own on that console
constexpr uint32_t kOptionRows[] = {4521985, 19661380, 43254035, 458758, kHelp, 19661384, 196612};

class ListPage : public Page {
 public:
  using Taken = std::function<void(size_t row, uint32_t now)>;
  ListPage(Pages& pages, uint32_t title, std::vector<std::string> rows, std::optional<size_t> ticked, size_t focus, Taken taken, uint32_t now)
      : pages_(pages), taken_(std::move(taken)), view_(pages.lib(), pages.text(title), std::move(rows), ticked, focus, now) {}

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step && view_.move(*in.step, now)) return;
    if (in.back) pages_.close(now);
    else if (in.confirm) taken_(view_.focus(), now);
  }
  ui::DrawList draw(uint32_t now, bool covered) const override { return view_.draw(now, nullptr, covered); }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kConfirmButton, pages_.text(kConfirm)}, {ui::kReturnButton, pages_.text(kReturn)}}; }

 private:
  Pages& pages_;
  Taken taken_;
  screens::SubmenuView view_;
};

// A list of texts, where one row opens a page and the others are not there yet.
template <size_t N>
void open_rows(Pages& pages, uint32_t title, const uint32_t (&rows)[N], uint32_t known, std::function<void(uint32_t now)> opens, uint32_t now, bool been = false) {   // been: the user comes back from that row
  std::vector<std::string> names;
  for (const uint32_t r : rows) names.push_back(pages.text(r));
  const size_t focus = been ? size_t(std::find(std::begin(rows), std::end(rows), known) - std::begin(rows)) : 0;
  pages.open(std::make_shared<ListPage>(pages, title, std::move(names), std::nullopt, focus, [&pages, &rows, known, opens = std::move(opens)](size_t row, uint32_t then) {
    if (rows[row] == known) opens(then);
    else pages.missing(pages.text(rows[row]));
  }, now));
}

void open_languages(Pages& pages, const SystemSettings& s, uint32_t now) {
  if (s.languages.empty()) { pages.missing(pages.text(kInGameText)); return; }
  std::vector<std::string> names;
  for (const TextLanguage& l : s.languages) names.push_back(pages.text(l.name));
  const auto is = std::find_if(s.languages.begin(), s.languages.end(), [&](const TextLanguage& l) { return l.folder == pages.lib().language(); });
  const size_t now_used = size_t(is - s.languages.begin());   // none of them, if the program was started with another one
  pages.open(std::make_shared<ListPage>(pages, kInGameTextTitle, std::move(names), now_used, now_used < s.languages.size() ? now_used : 0, [&pages, s](size_t row, uint32_t then) {
    const std::string folder = s.languages[row].folder;
    if (folder != pages.lib().language()) s.speak(folder); else pages.close(then);
  }, now));
}

}  // namespace

// Where one language is spoken, "Language Settings" is the list of the written ones; the original's page of both kinds is left out then, as there.
void open_system_settings(Pages& pages, SystemSettings s, uint32_t now, bool languages) {
  const auto opens = [&pages, s = std::move(s)](uint32_t then) { open_languages(pages, s, then); };
  open_rows(pages, kSystemSettings, kSystemRows, kLanguageSettings, opens, now, languages);
  if (languages) opens(now);
}

void open_options(Pages& pages, std::function<void(uint32_t now)> leave, uint32_t now) { open_rows(pages, kOptions, kOptionRows, kHelp, std::move(leave), now); }

}  // namespace pes::platform
