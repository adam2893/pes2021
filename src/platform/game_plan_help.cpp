// The help of "Game Plan" in the place of its page, and the explanations that show the pages themselves, on a plan of their own.
#include <algorithm>
#include <optional>
#include <utility>

#include "game_plan_desk.h"
#include "ui/focus.h"

namespace pes::platform {
namespace {

namespace help = menu::plan_help;
using View = screens::GamePlanView;
using Guide = View::Guide;
using Bright = screens::PlanTutorialView::Bright;
using Desk = std::shared_ptr<PlanDesk>;
using ui::Direction;

class HelpPage : public PlanPage {
 public:
  HelpPage(Desk desk, size_t line, uint32_t now) : PlanPage(desk, "", now), way_{{line, {}}} { pitch_ = false; show(now); }

  bool explains() const override { return false; }
  void act(const MenuInput& in, uint32_t now) override {
    if (in.back) {
      if (way_.size() == 1) { d_->pages.close(now); return; }
      way_.pop_back();
      show(now);
    } else if (const auto lines = shown(); !line().list()) {
      const bool down = in.step && in.step->direction == Direction::down, up = in.step && in.step->direction == Direction::up;
      if (!(down ? here().at.first + View::kHelpLines < length_ : up && here().at.first > 0)) return;
      here().at.first += down ? 1 : size_t(-1);
      show(now);
    } else if (in.step) {
      if (here().at.move(*in.step, lines.size(), lines.size())) show(now);
    } else if (in.confirm) {
      const size_t to = lines[here().at.focus];
      if (to >= help::tutorial_presets && to <= help::tutorial_advanced) { open_explanation(d_, to, d_->pages.depth() - 1, now); return; }
      way_.push_back({to, {}});
      show(now);
    }
  }

 private:
  struct Place { size_t line; ui::ListFocus at; };            // of a list its focus, of a text its first line
  Place& here() { return way_.back(); }
  const help::Line& line() const { return help::kLines[way_.back().line]; }
  std::vector<size_t> shown() const { return line().list() ? help::lines_of(way_.back().line, d_->opponent.has_value(), d_->plan.tactics.support.switch_preset != 0) : std::vector<size_t>{}; }
  void show(uint32_t now) override {
    const help::Line& l = line();
    view_.title(d_->text(l.title));
    confirms_ = l.list();
    if (!l.list()) {
      length_ = view_.help_text(d_->text(l.text) + (l.more ? "\n" + d_->text(l.more) : ""), here().at.first);
      return;
    }
    std::vector<std::string> titles;
    for (const size_t i : shown()) titles.push_back(d_->text(help::kLines[i].title));
    view_.help_list(titles, here().at.focus, now);
  }
  std::vector<Place> way_;
  size_t length_ = 0;                                         // lines of the text
};

// 0x14090E700: the steps of an explanation. It works on a plan of its own, so nothing has to be put back.
class ExplanationPage : public Page {
 public:
  ExplanationPage(const PlanDesk& desk, size_t line, size_t back_to, std::function<void(uint32_t)> then, uint32_t now)
      : d_(std::make_shared<PlanDesk>(desk)), steps_(help::steps_of(line)), step_(steps_.first), back_to_(back_to), then_(std::move(then)), words_(d_->pages.lib(), d_->board()) {
    d_->explanation = d_->text(help::kLines[line].title);
    d_->icons = View::Icons::position;
    enter(now);
  }
  void act(const MenuInput& in, uint32_t now) override {
    const auto sideways = in.step && (in.step->direction == Direction::left || in.step->direction == Direction::right);
    switch (step_) {
      case kSwitchPreset:
        if (sideways) page_->act({.step = in.step}, now);
        if (!d_->plan.tactics.support.switch_preset) return;
        break;
      case kTurnPreset:
        if (!in.step || sideways) return;
        page_->act({.step = in.step}, now);
        break;
      case kFluid:
        if (sideways) page_->act({.step = in.step}, now);
        if (!d_->tactic().fluid()) return;
        break;
      case kTurnFormation:
        if (!in.flick) return;
        page_->act({.flick = in.flick}, now);
        break;
      default:
        if (!in.confirm) return;
    }
    if (step_ == steps_.last) {
      const auto then = then_;   // this page is gone when it closes
      d_->pages.close_to(back_to_, now);
      if (then) then(now);
      return;
    }
    ++step_;
    enter(now);
  }
  ui::DrawList draw(uint32_t now, bool) const override {
    ui::DrawList out = page_->draw(now, false), dark = words_.draw(now);
    out.insert(out.end(), std::make_move_iterator(dark.begin()), std::make_move_iterator(dark.end()));
    return out;
  }
  Behind behind() const override { return Behind::moving; }

 private:
  enum Step : size_t { kSupport = 3, kSwitchPreset = 4, kPresets = 6, kTurnPreset = 7, kTactics = 12, kFluid = 14, kShowFormations = 16, kTurnFormation = 17, kLastPresets = 21, kTeamSheet = 22, kAdvanced = 25, kHugSideline = 26, kMore = 27 };

  void enter(uint32_t now) {
    const bool waits = step_ == kSwitchPreset || step_ == kTurnPreset || step_ == kFluid;
    d_->guide = waits ? Guide::waits : step_ > kTurnPreset && step_ < kTactics ? Guide::past : step_ >= kTeamSheet ? Guide::none : Guide::rests;
    std::optional<Bright> bright;
    switch (step_) {
      case 0:
        page_ = explained_page(d_, Explained::support_tile, now);
        bright = Bright::below;
        break;
      case kSupport: {
        auto& s = d_->plan.tactics.support;
        s.switch_preset = s.change_preset = 0, d_->block = d_->formation = 0;
        page_ = explained_page(d_, Explained::support, now);
        bright = Bright::below;
        break;
      }
      case kPresets:
        page_ = explained_page(d_, Explained::tactics_tile, now);
        bright = Bright::pitch_and_below;
        break;
      case kTactics:
        d_->tactic().set_fluid(false), d_->formation = 0;
        page_ = explained_page(d_, Explained::tactics, now);
        break;
      case 9: case kShowFormations: bright = Bright::pitch_and_below; break;
      case kTeamSheet: page_ = team_sheet_page(d_, now), bright = Bright::nothing; break;
      case kAdvanced:
        for (size_t o = 0; o < kExamples.size(); ++o) ml::plan::set_instruction(d_->plan, d_->block, o, kExamples[o]);
        page_ = explained_page(d_, Explained::advanced, now), bright = Bright::nothing;
        break;
      case kHugSideline: bright = Bright::moving_picture_and_below; break;
      case kLastPresets: case kMore: bright = Bright::nothing; break;
      default: break;
    }
    page_->again(now);
    struct Press { uint32_t button, does; };
    const Press p = step_ == kSwitchPreset || step_ == kFluid ? Press{6750223, 1638720} : step_ == kTurnPreset ? Press{6750347, 1638720} : step_ == kTurnFormation ? Press{6750326, 4063264} : Press{6750226, 7078028};   // 0x14090E220
    words_.show(d_->text(help::kStepTexts[step_]) + "\n\n" + d_->text(p.button) + " " + d_->text(p.does), bright);
  }

  static constexpr std::array<uint8_t, 4> kExamples{1, 6, 11, 0};   // "Hug the Sideline" first (0x14090DEB0)
  Desk d_;
  const help::Steps steps_;
  size_t step_;
  const size_t back_to_;                                      // so many pages are left at the end
  const std::function<void(uint32_t)> then_;
  std::shared_ptr<PlanPage> page_;
  screens::PlanTutorialView words_;
};

}  // namespace

void open_plan_help(Desk desk, size_t line, uint32_t now) {
  Pages& pages = desk->pages;
  pages.open(std::make_shared<HelpPage>(std::move(desk), line, now));
}
void open_explanation(const Desk& desk, size_t line, size_t back_to, uint32_t now, std::function<void(uint32_t)> then) {
  desk->pages.open(std::make_shared<ExplanationPage>(*desk, line, back_to, std::move(then), now));
}
void open_explained(const Desk& desk, Profile::PlanOnce what, size_t line, std::function<void(uint32_t)> open, uint32_t now) {
  if (!desk->to_come(what)) { open(now); return; }
  desk->seen(what);
  open_explanation(desk, line, desk->pages.depth(), now, std::move(open));
}

}  // namespace pes::platform
