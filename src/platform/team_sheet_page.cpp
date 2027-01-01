// The pages of "Game Plan" on which a man is chosen: "Team Sheet/Edit Position", where men change places and are dragged over the pitch, the choice of one for a part or an
// instruction, the choice between two positions, and "Player Details".
#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

#include "game_plan_desk.h"
#include "match/match_day.h"
#include "ml/career_texts.h"
#include "team/tactics.h"
#include "ui/focus.h"
#include "ui/shared_parts.h"

namespace pes::platform {

namespace view = ml::view;

// "Player Details": what its page `page` says of him ----------------------------------------------------------------------------------------------------------
constexpr size_t kFirstAbilities = 17;                       // on the first of their two pages

screens::PlanDetails::Man card_details(const CareerSession& session, const view::PlayerCard& c, size_t page) {
  constexpr size_t kStyles = 5, kSkillRows = 10;   // abilities on the first of their pages
  constexpr int kFirstStyle = 60;
  screens::PlanDetails::Man m;
  const auto& names = session.names;
  const auto& dev = session.tables.development;
  if (page == 0) {
    auto& f = m.facts;
    f.role = names.text(c.role), f.age = std::to_string(c.player.age);
    f.height = std::to_string(c.player.field(view::Field::Height)), f.weight = std::to_string(c.player.field(view::Field::Weight));
    f.style = names.text(c.playing_style);
    const int foot = c.player.field(view::Field::StrongerFoot);
    using Foot = screens::PlayerPictures::Foot;
    f.foot = foot == 0 ? Foot::right : foot == 1 ? Foot::left : Foot::both;
    f.pitch = c.positions;
    for (size_t i = 0; i < f.inspires.size(); ++i) f.inspires[i] = view::inspire_stars(c.player, view::Inspires(i));
  } else if (page < 3) {
    const auto& order = dev.dev.ability_ids;
    for (size_t i = page == 1 ? 0 : kFirstAbilities; i < (page == 1 ? std::min(kFirstAbilities, order.size()) : order.size()); ++i) {
      const int value = view::written_ability(c.player, view::Field(order[i]));
      m.abilities.push_back({std::to_string(value), view::ability_class(view::Field(order[i]), value)});
    }
  } else {
    for (const int32_t s : dev.dev.skill_ids) if (c.player.fields[size_t(s)] == 1 && m.skills.size() < kSkillRows) m.skills.push_back(names.text(ml::player_field_text(s)));
    for (int s = kFirstStyle; m.styles.size() < kStyles && s < kFirstStyle + 7; ++s) if (c.player.fields[size_t(s)] == 1) m.styles.push_back(names.text(ml::player_field_text(s)));
  }
  return m;
}

std::vector<std::string> ability_names(const CareerSession& session, size_t page) {
  const auto& order = session.tables.development.dev.ability_ids;
  std::vector<std::string> out;
  if (page == 1 || page == 2)
    for (size_t i = page == 1 ? 0 : kFirstAbilities; i < (page == 1 ? std::min(kFirstAbilities, order.size()) : order.size()); ++i) out.push_back(session.names.text(ml::player_field_text(order[i])));
  return out;
}

namespace {

namespace plan = ml::plan;
using View = screens::GamePlanView;
using ui::Direction;
using Desk = std::shared_ptr<PlanDesk>;
using pes::team::TacticBlock;

// Texts of the game.
constexpr uint32_t kTeamSheet = 1048626, kConfirm = 0x6C0023, kReturn = 0x6C0029, kDetails = 3932242, kSelectPosition = 64880768, kLineup = 1048623, kLookLineup = 1048611, kReset = 1048634, kSwitchIcons = 4063263, kHoldDown = 1048629, kLetGo = 1573115;
constexpr uint32_t kSwitchPlayers = 3932274, kInfo = 1704102, kAbilities = 2162696, kSkills = 1901075;
constexpr std::array<uint32_t, 3> kInspires{3211309, 2359443, 2359442};
constexpr std::array<uint32_t, 13> kPositions{6619136, 6619142, 6619202, 6619203, 6619154, 6619156, 6619200, 6619201, 6619164, 6619198, 6619199, 6619185, 6619168};
constexpr uint32_t kHeld = 15;                               // pictures until holding a man begins to drag him (0x1409053D4)
constexpr uint32_t kSeen = 15;                               // pictures a choice is seen before its page closes

int ability_colour(int value) { return value > 94 ? 3 : value > 84 ? 2 : value > 74 ? 1 : 0; }

// "Player Details" -----------------------------------------------------------------------------------------------------------------------------------------

// What he would be worth at that place, if it is one of the eleven's.
void turned_to(const PlanDesk& d, View::Judged& j, uint8_t man, size_t place) {
  if (place < 11) j.new_position = d.position_of(place), j.new_rating = d.rating_at(man, *j.new_position);
}

// His playing style counts at the position `style_at`.
screens::PlanDetails::Man details_of(const PlanDesk& d, uint8_t man, int position, std::optional<int> style_at, size_t page) {
  const view::PlayerCard& c = *d.card(man);
  screens::PlanDetails::Man m = card_details(d.session, c, page);
  m.judged = d.judged(man, position);
  m.facts.style_active = style_at && view::playing_style_active(d.session.tables.development.training, c.player.fields[59], *style_at);
  return m;
}

class DetailsPage : public Page {
 public:
  // Slots of the plan. With a second man it is he whom up and down change.
  DetailsPage(Desk desk, size_t first, std::optional<size_t> second) : d_(std::move(desk)), first_(first), second_(second) { show(); }
  void act(const MenuInput& in, uint32_t now) override {
    if (in.back) { d_->pages.close(now); return; }
    if (in.turn) page_ = (page_ + size_t(in.turn > 0 ? 1 : 3)) % 4;
    else if (in.step && (in.step->direction == Direction::up || in.step->direction == Direction::down)) {
      std::vector<size_t> all;
      for (size_t s = 0; s < 11; ++s) if (d_->card(d_->plan.slots[s])) all.push_back(s);
      for (const size_t s : d_->list()) all.push_back(s);
      size_t& here = second_ ? *second_ : first_;
      const auto at = size_t(std::find(all.begin(), all.end(), here) - all.begin());
      here = all[(at + (in.step->direction == Direction::down ? 1 : all.size() - 1)) % all.size()];
    } else return;
    show();
  }
  ui::DrawList draw(uint32_t now, bool) const override { return d_->beside(scene_->draw(now), now); }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kReturnButton, d_->text(kReturn)}, {ui::kCrossUp, d_->text(kSwitchPlayers), ui::kCrossDown}}; }
  Behind behind() const override { return Behind::moving; }
  bool explains() const override { return true; }
  void explain(Pages&, uint32_t now) override { open_plan_help(d_, page_ == 0 ? menu::plan_help::styles : page_ == 3 ? menu::plan_help::skills : menu::plan_help::abilities, now); }   // 0x1408F4820

 private:
  void show() {
    screens::PlanDetails p;
    p.page = page_;
    p.title = d_->text(page_ == 0 ? kInfo : page_ == 3 ? kSkills : kAbilities);
    const uint8_t left = d_->plan.slots[first_];
    // As in the original (0x140911650) the second man's style always counts at the first one's place, and nowhere when that one is not in the eleven.
    const auto in_eleven = [&](size_t slot) { return slot < 11 ? std::optional(d_->position_of(slot)) : std::nullopt; };
    p.left = details_of(*d_, left, d_->position_of(first_), first_ >= 11 && second_ ? in_eleven(*second_) : in_eleven(first_), page_);
    if (second_) {
      const uint8_t right = d_->plan.slots[*second_];
      p.right = details_of(*d_, right, d_->position_of(*second_), in_eleven(first_), page_);
      turned_to(*d_, p.left.judged, left, *second_), turned_to(*d_, p.right->judged, right, first_);
    }
    for (size_t i = 0; i < p.inspires.size(); ++i) p.inspires[i] = d_->text(kInspires[i]);
    p.names = ability_names(d_->session, page_);
    scene_.emplace(screens::plan_details(d_->pages.lib(), p, d_->board()));
  }
  Desk d_;
  size_t first_;
  std::optional<size_t> second_;
  size_t page_ = 0;
  std::optional<ui::Scene> scene_;
};

// "Select Position" ----------------------------------------------------------------------------------------------------------------------------------------

class PositionPage : public Page {
 public:
  PositionPage(Desk desk, const ui::Box& over, size_t slot, plan::Positions both, std::function<void(int position, uint32_t now)> seen, uint32_t now)
      : d_(std::move(desk)), slot_(slot), both_{both.side, both.middle}, before_(d_->tactic()), seen_(std::move(seen)),
        menu_(d_->pages.lib(), over, d_->session.names.listed_player(d_->world(), d_->plan.roster[d_->plan.slots[slot]]), rows(), before_.position(d_->formation, slot) == both_[1] ? 1 : 0, now) {}
  void act(const MenuInput& in, uint32_t now) override {
    if (in.step) { if (menu_.move(*in.step, now)) set(both_[menu_.focus()], now); }
    else if (in.back) { d_->tactic() = before_; seen_(before_.position(d_->formation, slot_), now); d_->pages.close(now); }
    else if (in.confirm) d_->pages.close(now);
    else if (in.trigger) { d_->turn_icons(); seen_(d_->position_of(slot_), now); }
  }
  ui::DrawList draw(uint32_t now, bool) const override { return menu_.draw(now); }
  std::vector<ui::ButtonHint> hints() const override {
    return {{ui::kConfirmButton, d_->text(kConfirm)}, {ui::kReturnButton, d_->text(kReturn)}, {ui::kLeftTrigger, d_->text(kSwitchIcons), ui::kRightTrigger}};
  }
  bool explains() const override { return true; }
  void explain(Pages&, uint32_t now) override { open_plan_help(d_, menu::plan_help::select_position, now); }
  Behind behind() const override { return Behind::page; }

 private:
  std::vector<screens::PositionMenuView::Row> rows() const {
    std::vector<screens::PositionMenuView::Row> out;
    for (const uint8_t p : both_) out.push_back({p, d_->text(kPositions[p]), d_->rating_at(d_->plan.slots[slot_], p)});
    return out;
  }
  void set(uint8_t position, uint32_t now) {
    const auto place = d_->tactic().place(d_->formation, slot_);
    plan::place_slot(d_->tactic(), d_->formation, slot_, place[0], place[1], position);
    seen_(position, now);
  }
  Desk d_;
  size_t slot_;
  std::array<uint8_t, 2> both_;
  const TacticBlock before_;
  std::function<void(int, uint32_t)> seen_;
  screens::PositionMenuView menu_;
};

// "Team Sheet/Edit Position" -------------------------------------------------------------------------------------------------------------------------------

class TeamSheetPage : public PlanPage {
 public:
  TeamSheetPage(Desk desk, uint32_t now) : PlanPage(desk, desk->text(desk->look ? kLookLineup : kTeamSheet), now), list_(d_->list()) { confirms_ = !d_->look, topic_ = menu::plan_help::team_sheet; show(now); }
  bool explains() const override { return !drag_; }

  void act(const MenuInput& in, uint32_t now) override {
    if (drag_) { drag(in, now); return; }
    if (pressed_) {                                          // the button is down on a man of the pitch
      if (!in.held) { pressed_.reset(); take(now); }
      else if (now - *pressed_ >= kHeld) begin_drag(now);
      return;
    }
    if (in.stick_pressed && !d_->look) { choose_lineup(now); return; }
    if (common(in, now)) return;
    if (in.step) { step(*in.step); show(now); }
    else if (in.back) {
      if (!taken_) { d_->pages.close(now); return; }
      go_to(*std::exchange(taken_, std::nullopt));
      show(now);
    } else if (in.confirm && !d_->look) {
      if (taken_) put(now);
      else if (slot() == 0 || slot() >= 11 || !in.held) take(now);
      else pressed_ = now;
    } else if (in.y) {
      d_->pages.open(taken_ && *taken_ != slot() ? std::make_shared<DetailsPage>(d_, *taken_, slot()) : std::make_shared<DetailsPage>(d_, slot(), std::nullopt));
    } else if (in.x && positions()) {
      d_->pages.open(std::make_shared<PositionPage>(d_, view_.upper(), slot(), *positions(), [this](int, uint32_t then) { show(then); }, now));
    }
  }

  std::vector<ui::ButtonHint> hints() const override {
    if (drag_) return {};
    std::vector<ui::ButtonHint> out = PlanPage::hints();
    if (d_->look) { out.push_back({ui::kYButton, d_->text(kDetails)}); return out; }
    out.pop_back();                                          // no heat map here
    std::vector<ui::ButtonHint> own{{ui::kYButton, d_->text(kDetails)}};
    if (positions()) own.insert(own.begin(), {ui::kXButton, d_->text(kSelectPosition)});
    out.insert(out.begin() + 2, own.begin(), own.end());
    out.push_back({ui::kRightStickPressed, d_->text(before_choice_ ? kReset : kLineup)});
    return out;
  }

 private:
  struct Drag { View::Place at; std::array<float, 2> by{}; uint32_t last = 0; };

  size_t slot() const { return at_ < 11 ? at_ : list_[at_ - 11]; }
  uint8_t man() const { return d_->plan.slots[slot()]; }
  uint8_t content(size_t s) const { return d_->plan.slots[s]; }
  void go_to(size_t s) {
    if (s < 11) { at_ = s; return; }
    at_ = 11 + size_t(std::find(list_.begin(), list_.end(), s) - list_.begin());
    ui::ListFocus f{at_ - 11, first_};
    f.show(View::kBench);
    first_ = f.first;
  }

  // Within the list by one row, else to the nearest; where nothing lies to a side the list turns by a page.
  void step(ui::Step s) {
    const size_t visible = std::min(View::kBench, list_.size() - std::min(first_, list_.size()));
    if (at_ >= 11 && (s.direction == Direction::up || s.direction == Direction::down)) {
      ui::ListFocus f{at_ - 11, first_};
      if (f.move(s, list_.size(), View::kBench)) at_ = 11 + f.focus, first_ = f.first;
      return;
    }
    const auto boxes = view_.choices(visible);
    if (const auto to = ui::next_around(boxes, at_ < 11 ? at_ : at_ - first_, s.direction, 11)) { at_ = *to < 11 ? *to : *to + first_; return; }
    if (list_.size() <= View::kBench || s.direction == Direction::up || s.direction == Direction::down) return;
    const size_t most = list_.size() - View::kBench, before = first_;
    first_ = s.direction == Direction::right ? std::min(first_ + View::kBench, most) : first_ - std::min(first_, View::kBench);
    if (at_ >= 11) at_ += first_ - before;
  }

  // Where he stands, the two positions he could be given; none if there is only one.
  std::optional<plan::Positions> positions() const {
    if (d_->look || taken_ || slot() == 0 || slot() >= 11) return {};
    const auto place = d_->tactic().place(d_->formation, slot());
    const auto p = plan::positions_at(d_->tactic(), d_->formation, slot(), place[0], place[1]);
    return p.side == plan::kNoPosition || p.middle == plan::kNoPosition ? std::nullopt : std::optional(p);
  }

  void take(uint32_t now) { taken_ = slot(); show(now); }
  void changed() { before_choice_.reset(); list_ = d_->list(); }
  void put(uint32_t now) {                                   // on another man, or back where he was
    if (*taken_ != slot()) {
      if (!plan::exchange(d_->world(), d_->plan, d_->block, *taken_, slot(), d_->rating())) return;
      changed();
    }
    taken_.reset();
    show(now);
  }
  void choose_lineup(uint32_t now) {
    if (before_choice_) {
      d_->plan = *std::exchange(before_choice_, std::nullopt);
    } else {
      before_choice_ = d_->plan;
      plan::choose_lineup(d_->world(), d_->plan, d_->block, pes::match::kLineupByAbility, d_->rating());
    }
    list_ = d_->list();
    show(now);
  }

  // Dragging: the man follows the hand, his place and position are written when he is let go.
  void begin_drag(uint32_t now) {
    pressed_.reset();
    const auto p = d_->tactic().place(d_->formation, slot());
    drag_ = Drag{{float(p[0]), float(p[1])}, {}, now};
    show(now);
  }
  void drag(const MenuInput& in, uint32_t now) {
    if (in.back) { drag_.reset(); show(now); return; }
    if (!in.held) { drop(now); return; }
    constexpr float kSpeed = 385, kLongest = 0.08f;           // units a second at the stick's edge; a picture counts for no more
    constexpr float kStepAcross = 4, kStepDown = 11.3f;       // of an arrow key or the cross
    const float seconds = std::min(float(now - drag_->last) / 60, kLongest);
    drag_->last = now;
    const auto speed = [&](float lean) { return std::copysign(kSpeed * (1 - std::cos(std::numbers::pi_v<float> / 2 * std::abs(lean))), lean) * seconds; };
    float right = speed(in.stick[0]), down = speed(in.stick[1]);
    if (in.step && std::abs(in.stick[0]) + std::abs(in.stick[1]) == 0) {
      const Direction d = in.step->direction;
      right = d == Direction::left ? -kStepAcross : d == Direction::right ? kStepAcross : 0;
      down = d == Direction::up ? -kStepDown : d == Direction::down ? kStepDown : 0;
    }
    if (right == 0 && down == 0) return;
    drag_->at = view_.moved(drag_->at, right, down);
    show(now);
  }
  std::array<uint8_t, 2> dragged_place() const {             // whole numbers, cut as the original cuts them; the small part keeps a place that has not moved
    return {uint8_t(drag_->at[0] + 0.001f), uint8_t(drag_->at[1] + 0.001f)};
  }
  std::optional<size_t> under() const {                       // the man he is over (0x140900DB0)
    const auto at = dragged_place();
    for (size_t s = 0; s < 11; ++s) {
      const auto p = s == 0 ? std::array<uint8_t, 2>{3, 52} : d_->tactic().place(d_->formation, s);
      if (s != slot() && std::abs(p[1] - at[1]) <= 11 && std::abs(p[0] - at[0]) <= 4) return s;
    }
    return {};
  }
  uint8_t dragged_position() const {                         // stays while the place allows it, else the better of the two (0x1408EDDE0); kNoPosition: he cannot stand there
    const auto at = dragged_place();
    const TacticBlock& b = d_->tactic();
    const uint8_t own = b.position(d_->formation, slot());
    const auto p = plan::positions_at(b, d_->formation, slot(), at[0], at[1]);
    uint8_t to = own == p.side || own == p.middle ? own : p.side;
    if (to != own && (to == plan::kNoPosition || (p.middle != plan::kNoPosition && d_->rating_at(man(), p.middle) > d_->rating_at(man(), to)))) to = p.middle;
    return to != plan::kNoPosition && plan::lines_allow(b, d_->formation, own, to) ? to : plan::kNoPosition;
  }
  void drop(uint32_t now) {
    if (const auto on = under(); on && *on != 0) {
      if (plan::exchange_places(d_->tactic(), d_->formation, slot(), *on)) before_choice_.reset();
    } else if (on) {
      if (plan::exchange(d_->world(), d_->plan, d_->block, slot(), 0, d_->rating())) changed(), at_ = 0;
    } else if (const uint8_t position = dragged_position(); position != plan::kNoPosition) {
      const auto at = dragged_place();
      if (plan::place_slot(d_->tactic(), d_->formation, slot(), at[0], at[1], position)) before_choice_.reset();
    }
    drag_.reset();
    show(now);
  }

  bool exchangeable(size_t a, size_t b) const {
    ml::Team tried = d_->plan;
    return plan::exchange(d_->world(), tried, d_->block, a, b, d_->rating());
  }

  void show(uint32_t now) override {
    using Frame = View::Frame;
    using Hand = View::Hand;
    const size_t here = slot();
    const std::optional<size_t> held = drag_ ? std::optional(here) : taken_;
    const std::optional<size_t> over = drag_ ? under() : taken_ && *taken_ != here ? std::optional(here) : std::nullopt;
    const bool from_pitch = held && *held < 11;
    const int wanted = from_pitch ? d_->position_of(*held) : 0;

    View::Pitch p = d_->pitch(d_->tactic());
    std::vector<View::Man> bench = d_->bench(first_);
    View::Choosing c{.men = list_.size(), .first = first_};
    // Taken from the pitch: who could stand in his place, and how good everybody is there. From the list: whose place he could take.
    if (held && !drag_) {
      const view::PlayerCard& his = *d_->card(content(*held));
      for (size_t s = 0; s < 11; ++s) {
        const auto* card = d_->card(content(s));
        if (!card) continue;
        const bool fits = from_pitch ? card->positions[size_t(wanted)] > 0 : his.positions[size_t(d_->position_of(s))] > 0;
        c.pitch[s] = s == *held ? Frame::taken : fits ? Frame::fits : Frame::none;
        if (from_pitch) p.men[s].rating = d_->rating_at(content(s), wanted);
      }
      for (size_t i = 0; i < bench.size(); ++i) {
        const size_t s = list_[first_ + i];
        const bool fits = from_pitch && d_->card(content(s))->positions[size_t(wanted)] > 0;
        c.bench[i] = s == *held ? Frame::taken : fits ? Frame::fits : Frame::none;
        if (from_pitch) bench[i].rating = d_->rating_at(content(s), wanted);
      }
    }
    uint8_t dropped = plan::kNoPosition;                      // the position he would get where he is dragged
    if (drag_) {
      c.pitch[here] = Frame::taken;
      p.places[here] = drag_->at;
      dropped = over ? uint8_t(d_->position_of(*over)) : dragged_position();
      if (dropped != plan::kNoPosition && !over) p.men[here].position = dropped, p.men[here].rating = d_->rating_at(man(), dropped);
    }
    if (held) {
      const auto& can = d_->card(content(*held))->positions;
      for (const plan::Zone& z : plan::dark_zones(can, drag_.has_value())) c.dark.push_back({z.depth0, z.depth1, z.across0, z.across1});
      c.keeper = can[0] > 0;
    }

    c.on_bench = at_ >= 11, c.at = c.on_bench ? at_ - 11 - first_ : at_;
    if (drag_) c.hand = over ? (*over != 0 || exchangeable(here, 0) ? Hand::exchange : Hand::no_exchange) : dropped != plan::kNoPosition ? Hand::holding : Hand::no_exchange, c.hint = d_->text(kLetGo);
    else if (over) c.hand = exchangeable(*held, *over) ? Hand::exchange : Hand::no_exchange;
    else if (held) c.hand = Hand::holding;
    else c.hand = c.on_bench ? Hand::bench : Hand::pitch;
    if (!d_->explanation.empty()) c.hand.reset(), c.men = 0;
    if (!d_->look && !held && here > 0 && here < 11) c.hint = d_->text(kHoldDown);

    view_.icons(d_->icons);
    view_.pitch(p);
    view_.bench(bench);
    const size_t first = held.value_or(here);
    View::Judged left = d_->judged(content(first), d_->position_of(first));
    std::optional<View::Judged> right;
    if (over) {
      right = d_->judged(content(*over), d_->position_of(*over));
      turned_to(*d_, left, content(first), *over), turned_to(*d_, *right, content(*over), first);
    } else if (drag_ && dropped != plan::kNoPosition && dropped != d_->position_of(here)) {
      left.new_position = dropped, left.new_rating = d_->rating_at(man(), dropped);
    } else if (taken_) {
      right = left;
    }
    view_.judged(left, right);
    view_.choosing(c, now);
  }
  void again(uint32_t now) override { list_ = d_->list(); show(now); }

  std::vector<size_t> list_;                                 // the slots behind the eleven
  size_t at_ = 0, first_ = 0;                                // the choice: the eleven, then the rows of the list; the row on top
  std::optional<size_t> taken_;                              // a slot
  std::optional<uint32_t> pressed_;
  std::optional<Drag> drag_;
  std::optional<ml::Team> before_choice_;                    // the line-up was chosen for him: what he had
};

// The choice of a man for a part or an instruction --------------------------------------------------------------------------------------------------------

class ManChoicePage : public PlanPage {
 public:
  ManChoicePage(Desk desk, ManChoice choice, uint32_t now) : PlanPage(std::move(desk), choice.title, now), c_(std::move(choice)), at_(c_.start) { turns_ = switches_ = false, topic_ = c_.topic; show(now); }

  void act(const MenuInput& in, uint32_t now) override {
    if (chosen_) {
      if (now - *chosen_ < kSeen) return;
      const auto after = c_.after;                           // the page is gone after the next line
      d_->pages.close(now);
      if (after) after(now);
      return;
    }
    if (common(in, now)) return;
    if (in.step) {
      if (const auto to = ui::next_around(view_.choices(0), at_, in.step->direction, 11)) at_ = *to, show(now);
    } else if (in.back) {
      d_->pages.close(now);
    } else if (in.y) {
      d_->pages.open(std::make_shared<DetailsPage>(d_, at_, std::nullopt));
    } else if (in.confirm && allowed()) {
      c_.taken(d_->plan.slots[at_]);
      if (!c_.stays) chosen_ = now;
      show(now);
    }
  }
  std::vector<ui::ButtonHint> hints() const override {
    auto out = PlanPage::hints();
    out.insert(out.begin() + 2, {ui::kYButton, d_->text(kDetails)});
    return out;
  }

 private:
  bool allowed() const { return d_->fit(d_->plan.slots[at_]) && (c_.keeper || at_ != 0); }
  void show(uint32_t now) override {
    view_.icons(d_->icons);
    view_.pitch(role_pitch(*d_, c_.role, c_.stacked));
    view_.judged(d_->judged(d_->plan.slots[at_], d_->position_of(at_)), {});
    View::Choosing c{.hand = allowed() ? View::Hand::pitch : View::Hand::no_exchange, .at = at_};
    for (const uint8_t man : c_.holders()) if (const auto s = d_->starter(man)) c.pitch[*s] = View::Frame::taken;
    view_.choosing(c, now);
  }
  ManChoice c_;
  size_t at_;
  std::optional<uint32_t> chosen_;
};

}  // namespace

View::Pitch role_pitch(const PlanDesk& d, std::optional<size_t> role, bool stacked) {
  View::Pitch p = d.pitch(d.tactic());
  p.middle = true;
  if (p.fluid) p.fluid->turns = false, p.fluid->stacked = stacked;
  for (size_t s = 0; role && s < 11; ++s)
    if (const auto* c = d.card(d.plan.slots[s])) p.men[s].rating = plan::role_ability(d.world(), c->player.player, *role, d.rating()), p.men[s].ability = ability_colour(p.men[s].rating);
  return p;
}
std::shared_ptr<PlanPage> team_sheet_page(Desk desk, uint32_t now) { return std::make_shared<TeamSheetPage>(std::move(desk), now); }
void open_man_choice(Desk desk, ManChoice choice, uint32_t now) {
  auto& pages = desk->pages;
  pages.open(std::make_shared<ManChoicePage>(std::move(desk), std::move(choice), now));
}

}  // namespace pes::platform
