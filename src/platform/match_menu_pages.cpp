#include "match_menu_pages.h"

#include <array>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "screens/match_settings_view.h"
#include "screens/strip_view.h"

namespace pes::platform {
namespace {

using menu::MatchPlace;
using menu::MatchRules;
using screens::MatchSettingsView;

constexpr uint32_t kReturn = 0x6C0029, kRulesTitle = 1638491, kPlaceTitle = 19661332, kStripTitle = 19661331, kSides[] = {6946829, 6946830};   // texts of the game

// Rows with a word each that left and right change; `Settings` says what they are.
template <typename Settings>
class SettingsPage : public Page {
 public:
  using Row = typename Settings::Row;
  SettingsPage(Pages& pages, Settings& settings, MatchSettingsView::Kind kind, uint32_t title, uint32_t now)
      : pages_(pages), settings_(settings), view_(pages.lib(), kind, pages.text(title), rows(), now) { over_rows(); }

  void act(const MenuInput& in, uint32_t now) override {
    if (in.back) { pages_.close(now); return; }
    if (!in.step) return;
    if (!view_.move(*in.step, now)) {
      const int by = in.step->direction == ui::Direction::right ? 1 : in.step->direction == ui::Direction::left ? -1 : 0;
      if (!by) return;
      pages_.own_sound(kValue);
      settings_.turn(Row(view_.focus()), by);
      view_.rows(rows(), now);
    }
    over_rows();
  }
  ui::DrawList draw(uint32_t now, bool covered) const override { return view_.draw(now, nullptr, covered); }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kReturnButton, pages_.text(kReturn)}}; }
  Behind behind() const override { return Behind::moving; }

 private:
  static bool locked(const MatchRules& r, MatchRules::Row row) { return r.locked(row); }
  static bool locked(const MatchPlace& p, MatchPlace::Row row) { return p.locked(row); }
  static const std::string& named(const MatchRules& r, size_t choice) { return r.balls()[choice].name; }
  static const std::string& named(const MatchPlace& p, size_t choice) { return p.grounds()[choice].name; }

  std::vector<MatchSettingsView::Row> rows() const {
    const auto text = [this](uint32_t n) { return pages_.text(n); };
    std::vector<MatchSettingsView::Row> out;
    for (size_t i = 0; i < Settings::kRows; ++i) {
      const Row row = Row(i);
      const size_t choice = settings_.get(row);
      const menu::SettingWord word = settings_.word(row, choice);
      out.push_back({words(Settings::name(row), text), word.text ? words(word, text) : named(settings_, choice), locked(settings_, row)});
    }
    return out;
  }
  void over_rows();

  Pages& pages_;
  Settings& settings_;
  MatchSettingsView view_;
};

template <>
void SettingsPage<MatchRules>::over_rows() {
  const Row row = Row(view_.focus());
  if (row == MatchRules::ball) view_.picture(settings_.ball_id(), settings_.get(row) + 1, settings_.choices(row));
  else view_.help(pages_.text(MatchRules::help(row)));
}

template <>
void SettingsPage<MatchPlace>::over_rows() {
  view_.picture(settings_.settings().ground, settings_.get(MatchPlace::ground) + 1, settings_.choices(MatchPlace::ground));
  std::array<MatchPlace::Look, 5> looks;
  for (size_t i = 0; i < looks.size(); ++i) looks[i] = settings_.look(MatchPlace::Sign(i));
  view_.signs(looks);
}

// 0x140AAAFD0. Left and right go round the strips of a side.
class StripPage : public Page {
 public:
  StripPage(Pages& pages, menu::MatchStrips& strips, uint32_t now)
      : pages_(pages), strips_(strips), view_(pages.lib(), pages.text(kStripTitle), {pages.text(kSides[0]), pages.text(kSides[1])}, sides(), now) {}

  void act(const MenuInput& in, uint32_t now) override {
    if (in.back) { pages_.close(now); return; }
    if (!in.step || view_.move(*in.step, now)) return;
    const size_t k = view_.focus(), n = strips_.lists[k].size();
    const size_t by = in.step->direction == ui::Direction::right ? 1 : in.step->direction == ui::Direction::left ? n - 1 : 0;
    strips_.chosen[k] = (strips_.chosen[k] + by) % n;
    view_.sides(sides(), now);
  }
  ui::DrawList draw(uint32_t now, bool) const override { return view_.draw(now); }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kReturnButton, pages_.text(kReturn)}}; }
  Behind behind() const override { return Behind::moving; }

 private:
  screens::StripView::Sides sides() const {
    screens::StripView::Sides out;
    for (size_t k = 0; k < out.size(); ++k) out[k] = {strips_.lists[k][strips_.chosen[k]].first, strips_.chosen[k] + 1, strips_.lists[k].size()};
    return out;
  }

  Pages& pages_;
  menu::MatchStrips& strips_;
  screens::StripView view_;
};

}  // namespace

void open_match_rules(Pages& pages, MatchRules& rules, uint32_t now) {
  pages.open(std::make_shared<SettingsPage<MatchRules>>(pages, rules, MatchSettingsView::Kind::rules, kRulesTitle, now));
}

void open_match_place(Pages& pages, MatchPlace& place, uint32_t now) {
  place.opens();
  pages.open(std::make_shared<SettingsPage<MatchPlace>>(pages, place, MatchSettingsView::Kind::place, kPlaceTitle, now));
}

void open_match_strips(Pages& pages, menu::MatchStrips& strips, uint32_t now) { pages.open(std::make_shared<StripPage>(pages, strips, now)); }

}  // namespace pes::platform
