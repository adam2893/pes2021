#include "schedule_page.h"

#include <optional>

#include "round_pages.h"

namespace pes::platform {
namespace {

constexpr uint32_t kConfirm = 0x6C0023, kReturn = 0x6C0029;   // texts of the game

class SchedulePage : public Page {
 public:
  SchedulePage(Pages& pages, const CareerSession& session, const CareerScreens& contents)
      : pages_(pages), s_(session), contents_(contents), season_(ml::view::season_schedule(session.career.world, session.tables.competitions)), view_(pages.lib(), contents.schedule(season_), today()) { opponent(); }

  void act(const MenuInput& in, uint32_t now) override {
    if (moved(in, now)) { opponent(); return; }
    if (in.back) { pages_.close(now); return; }
    if (in.confirm && match()) open_fixtures(pages_, s_, contents_, ml::view::round_view(s_.career.world, match()->match));
  }
  ui::DrawList draw(uint32_t now, bool) const override { return view_.draw(now); }
  std::vector<ui::ButtonHint> hints() const override {
    std::vector<ui::ButtonHint> out{{ui::kReturnButton, pages_.text(kReturn)}};
    if (match()) out.insert(out.begin(), {ui::kConfirmButton, pages_.text(kConfirm)});
    return out;
  }

 private:
  bool moved(const MenuInput& in, uint32_t now) {
    using enum ui::Direction;
    if (view_.hold(in.down[size_t(up)], in.down[size_t(down)], now)) return true;
    return in.step && (in.step->direction == left || in.step->direction == right) && view_.month(in.step->direction == right);
  }
  const std::optional<ml::view::MatchView>& match() const { return season_.at(view_.focus()).match; }
  size_t today() const {
    const ml::view::Day day = ml::view::day_of(s_.career.world.date);
    for (size_t i = 0; i < season_.size(); ++i) if (season_[i].day == day) return i;
    return 0;
  }
  void opponent() { view_.opponent(match() ? std::optional(contents_.opponent(*match())) : std::nullopt); }

  Pages& pages_;
  const CareerSession& s_;
  const CareerScreens& contents_;
  std::vector<ml::view::ScheduleDayView> season_;
  screens::ScheduleView view_;
};

}  // namespace

void open_schedule(Pages& pages, const CareerSession& session, const CareerScreens& contents) {
  pages.open(std::make_shared<SchedulePage>(pages, session, contents));
  pages.play(session.music_of_next_match());
}

}  // namespace pes::platform
