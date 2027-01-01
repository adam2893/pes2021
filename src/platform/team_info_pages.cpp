#include "team_info_pages.h"

#include <array>
#include <memory>
#include <utility>

#include "club_pages.h"
#include "game_plan_desk.h"
#include "game_plan_pages.h"
#include "ml/game_plan.h"
#include "screens/manager_info_view.h"
#include "squad_page.h"
#include "wheel_page.h"

namespace pes::platform {
namespace {

using View = screens::ManagerInfoView;

// Texts of the game.
constexpr uint32_t kGamePlan = 1048613, kSquadList = 3932234, kManagerInfo = 1639016, kPlayerRecords = 1704242;
constexpr uint32_t kFluid = 36700662, kOn = 7077902, kOff = 7077903, kReturn = 0x6C0029, kTurnFormation = 4063264;
constexpr std::array<uint32_t, 2> kTactics{36700343, 36700344};

View::Tactic tactic_of(const CareerSession& s, const pes::team::TacticBlock& b, uint32_t title) {
  View::Tactic t{.title = s.names.text(title), .fluid_words = s.names.text(kFluid, {s.names.text(b.fluid() ? kOn : kOff)}), .fluid = b.fluid(), .words = instruction_words(s.names, b)};
  t.support_range = b.slider(0), t.defensive_line = b.slider(2), t.compactness = b.slider(3);
  for (size_t f = 0; f < (t.fluid ? t.formations.size() : 1); ++f) {
    t.formations[f].name = ml::plan::formation_text(b, f);
    for (size_t i = 0; i < 11; ++i) t.formations[f].men[i] = {b.position(f, i), {float(b.place(f, i)[0]), float(b.place(f, i)[1])}};
  }
  return t;
}

class ManagerInfoPage : public Page {
 public:
  ManagerInfoPage(Pages& pages, View view) : pages_(pages), view_(std::move(view)) {}
  void act(const MenuInput& in, uint32_t now) override {
    if (in.back) pages_.close(now);
    else if (in.turn) view_.turn();
    else if (in.flick) view_.turn_formation(in.flick, now);
  }
  ui::DrawList draw(uint32_t now, bool) const override { return view_.draw(now); }
  std::vector<ui::ButtonHint> hints() const override {
    std::vector<ui::ButtonHint> out{{ui::kReturnButton, pages_.text(kReturn)}};
    if (view_.fluid()) out.push_back({ui::kRightStick, pages_.text(kTurnFormation)});
    return out;
  }

 private:
  Pages& pages_;
  View view_;
};

}  // namespace

void open_manager_info(Pages& pages, const CareerSession& s, const CareerScreens& contents, uint32_t team, uint32_t) {
  const ml::Team& club = *s.career.world.team_of(team);
  const auto& blocks = club.tactics.blocks;
  pages.open(std::make_shared<ManagerInfoPage>(pages, View(pages.lib(), contents.manager(pages.lib(), club.coach), {tactic_of(s, blocks[0], kTactics[0]), tactic_of(s, blocks[1], kTactics[1])})));
}

void open_team_information(Pages& pages, CareerSession& session, const CareerScreens& contents, uint32_t now) {
  const auto taken = [&pages, &session, &contents](uint32_t club, uint32_t at) {
    pages.ask({contents.club(club), "", {{pages.text(kGamePlan)}, {pages.text(kSquadList)}, {pages.text(kManagerInfo)}, {pages.text(kPlayerRecords)}}},
              [&pages, &session, &contents, club](size_t row, uint32_t then) {
                switch (row) {
                  case 0: open_team_plan(pages, session, contents, club, then); return;
                  case 1: open_team_list(pages, session, contents, club, then); return;
                  case 2: open_manager_info(pages, session, contents, club, then); return;
                  case 3: open_player_records(pages, session, contents, club); return;
                  default: return;   // "return"
                }
              }, 4, at);
  };
  open_club_wheel(pages, session, contents, {.nations = true, .taken = taken}, now);
}

}  // namespace pes::platform
