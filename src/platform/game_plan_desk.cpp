#include "game_plan_desk.h"

#include <algorithm>
#include <iterator>
#include <utility>

#include "screens/player_parts.h"
#include "ui/shared_parts.h"

namespace pes::platform {
namespace {

namespace view = ml::view;
using View = screens::GamePlanView;

constexpr uint32_t kConfirm = 0x6C0023, kReturn = 0x6C0029, kSwitchIcons = 4063263, kTurnFormation = 4063264, kHeatMap = 3932273;
constexpr uint32_t kPresetTactics = 1048622, kPresetTacticsOne = 1048630;
constexpr std::array<uint32_t, 3> kFormations{1114133, 1114134, 1114135};           // at the kick-off, with the ball, without it
// The seven instructions, by flag: the word for 0 and for 1.
constexpr std::array<std::array<uint32_t, 2>, 7> kInstructions{{{3997812, 3997782}, {1573022, 1573021}, {3997814, 1704070}, {3997815, 3997816}, {3997820, 3997774}, {721151, 3997814}, {3997822, 3997754}}};

}  // namespace

PlanDesk::PlanDesk(Pages& p, CareerSession& s, const CareerScreens& c, uint32_t team, bool look_only)
    : pages(p), session(s), contents(c), look(look_only), stored(*s.career.world.team_of(team)), plan(stored), below(p.depth()), profile_(read_profile(s.files)) {
  for (const uint32_t player : plan.roster) cards_.push_back(view::player_card(world(), s.tables, player));
}

std::optional<size_t> PlanDesk::starter(uint8_t man) const {
  for (size_t s = 0; s < 11; ++s) if (plan.slots[s] == man && card(man)) return s;
  return {};
}
std::vector<size_t> PlanDesk::list() const {
  std::vector<size_t> out;
  for (size_t s = 11; s < plan.slots.size(); ++s) if (card(plan.slots[s])) out.push_back(s);
  return out;
}
int PlanDesk::position_of(size_t slot) const {
  if (slot < 11) return tactic().position(formation, slot);
  const auto* c = card(plan.slots[slot]);
  return c ? int(c->player.position) : 0;
}

View::Club PlanDesk::club() const { return {view::team_id(plan.handle), contents.club(plan.handle), contents.manager(pages.lib(), plan.coach).name}; }

View::Man PlanDesk::man(uint8_t man, int position, int rated_at) const {
  const auto* c = card(man);
  if (!c) return {};
  return {.name = session.names.listed_player(world(), c->player.player), .picture = screens::player_picture(pages.lib(), c->player.id), .position = position, .rating = rating_at(man, rated_at),
          .condition = c->player.condition, .stamina = c->player.stamina / 100.0};
}

View::Pitch PlanDesk::pitch(const pes::team::TacticBlock& b) const {
  View::Pitch p;
  for (size_t s = 0; s < 11; ++s) {
    p.men[s] = man(plan.slots[s], b.position(formation, s), b.position(formation, s));
    p.places[s] = {float(b.place(formation, s)[0]), float(b.place(formation, s)[1])};
  }
  p.formation = ml::plan::formation_text(b, formation);
  p.captain = starter(plan.captain);
  if (b.fluid()) p.fluid = View::Pitch::Fluid{explanation.empty() ? formation_name(formation) : std::string(), formation};   // measured: an explanation shows the points without the name
  return p;
}

std::vector<View::Man> PlanDesk::bench(size_t first) const {
  std::vector<View::Man> out;
  const auto slots = list();
  for (size_t i = first; i < std::min(slots.size(), first + View::kBench); ++i) out.push_back(man(plan.slots[slots[i]], position_of(slots[i]), position_of(slots[i])));
  return out;
}

std::array<std::string, 7> instruction_words(const CareerNames& names, const pes::team::TacticBlock& b) {
  std::array<std::string, 7> out;
  for (size_t i = 0; i < out.size(); ++i) out[i] = names.text(kInstructions[i][b.flag(i) != 0]);
  return out;
}

View::Judged PlanDesk::judged(uint8_t man, int position) const {
  const auto* c = card(man);
  if (!c) return {};
  View::Judged j;
  j.name = std::to_string(stored.national ? world().players[c->player.player].nation_shirt : world().players[c->player.player].shirt) + "  " + session.names.listed_player(world(), c->player.player);
  j.picture = screens::player_picture(pages.lib(), c->player.id);
  j.position = position, j.rating = rating_at(man, position);
  j.stamina = c->player.stamina / 100.0;
  const auto corners = view::ability_graph(session.tables.development, c->player);
  for (size_t i = 0; i < corners.size(); ++i) j.graph[i] = corners[i] / 100.0;
  return j;
}

std::string PlanDesk::tactics_title() const {
  return plan.tactics.support.switch_preset ? session.names.text(kPresetTacticsOne, {std::to_string(block + 1), text(kPresets[block])}) : text(kPresetTactics);
}
std::string PlanDesk::formation_name(size_t f) const { return text(kFormations[f]); }

void PlanDesk::turn_formation(int by) { if (tactic().fluid()) formation = (formation + size_t(by + 3)) % 3; }   // 0x14090F960

void PlanDesk::show_opponent(uint32_t now) {
  const auto match = view::calendar_view(world()).match;
  if (match && (match->home == plan.handle || match->away == plan.handle)) show_opponent(match->home == plan.handle ? match->away : match->home, match->home == plan.handle, now);
}
void PlanDesk::show_opponent(uint32_t team, bool home, uint32_t now) {
  const PlanDesk other(pages, session, contents, team, true);
  side = home ? screens::Board::left : screens::Board::right;
  opponent.emplace(pages.lib(), other.club(), "", now, home ? screens::Board::right : screens::Board::left);
  opponent->pitch(other.pitch(other.tactic()));
  opponent->bench(other.bench());
}
ui::DrawList PlanDesk::beside(ui::DrawList page, uint32_t now) const {
  if (!opponent) return page;
  ui::DrawList out = opponent->draw(now);
  out.insert(out.end(), std::make_move_iterator(page.begin()), std::make_move_iterator(page.end()));
  return out;
}

void PlanDesk::seen(Profile::PlanOnce what) {
  profile_ = read_profile(session.files);
  profile_.plan_seen |= what;
  write_profile(session.files, profile_);
}

void PlanDesk::leave(uint32_t now) {
  if (!look && (plan.tactics != stored.tactics || plan.slots != stored.slots || plan.captain != stored.captain) && ml::set_game_plan(session.career.world, plan)) session.unsaved = true;
  pages.close_to(below, now);
}

PlanPage::PlanPage(std::shared_ptr<PlanDesk> desk, const std::string& title, uint32_t now) : d_(std::move(desk)), view_(d_->pages.lib(), d_->club(), d_->explanation.empty() ? title : d_->explanation, now, d_->board()) {
  if (d_->look) switches_ = heat_ = false;
}

void PlanPage::explain(Pages&, uint32_t now) { open_plan_help(d_, topic_, now); }

bool PlanPage::common(const MenuInput& in, uint32_t now) {
  if (!pitch_) return false;
  if (in.trigger && switches_) {
    d_->turn_icons();
    show(now);
  } else if (in.flick && turns_ && d_->tactic().fluid()) {
    d_->turn_formation(in.flick);
    show(now);
  } else if (in.stick_pressed && heat_) {
    d_->pages.missing(d_->text(kHeatMap));   // needs the team spirit (register UI-P26)
  } else {
    return false;
  }
  return true;
}

std::vector<ui::ButtonHint> PlanPage::hints() const {
  std::vector<ui::ButtonHint> out;
  if (confirms_) out.push_back({ui::kConfirmButton, d_->text(kConfirm)});
  out.push_back({ui::kReturnButton, d_->text(kReturn)});
  if (!pitch_) return out;
  if (switches_) out.push_back({ui::kLeftTrigger, d_->text(kSwitchIcons), ui::kRightTrigger});
  if (turns_ && d_->tactic().fluid()) out.push_back({ui::kRightStick, d_->text(kTurnFormation)});
  if (heat_) out.push_back({ui::kRightStickPressed, d_->text(kHeatMap)});
  return out;
}

}  // namespace pes::platform
