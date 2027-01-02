#include "choices_page.h"

#include <memory>
#include <utility>

#include "screens/settings_view.h"

namespace pes::platform {
namespace {

using screens::SettingsView;
constexpr uint32_t kConfirm = 0x6C0023, kReturn = 0x6C0029, kOk = 0x6C0019, kUpdate = 1638937;   // texts of the game

class ChoicesPage : public Page {
 public:
  ChoicesPage(Pages& pages, ChoicePage p, uint32_t now)
      : pages_(pages), p_(std::move(p)), view_(pages.lib(), {pages.text(p_.title), "", p_.next ? pages.text(kOk) : "", p_.help_lines}, rows(), now) {
    size_t at = 0;
    while (at < p_.rows.size() && locked(at)) ++at;
    view_.focus(p_.next ? p_.rows.size() : at, now);
    over_rows();
  }

  void act(const MenuInput& in, uint32_t now) override {
    if (in.back) { pages_.close(now); return; }
    const size_t row = view_.focus();
    if (in.step) {
      if (view_.move(*in.step, now)) { over_rows(); return; }
      const int by = in.step->direction == ui::Direction::right ? 1 : in.step->direction == ui::Direction::left ? -1 : 0;
      if (!by || on_button() || !p_.rows[row].turn) return;
      pages_.own_sound(kValue);
      p_.rows[row].turn(by);
      again(now);
    } else if (in.confirm && on_button()) {
      p_.next(now);
    } else if (in.confirm && p_.rows[row].opens) {
      p_.rows[row].opens(now);
    }
  }
  void again(uint32_t now) override {
    view_.rows(rows(), now);
    over_rows();
  }
  ui::DrawList draw(uint32_t now, bool covered) const override { return view_.draw(now, nullptr, covered); }
  std::vector<ui::ButtonHint> hints() const override {
    std::vector<ui::ButtonHint> out;
    if (on_button()) out.push_back({ui::kConfirmButton, pages_.text(kConfirm)});
    else if (p_.rows[view_.focus()].opens) out.push_back({ui::kConfirmButton, pages_.text(kUpdate)});
    out.push_back({ui::kReturnButton, pages_.text(kReturn)});
    return out;
  }

 private:
  bool on_button() const { return view_.focus() == p_.rows.size(); }
  bool locked(size_t row) const { return p_.rows[row].locked && p_.rows[row].locked(); }
  void over_rows() { view_.help(pages_.text(on_button() ? p_.button_help : p_.rows[view_.focus()].help())); }
  std::vector<SettingsView::Row> rows() const {
    std::vector<SettingsView::Row> out;
    for (size_t i = 0; i < p_.rows.size(); ++i)
      out.push_back({pages_.text(p_.rows[i].name), p_.rows[i].value(), p_.rows[i].opens ? SettingsView::Row::Kind::page : SettingsView::Row::Kind::choice, locked(i)});
    return out;
  }

  Pages& pages_;
  ChoicePage p_;
  SettingsView view_;
};

}  // namespace

void open_choices(Pages& pages, ChoicePage page, uint32_t now) { pages.open(std::make_shared<ChoicesPage>(pages, std::move(page), now)); }

}  // namespace pes::platform
