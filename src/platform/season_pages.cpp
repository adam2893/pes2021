#include "season_pages.h"

#include <memory>
#include <optional>
#include <utility>

#include "screens/promotion_view.h"

namespace pes::platform {
namespace {

// Texts of the game.
constexpr uint32_t kConfirm = 0x6C0023, kOk = 0x6C0019;
constexpr uint32_t kUnderway = 18088009, kQuest = 18088010, kPromoted = 18088011, kSerious = 18088012, kRelegated = 36044805, kTwoYears = 1901135;

class PromotionPage : public Page {
 public:
  using Divisions = std::array<screens::PromotionView::Division, 2>;
  PromotionPage(Pages& pages, Divisions divisions, std::function<void(uint32_t)> done, uint32_t now)
      : pages_(pages), divisions_(std::move(divisions)), view_(std::in_place, pages.lib(), divisions_, now), done_(std::move(done)) {}

  void act(const MenuInput& in, uint32_t now) override {
    over_ = view_->over(now);
    if (!over_ || !in.confirm) return;
    const auto done = done_;   // closing ends this page
    pages_.close(now);
    done(now);
  }
  ui::DrawList draw(uint32_t now, bool) const override { return view_->draw(now); }
  std::vector<ui::ButtonHint> hints() const override {
    return over_ ? std::vector<ui::ButtonHint>{{ui::kConfirmButton, pages_.text(kConfirm)}} : std::vector<ui::ButtonHint>{};
  }
  void arrives(uint32_t at) override {
    view_.emplace(pages_.lib(), divisions_, at);
    pages_.sound(kDivisionsChange, at + screens::PromotionView::kWaits);   // 0x140AFEC80
  }   // the clubs change places from then on

 private:
  Pages& pages_;
  Divisions divisions_;
  std::optional<screens::PromotionView> view_;
  std::function<void(uint32_t)> done_;
  bool over_ = false;   // they have changed places
};

// Only the background, under a window.
class BlankPage : public Page {
 public:
  void act(const MenuInput&, uint32_t) override {}
  ui::DrawList draw(uint32_t, bool) const override { return {}; }
};

std::string season_text(const CareerSession& s, const ml::view::SeasonTurn& turn) {   // 0x140B0E1B0
  const std::string first = std::to_string(turn.next.first);
  std::string out = s.names.text(kUnderway, {turn.next.two ? s.names.text(kTwoYears, {first, std::to_string(turn.next.first + 1)}) : first});
  if (turn.outlook == ml::view::Outlook::none) return out;
  const std::string league = s.names.competition(turn.league);
  if (turn.outlook == ml::view::Outlook::promoted) return out + "\n" + s.names.text(kPromoted, {league}) + "\n" + s.names.text(kSerious, {});
  return out + "\n" + s.names.text(kRelegated, {league}) + "\n" + s.names.text(kQuest, {});
}

}  // namespace

void open_season_turn(Pages& pages, const CareerSession& session, const CareerScreens& contents, const ml::view::SeasonTurn& turn, std::function<void(uint32_t)> done, uint32_t now) {
  const auto underway = [&pages, text = season_text(session, turn), done = std::move(done)](uint32_t then) {
    const size_t below = pages.depth();
    pages.open(std::make_shared<BlankPage>());
    pages.ask({"", text, {{pages.text(kOk)}}}, [&pages, below, done](size_t, uint32_t after) { pages.close_to(below, after); done(after); }, std::nullopt, then);
  };
  if (!turn.exchange) { underway(now); return; }
  const auto side = [&](int league, const std::vector<uint32_t>& teams) {
    screens::PromotionView::Division d{session.names.competition_picture(league), {}};
    for (const uint32_t t : teams) d.teams.push_back({ml::view::team_id(t), contents.club(t)});
    return d;
  };
  pages.open(std::make_shared<PromotionPage>(pages, PromotionPage::Divisions{side(turn.exchange->upper, turn.exchange->down), side(turn.exchange->lower, turn.exchange->up)}, underway, now));
}

}  // namespace pes::platform
