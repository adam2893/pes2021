#include "setting_pages.h"

#include <algorithm>
#include <array>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "screens/brightness_view.h"
#include "screens/option_views.h"
#include "screens/settings_view.h"

namespace pes::platform {
namespace {

using menu::SettingPage;
using screens::SettingsView;

constexpr uint32_t kConfirm = 0x6C0023, kReturn = 0x6C0029, kOk = 0x6C0019;   // texts of the game
constexpr uint32_t kCameraType = 917504, kZoom = 917516, kHeight = 2293835, kAngle = 2293850, kCameraHint = 8257825;
constexpr uint32_t kDefault = 64881209, kClubTheme = 60948787;

int sideways(const MenuInput& in) {
  if (!in.step) return 0;
  return in.step->direction == ui::Direction::right ? 1 : in.step->direction == ui::Direction::left ? -1 : 0;
}

class RowsPage : public Page {
 public:
  RowsPage(Pages& pages, menu::SystemSettings& settings, SettingPage page, uint32_t now)
      : pages_(pages), settings_(settings), page_(page), info_(menu::info(page)), custom_(page == SettingPage::video && settings.get(page, menu::kGraphicsQuality) == menu::kCustomQuality),
        view_(pages.lib(), {pages.text(info_.title), info_.help ? pages.text(info_.help) : "", "", info_.help_lines}, rows(), now) {
    row_help();
  }

  void act(const MenuInput& in, uint32_t now) override {
    if (in.back) { pages_.close(now); return; }
    if (!in.step) return;
    if (view_.move(*in.step, now)) { row_help(); return; }
    const int by = sideways(in);
    if (!by) return;
    pages_.own_sound(kValue);
    const size_t row = view_.focus();
    const int value = settings_.get(page_, row), count = int(settings_.choices(page_, row, custom_).size());
    if (count) settings_.set(page_, row, uint8_t((value + by + count) % count));   // the last word is followed by the first
    else if (value + by >= 0) settings_.set(page_, row, uint8_t(value + by));      // a bar has ends
    if (page_ == SettingPage::video && row != menu::kGraphicsQuality) custom_ = true;
    view_.rows(rows(), now);
  }
  ui::DrawList draw(uint32_t now, bool covered) const override { return view_.draw(now, nullptr, covered); }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kReturnButton, pages_.text(kReturn)}}; }

 private:
  void row_help() { if (!info_.help && info_.help_lines) view_.help(pages_.text(info_.rows[view_.focus()].help)); }
  std::vector<SettingsView::Row> rows() const {
    const auto text = [this](uint32_t n) { return pages_.text(n); };
    std::vector<SettingsView::Row> out;
    for (size_t i = 0; i < info_.rows.size(); ++i) {
      const menu::Setting& s = info_.rows[i];
      const int value = settings_.get(page_, i);
      if (s.choices.empty()) out.push_back({words(s.name, text), std::to_string(value + s.shown_from), SettingsView::Row::Kind::bar, false, value, s.most});
      else out.push_back({words(s.name, text), words(s.choices[size_t(value)], text), SettingsView::Row::Kind::choice});
    }
    return out;
  }

  Pages& pages_;
  menu::SystemSettings& settings_;
  SettingPage page_;
  const menu::SettingPageInfo& info_;
  bool custom_;   // "Custom" is among the words of the graphics quality, and stays so as long as the page is open
  SettingsView view_;
};

// The camera of one kind of match: the page goes round eleven kinds; zoom, height and angle only show what the kind has.
class CameraPage : public Page {
 public:
  CameraPage(Pages& pages, menu::SystemSettings& settings, size_t row, uint32_t now)
      : pages_(pages), settings_(settings), row_(row), before_(settings.get(SettingPage::cameras, row)),
        view_(pages.lib(), {pages.text(menu::info(SettingPage::cameras).rows[row].name.text), "", "", 0}, rows(), now) {}

  void act(const MenuInput& in, uint32_t now) override {
    if (in.back) { leave(now); return; }
    const int by = sideways(in);
    if (!by) return;
    pages_.own_sound(kValue);
    const auto kinds = menu::camera_kinds();
    settings_.set(SettingPage::cameras, row_, kinds[(place() + size_t(int(kinds.size()) + by)) % kinds.size()].number);
    view_.rows(rows(), now);
  }
  ui::DrawList draw(uint32_t now, bool covered) const override { return view_.draw(now, nullptr, covered); }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kReturnButton, pages_.text(kReturn)}}; }

 private:
  size_t place() const {   // a kind outside the round: as if it were the first
    const auto kinds = menu::camera_kinds();
    const auto is = std::find_if(kinds.begin(), kinds.end(), [this](const menu::CameraKind& k) { return k.number == settings_.get(SettingPage::cameras, row_); });
    return is == kinds.end() ? 0 : size_t(is - kinds.begin());
  }
  std::vector<SettingsView::Row> rows() const {
    const menu::CameraKind& k = menu::camera_kinds()[place()];
    std::vector<SettingsView::Row> out{{pages_.text(kCameraType), pages_.text(k.name.text), SettingsView::Row::Kind::choice}};
    for (const auto& [name, value] : {std::pair{kZoom, k.zoom}, {kHeight, k.height}, {kAngle, k.angle}})
      out.push_back({pages_.text(name), value < 0 ? "-" : std::to_string(value), SettingsView::Row::Kind::bar, true, std::max<int>(value, 0), 10});
    return out;
  }
  void leave(uint32_t now) {
    if (settings_.get(SettingPage::cameras, row_) == before_) { pages_.close(now); return; }
    pages_.ask({"", pages_.text(kCameraHint), {{pages_.text(kOk)}}}, [this](size_t, uint32_t then) { pages_.close(then); }, std::nullopt, now);
  }

  Pages& pages_;
  menu::SystemSettings& settings_;
  size_t row_;
  uint8_t before_;
  SettingsView view_;
};

class CamerasPage : public Page {
 public:
  CamerasPage(Pages& pages, menu::SystemSettings& settings, uint32_t now)
      : pages_(pages), settings_(settings), view_(pages.lib(), {pages.text(menu::info(SettingPage::cameras).title), "", "", menu::info(SettingPage::cameras).help_lines}, rows(), now) { row_help(); }

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step) { if (view_.move(*in.step, now)) row_help(); }
    else if (in.back) pages_.close(now);
    else if (in.confirm) pages_.open(std::make_shared<CameraPage>(pages_, settings_, view_.focus(), now));
  }
  void again(uint32_t now) override { view_.rows(rows(), now); }
  ui::DrawList draw(uint32_t now, bool covered) const override { return view_.draw(now, nullptr, covered); }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kConfirmButton, pages_.text(kConfirm)}, {ui::kReturnButton, pages_.text(kReturn)}}; }

 private:
  void row_help() { view_.help(pages_.text(menu::info(SettingPage::cameras).rows[view_.focus()].help)); }
  std::vector<SettingsView::Row> rows() const {
    std::vector<SettingsView::Row> out;
    const auto all = menu::info(SettingPage::cameras).rows;
    for (size_t i = 0; i < all.size(); ++i) out.push_back({pages_.text(all[i].name.text), pages_.text(all[i].choices[settings_.get(SettingPage::cameras, i)].text), SettingsView::Row::Kind::page});
    return out;
  }

  Pages& pages_;
  menu::SystemSettings& settings_;
  SettingsView view_;
};

class BrightnessPage : public Page {
 public:
  BrightnessPage(Pages& pages, menu::SystemSettings& settings, std::function<void(uint32_t)> done, uint32_t now)
      : pages_(pages), settings_(settings), done_(std::move(done)), view_(pages.lib(), done_ != nullptr, values(), now) {}

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step && view_.move(*in.step, now)) return;
    if (in.back) { pages_.close(now); return; }
    const size_t row = view_.focus();
    if (row >= menu::info(SettingPage::brightness).rows.size()) {
      if (in.confirm) done_(now);
    } else if (const int value = settings_.get(SettingPage::brightness, row) + sideways(in); sideways(in) && value >= 0) {
      pages_.own_sound(kValue);
      settings_.set(SettingPage::brightness, row, uint8_t(value));
      view_.values(values(), now);
    }
  }
  ui::DrawList draw(uint32_t now, bool covered) const override { return view_.draw(now, nullptr, covered); }
  std::vector<ui::ButtonHint> hints() const override {
    if (!done_) return {{ui::kReturnButton, pages_.text(kReturn)}};
    return {{ui::kConfirmButton, pages_.text(kConfirm)}, {ui::kReturnButton, pages_.text(kReturn)}};
  }

 private:
  std::array<int, 2> values() const { return {settings_.get(SettingPage::brightness, 0), settings_.get(SettingPage::brightness, 1)}; }

  Pages& pages_;
  menu::SystemSettings& settings_;
  std::function<void(uint32_t)> done_;
  screens::BrightnessView view_;
};

class ThemesPage : public Page {
 public:
  ThemesPage(Pages& pages, menu::SystemSettings& settings, std::vector<screens::ThemeView::Row> rows, uint32_t now)
      : pages_(pages), settings_(settings), view_(pages.lib(), std::move(rows), settings.theme, now) {}

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step && view_.move(*in.step, now)) return;
    if (in.back) { pages_.close(now); return; }
    if (!in.confirm) return;
    settings_.theme = uint8_t(view_.focus());
    view_.tick(view_.focus(), now);
  }
  ui::DrawList draw(uint32_t now, bool covered) const override { return view_.draw(now, nullptr, covered); }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kConfirmButton, pages_.text(kConfirm)}, {ui::kReturnButton, pages_.text(kReturn)}}; }

 private:
  Pages& pages_;
  menu::SystemSettings& settings_;
  screens::ThemeView view_;
};

}  // namespace

void open_setting_page(Pages& pages, menu::SystemSettings& settings, SettingPage page, uint32_t now) {
  if (page == SettingPage::cameras) pages.open(std::make_shared<CamerasPage>(pages, settings, now));
  else if (page == SettingPage::brightness) pages.open(std::make_shared<BrightnessPage>(pages, settings, nullptr, now));
  else pages.open(std::make_shared<RowsPage>(pages, settings, page, now));
}

void open_first_brightness(Pages& pages, menu::SystemSettings& settings, std::function<void(uint32_t)> done, uint32_t now) {
  pages.open(std::make_shared<BrightnessPage>(pages, settings, std::move(done), now));
}

void open_themes(Pages& pages, menu::SystemSettings& settings, const std::function<std::string(uint32_t)>& name, uint32_t now) {
  std::vector<screens::ThemeView::Row> rows;
  for (const menu::Theme& t : menu::kThemes) {
    std::string text = pages.text(t.team ? kClubTheme : kDefault);
    if (const size_t at = text.find("%s"); at != std::string::npos) text.replace(at, 2, name(t.team));
    rows.push_back({std::move(text), t.team ? std::optional(t.team) : std::nullopt});
  }
  settings.theme_seen = true;
  pages.open(std::make_shared<ThemesPage>(pages, settings, std::move(rows), now));
}

}  // namespace pes::platform
