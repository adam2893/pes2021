#include "match_demonstration.h"

#include <algorithm>
#include <exception>

#include "match/setup_teams.h"
#include "match/setup_traits.h"
#include "match_scene.h"
#include "practice.h"

namespace pes::platform {
namespace {

constexpr uint32_t kPicturesASecond = 60;   // MenuWindow::act

class DemonstrationPage : public Page {
 public:
  DemonstrationPage(Pages& pages, const CareerSession& session, const std::string& mods_dir, const match::Setup& setup, uint32_t now)
      : pages_(pages), match_(session.data, match::traits_of(man(setup, 0, 0)), static_cast<uint32_t>(setup.seed)),
        scene_(session.data, mods_dir, lineup_of(setup, [&](size_t side, const match::SetupPlayer& p) { return shown(session, setup.sides[side], p); })), begun_(now) {
    match_.place_teams(match::teams_of(setup, match_.ground().pitch), false);   // both sides by the computer
    seen_ = &scene_.of(match_, false);
  }

  void act(const MenuInput& in, uint32_t now) override {
    if (in.back) return pages_.close(now);
    const uint64_t due = uint64_t(now - begun_) * uint64_t(Practice::kRate) / kPicturesASecond;
    for (; played_ < due; ++played_) match_.frame({});
    seen_ = &scene_.of(match_, false);
  }
  void arrives(uint32_t at) override { begun_ = at; }
  ui::DrawList draw(uint32_t, bool) const override { return {}; }
  const scene::Scene* stage() const override { return seen_; }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kReturnButton, "Unfinished match demonstration: no clock, no score, no result"}}; }
  Behind behind() const override { return Behind::own; }

 private:
  static const match::SetupPlayer& man(const match::Setup& setup, size_t side, size_t place) { return setup.sides[side].squad.at(static_cast<size_t>(setup.sides[side].places.at(place))); }
  static Lineup::Man shown(const CareerSession& session, const match::SetupSide& side, const match::SetupPlayer& p) {
    const ml::Player& player = session.career.world.players.at(p.player);
    return {p.id, side.team == player.team0 ? player.shirt : player.nation_shirt, session.names.listed_player(session.career.world, p.player)};
  }

  Pages& pages_;
  Practice match_;
  MatchScene scene_;
  const scene::Scene* seen_ = nullptr;
  uint32_t begun_;
  uint64_t played_ = 0;
};

}  // namespace

void open_demonstration(Pages& pages, const CareerSession& session, const std::string& mods_dir, std::shared_ptr<const match::Setup> setup, uint32_t now) try {
  pages.open(std::make_shared<DemonstrationPage>(pages, session, mods_dir, *setup, now));
} catch (const std::exception& e) {
  pages.notice(std::string("This match cannot be shown yet: ") + e.what());
}

}  // namespace pes::platform
