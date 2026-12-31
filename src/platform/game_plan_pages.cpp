#include "game_plan_pages.h"

#include <algorithm>
#include <functional>
#include <utility>

#include "game_plan_desk.h"
#include "match/match_day.h"
#include "team/tactics.h"
#include "ui/shared_parts.h"

namespace pes::platform {
namespace {

namespace plan = ml::plan;
using View = screens::GamePlanView;
using Row = View::Row;
using Kind = Row::Kind;
using ui::Direction;
using Desk = std::shared_ptr<PlanDesk>;
using pes::team::TacticBlock;

// Texts of the game.
constexpr uint32_t kGamePlan = 1048613, kTeamSheet = 1048626, kPlayerSettings = 1048625, kSupport = 3276825, kData = 4128772;
constexpr uint32_t kFormationChange = 1245246, kAttack = 3997827, kDefence = 3997828, kAdvanced = 1245259, kFluid = 4325447;
constexpr uint32_t kOn = 7077902, kOff = 7077903, kNoInstruction = 7077899, kDefault = 7077944;
constexpr uint32_t kSimpleMenu = 3932169, kLineup = 1048623, kLookLineup = 1048611, kSimpleTactics = 64881207, kToNormal = 1048632;
constexpr uint32_t kSave = 1638485, kLoad = 1638486, kCreateNew = 2621442, kResetAll = 41418824, kCancel = 7077928, kReset = 7078248;
constexpr std::array<uint32_t, 7> kRoles{1310730, 1310731, 1310750, 1310732, 1310733, 1310734, 3932221};   // the six takers, "Players to Join Attack"
constexpr uint32_t kCaptain = 4063256, kNamed = 3342507;   // "%s : %s"

int turned(int value, int by, int count) { return (value + by + count) % count; }

// A page with a list below the pitch. `rows_` is made again by show(); up and down move the focus, left and right are the page's.
class ListPage : public PlanPage {
 public:
  void act(const MenuInput& in, uint32_t now) override {
    if (common(in, now)) return;
    if (in.step) {
      const Direction d = in.step->direction;
      if (d == Direction::up || d == Direction::down) { if (at_.move(*in.step, rows_.size(), View::kRows)) moved(now); }
      else if (rows_[at_.focus].enabled) change(d == Direction::right ? 1 : -1, now);
    } else if (in.back) back(now);
    else if (in.confirm) taken(now);
  }

 protected:
  ListPage(Desk desk, const std::string& title, uint32_t now) : PlanPage(std::move(desk), title, now) {}
  virtual void moved(uint32_t now) { show(now); }
  virtual void change(int, uint32_t) {}
  virtual void taken(uint32_t now) = 0;
  virtual void back(uint32_t now) { d_->pages.close(now); }

  void list(std::vector<Row> rows, uint32_t now) {
    rows_ = std::move(rows);
    at_.focus = std::min(at_.focus, rows_.size() - 1);
    at_.show(View::kRows);
    view_.rows(rows_, at_, now);
    confirms_ = opens_ && (rows_[at_.focus].kind == Kind::plain || rows_[at_.focus].kind == Kind::opens);
  }
  void shows_pitch(const TacticBlock& block, bool middle = false) {
    view_.icons(d_->icons);
    View::Pitch p = d_->pitch(block);
    p.middle = middle;
    if (p.fluid) p.fluid->turns = turns_;
    view_.pitch(p);
  }

  ui::ListFocus at_;
  std::vector<Row> rows_;
  bool opens_ = true;                                        // its rows can be confirmed
};

// "Formation Change" ---------------------------------------------------------------------------------------------------------------------------------------

class FormationPage : public ListPage {   // the focus only shows a formation, confirm takes it
 public:
  FormationPage(Desk desk, uint32_t now) : ListPage(desk, desk->text(kFormationChange), now) { turns_ = false; show(now); }

 private:
  void show(uint32_t now) override {
    const size_t shown = d_->formation, extra = d_->tactic().fluid() ? 3 : 1;
    const TacticBlock& stored = d_->stored.tactics.blocks[d_->block];
    std::vector<Row> rows{{plan::formation_text(stored, shown, true) + " " + d_->text(kDefault), ""}};
    for (size_t f = 0; f < 3 && extra == 3; ++f)
      if (f != shown) rows.push_back({plan::formation_text(d_->tactic(), f, true) + " " + d_->formation_name(f), ""});
    for (size_t i = extra; i < plan::formation_rows(d_->tactic()); ++i) {
      TacticBlock b = d_->tactic();
      plan::choose_formation(b, stored, shown, i);
      rows.push_back({plan::formation_text(b, shown, true), ""});
    }
    list(std::move(rows), now);
    TacticBlock seen = d_->tactic();
    plan::choose_formation(seen, stored, shown, at_.focus);
    shows_pitch(seen, true);
  }
  void taken(uint32_t now) override {
    plan::choose_formation(d_->tactic(), d_->stored.tactics.blocks[d_->block], d_->formation, at_.focus);
    d_->pages.close(now);
  }
};

class WhichFormationPage : public ListPage {   // of the three of a fluid one
 public:
  WhichFormationPage(Desk desk, uint32_t now) : ListPage(desk, desk->text(kFormationChange), now) { at_.focus = d_->formation = 0; show(now); }

 private:
  void show(uint32_t now) override {
    at_.focus = d_->formation;   // the right stick moves the focus too
    std::vector<Row> rows;
    for (size_t f = 0; f < 3; ++f) rows.push_back({d_->formation_name(f), ""});
    list(std::move(rows), now);
    shows_pitch(d_->tactic());
    view_.instructions(d_->instructions(d_->tactic()));
  }
  void moved(uint32_t now) override { d_->formation = at_.focus; show(now); }
  void taken(uint32_t now) override { d_->pages.open(std::make_shared<FormationPage>(d_, now)); }
};

// "Attacking Instructions", "Defensive Instructions" -------------------------------------------------------------------------------------------------------

class InstructionsPage : public ListPage {
 public:
  InstructionsPage(Desk desk, bool attack, uint32_t now)
      : ListPage(desk, desk->text(attack ? kAttack : kDefence), now), items_(attack ? kAttackItems : kDefenceItems) { pitch_ = false; show(now); }

 private:
  struct Item {
    uint32_t name;
    bool bar;
    size_t index;                                           // of the flag or the slider
    std::array<uint32_t, 2> values, words;                  // of a flag's two values; of a bar the first of `words` counts
    std::array<const char*, 3> pictures;                    // of the two values; of a bar low, middle, high
  };
  using Items = std::array<Item, 5>;
  static constexpr Items kAttackItems{{{3997811, false, 0, {3997812, 3997782}, {13762672, 13762673}, {"concept01transitionCounter", "concept02transitionPosession"}},
                                       {2424933, false, 1, {1573022, 1573021}, {13762674, 13762675}, {"concept03buildLong", "concept04buildShort"}},
                                       {3997813, false, 2, {3997814, 1704070}, {13762676, 13762677}, {"concept05attackingAreaSide", "concept06attackingAreaCenter"}},
                                       {2424838, false, 3, {3997815, 3997816}, {13762678, 13762679}, {"concept07positioningFix", "concept08positioningFloat"}},
                                       {3997817, true, 0, {}, {14090290}, {"sliders01passSupportDistance", "sliders02passSupportDistance", "sliders03passSupportDistance"}}}};
  static constexpr Items kDefenceItems{{{3997819, false, 4, {3997820, 3997774}, {13762681, 13762682}, {"concept09defenceTypeForecheck", "concept10defenceTypeRetreat"}},
                                        {3997821, false, 5, {721151, 3997814}, {13762683, 13762684}, {"concept11dfAreaCenter", "concept12dfAreaSide"}},
                                        {64880814, false, 6, {3997822, 3997754}, {13762685, 13762686}, {"concept13dfAgressive", "concept14dfSafety"}},
                                        {3997749, true, 2, {}, {14090294}, {"sliders07defensiveLine", "sliders08defensiveLine", "sliders09defensiveLine"}},
                                        {3997750, true, 3, {}, {14090295}, {"sliders10compactness", "sliders11compactness", "sliders12compactness"}}}};

  void show(uint32_t now) override {
    const TacticBlock& b = d_->tactic();
    std::vector<Row> rows;
    for (const Item& i : items_) {
      if (i.bar) rows.push_back({.name = d_->text(i.name), .kind = Kind::bar, .at = b.slider(i.index), .most = 10, .fixed = d_->look});
      else rows.push_back({.name = d_->text(i.name), .value = d_->text(i.values[b.flag(i.index) != 0]), .kind = Kind::choice, .fixed = d_->look});
    }
    list(std::move(rows), now);
    const Item& i = items_[at_.focus];
    const int value = i.bar ? b.slider(i.index) : b.flag(i.index) != 0;
    const size_t picture = !i.bar ? size_t(value) : value <= 3 ? 0 : value <= 7 ? 1 : 2;
    view_.moving_picture(i.pictures[picture], i.bar ? d_->text(i.name) : d_->session.names.text(kNamed, {d_->text(i.name), d_->text(i.values[size_t(value)])}), d_->text(i.words[i.bar ? 0 : size_t(value)]), now);
  }
  void change(int by, uint32_t now) override {
    if (d_->look) return;
    const Item& i = items_[at_.focus];
    TacticBlock& b = d_->tactic();
    if (i.bar) plan::set_slider(b, i.index, uint8_t(std::clamp(int(b.slider(i.index)) + by, 1, 10)));
    else plan::set_switch(b, i.index, !b.flag(i.index));
    show(now);
  }
  void taken(uint32_t) override {}
  const Items& items_;
};

// "Advanced Instructions" ----------------------------------------------------------------------------------------------------------------------------------

struct Advanced { uint32_t name; std::array<uint32_t, 2> words; const char* picture; };   // by code (0x14262D110)
constexpr std::array<Advanced, 17> kAdvancedOnes{{{kNoInstruction, {14090320, 0}, ""},
                                                  {1245264, {14090298, 14090299}, "gmPlanAnimeTactics_attOpenPosition"},
                                                  {1245265, {14090300, 14090301}, "gmPlanAnimeTactics_attFalseNine"},
                                                  {1245266, {14090302, 14090303}, "gmPlanAnimeTactics_attFalseSB"},
                                                  {1245267, {14090306, 14090307}, "gmPlanAnimeTactics_attBothSBUp"},
                                                  {1245268, {14090304, 14090305}, "gmPlanAnimeTactics_attFlowSide"},
                                                  {1245269, {14090308, 14090309}, "gmPlanAnimeTactics_attTikiTaka"},
                                                  {1245270, {14090310, 14090311}, "gmPlanAnimeTactics_attEarlyCross"},
                                                  {1245276, {14090324, 0}, "gmPlanAnimeTactics_attDefensive"},
                                                  {1245277, {14090325, 14090326}, "gmPlanAnimeTactics_attFalseWG"},
                                                  {1245279, {14090329, 14090330}, "gmPlanAnimeTactics_attSaveSlide"},
                                                  {1245271, {14090315, 14090316}, "gmPlanAnimeTactics_defCautionCross"},
                                                  {1245272, {14090317, 14090323}, "gmPlanAnimeTactics_defCautionThroughPass"},
                                                  {1245273, {14090318, 14090319}, "gmPlanAnimeTactics_defGegenPress"},
                                                  {1245274, {14090312, 14090313}, "gmPlanAnimeTactics_defMarkHard"},
                                                  {1245275, {14090314, 14090322}, "gmPlanAnimeTactics_defReadyCounter"},
                                                  {1245278, {14090327, 0}, "gmPlanAnimeTactics_defWingBack"}}};

class InstructionListPage : public ListPage {   // the focus shows what an instruction means, confirm takes it
 public:
  InstructionListPage(Desk desk, size_t option, uint32_t now) : ListPage(desk, desk->text(kAdvanced), now), option_(option) {
    pitch_ = false;
    const auto codes = plan::instructions(option);
    at_.focus = size_t(std::find(codes.begin(), codes.end(), d_->tactic().option(option)) - codes.begin()) % codes.size();
    show(now);
  }

 private:
  void show(uint32_t now) override {
    std::vector<Row> rows;
    for (const uint8_t code : plan::instructions(option_)) rows.push_back({.name = d_->text(kAdvancedOnes[code].name), .enabled = plan::instruction_names(code) != plan::Names::opponent});
    list(std::move(rows), now);
    const Advanced& a = kAdvancedOnes[plan::instructions(option_)[at_.focus]];
    view_.moving_picture(a.picture, d_->text(a.name), d_->text(a.words[0]) + (a.words[1] ? "\n\n" + d_->text(a.words[1]) : ""), now);
  }
  void taken(uint32_t now) override {
    if (!rows_[at_.focus].enabled) return;   // it names an opponent: only before a match
    const uint8_t code = plan::instructions(option_)[at_.focus];
    if (plan::instruction_names(code) == plan::Names::nobody) {
      plan::set_instruction(d_->plan, d_->block, option_, code);
      d_->pages.close(now);
      return;
    }
    const TacticBlock& b = d_->tactic();
    const auto holder = b.option(option_) == code ? d_->starter(b.option_player(option_)) : std::nullopt;
    const size_t depth = d_->pages.depth() - 1;
    open_man_choice(d_, {.title = d_->text(kAdvancedOnes[code].name), .start = holder.value_or(10), .keeper = false, .stays = false,
                         .holders = [d = d_, o = option_, code] { return d->tactic().option(o) == code ? std::vector{d->tactic().option_player(o)} : std::vector<uint8_t>{}; },
                         .taken = [d = d_, o = option_, code](uint8_t man) { plan::set_instruction(d->plan, d->block, o, code, man); },
                         .after = [d = d_, depth](uint32_t then) { d->pages.close_to(depth, then); }}, now);
  }
  size_t option_;
};

class AdvancedPage : public ListPage {
 public:
  AdvancedPage(Desk desk, uint32_t now) : ListPage(desk, desk->text(kAdvanced), now) { plan::drop_lost_instructions(d_->plan); show(now); }

 private:
  void show(uint32_t now) override {
    constexpr uint32_t kAttackN = 1245262, kDefenceN = 1245263;
    std::vector<Row> rows;
    for (int i = 0; i < int(TacticBlock::kOptions); ++i)
      rows.push_back({.name = d_->session.names.text(i < 2 ? kAttackN : kDefenceN, {std::to_string(i % 2 + 1)}), .value = d_->text(kAdvancedOnes.at(d_->tactic().option(size_t(i))).name), .kind = Kind::opens, .sign = i});
    list(std::move(rows), now);
    shows_pitch(d_->tactic());
    view_.instructions(d_->instructions(d_->tactic()));
  }
  void taken(uint32_t now) override { d_->pages.open(std::make_shared<InstructionListPage>(d_, at_.focus, now)); }
};

// "Preset Tactics" -----------------------------------------------------------------------------------------------------------------------------------------

class TacticsPage : public ListPage {
 public:
  TacticsPage(Desk desk, uint32_t now) : ListPage(desk, desk->tactics_title(), now) { moved(now); }

 private:
  enum Entry : size_t { formation, attack, defence, advanced, fluid };
  Entry entry() const { return Entry(at_.focus + (d_->look ? attack : formation)); }   // of a plan to look at only the two pages of instructions
  void show(uint32_t now) override {
    std::vector<Row> rows{{d_->text(kFormationChange), ""}, {d_->text(kAttack), ""}, {d_->text(kDefence), ""}, {d_->text(kAdvanced), ""},
                          {.name = d_->text(kFluid), .value = d_->text(d_->tactic().fluid() ? kOn : kOff), .kind = Kind::choice}};
    if (d_->look) rows = {rows[attack], rows[defence]};
    list(std::move(rows), now);
    shows_pitch(d_->tactic());
    view_.instructions(d_->instructions(d_->tactic()));
  }
  void moved(uint32_t now) override {   // the instructions with their own formation
    d_->formation = !d_->tactic().fluid() ? 0 : entry() == attack ? 1 : entry() == defence ? 2 : 0;
    show(now);
  }
  void again(uint32_t now) override { moved(now); }
  void change(int, uint32_t now) override {
    if (entry() != fluid) return;
    d_->tactic().set_fluid(!d_->tactic().fluid());
    moved(now);
  }
  void taken(uint32_t now) override {
    switch (entry()) {
      case formation:
        if (d_->tactic().fluid()) d_->pages.open(std::make_shared<WhichFormationPage>(d_, now));
        else d_->pages.open(std::make_shared<FormationPage>(d_, now));
        return;
      case attack: case defence: d_->pages.open(std::make_shared<InstructionsPage>(d_, entry() == attack, now)); return;
      case advanced: d_->pages.open(std::make_shared<AdvancedPage>(d_, now)); return;
      default: return;
    }
  }
};

// "Player Settings" ----------------------------------------------------------------------------------------------------------------------------------------

class RolesPage : public ListPage {
 public:
  RolesPage(Desk desk, uint32_t now) : ListPage(desk, desk->text(kPlayerSettings), now) { turns_ = switches_ = false, opens_ = !desk->look; show(now); }

 private:
  void show(uint32_t now) override {
    d_->formation = d_->tactic().fluid() ? 1 : 0;
    std::vector<Row> rows{{d_->text(kCaptain), ""}};
    for (const uint32_t r : kRoles) rows.push_back({d_->text(r), ""});
    list(std::move(rows), now);
    view_.icons(d_->icons);
    view_.pitch(role_pitch(*d_, role(), stacked_));
    View::Choosing c;
    for (const uint8_t man : holders(*d_, role())) if (const auto s = d_->starter(man)) c.pitch[*s] = View::Frame::taken;
    view_.choosing(c, now);
  }
  void again(uint32_t now) override { stacked_ = true; show(now); }
  void taken(uint32_t now) override {
    if (d_->look) return;
    const auto r = role();
    const auto now_has = holders(*d_, r);
    const auto first = now_has.empty() ? std::nullopt : d_->starter(now_has.front());
    open_man_choice(d_, {.title = rows_[at_.focus].name, .start = first.value_or(10), .role = r, .keeper = r != plan::kJoins, .stacked = stacked_,
                         .holders = [d = d_, r] { return holders(*d, r); }, .taken = [d = d_, r](uint8_t man) { set(*d, r, man); }}, now);
  }

  std::optional<size_t> role() const { return at_.focus == 0 ? std::nullopt : std::optional(at_.focus - 1); }   // none: the captain
  bool stacked_ = false;                                     // as measured in the original: only once one of its pages has been open
  static std::vector<uint8_t> holders(const PlanDesk& d, std::optional<size_t> role) {
    if (!role) return {d.plan.captain};
    if (*role < pes::team::kTakers) return {d.plan.tactics.takers[*role]};
    std::vector<uint8_t> out;
    for (const uint8_t j : d.plan.tactics.joins) if (j != pes::team::kNoTaker) out.push_back(j);
    return out;
  }
  static void set(PlanDesk& d, std::optional<size_t> role, uint8_t man) {
    if (!role) { plan::set_captain(d.plan, man); return; }
    if (*role < pes::team::kTakers) { plan::set_taker(d.world(), d.plan, *role, man, d.rating()); return; }
    auto& joins = d.plan.tactics.joins;   // one who is among them goes, the others move up
    if (const auto has = std::find(joins.begin(), joins.end(), man); has != joins.end()) {
      std::copy(has + 1, joins.end(), has);
      joins.back() = pes::team::kNoTaker;
    } else if (const auto free = std::find(joins.begin(), joins.end(), pes::team::kNoTaker); free != joins.end()) {
      plan::set_joins(d.plan, size_t(free - joins.begin()), man);
    }
  }
};

// "Support Settings" and "Simple Settings" -----------------------------------------------------------------------------------------------------------------

struct Lineup { uint8_t mode; uint32_t name; };
constexpr std::array<Lineup, 4> kLineups{{{0, 7077901}, {pes::match::kLineupByAbility, 4325415}, {pes::match::kLineupRebuild, 4325413}, {pes::match::kLineupByForm, 4325414}}};   // 0x142621590, 0x142619DB8

void set_lineup(PlanDesk& d, uint8_t mode) {   // as he left it: the men and their parts are those he came with
  d.plan.tactics.support.lineup = mode;
  if (mode != 0) { plan::choose_lineup(d.world(), d.plan, d.block, mode, d.rating()); return; }
  d.plan.slots = d.stored.slots, d.plan.captain = d.stored.captain;
  d.plan.tactics.takers = d.stored.tactics.takers, d.plan.tactics.joins = d.stored.tactics.joins;
}

class SimpleLineupPage : public ListPage {   // the focus takes effect at once; return takes it back
 public:
  SimpleLineupPage(Desk desk, uint32_t now) : ListPage(desk, desk->text(kLineup), now), before_(desk->plan) {
    for (size_t i = 1; i < kLineups.size(); ++i) if (kLineups[i].mode == before_.tactics.support.lineup) at_.focus = i - 1;
    moved(now);
  }

 private:
  void show(uint32_t now) override {
    std::vector<Row> rows;
    for (size_t i = 1; i < kLineups.size(); ++i) rows.push_back({d_->text(kLineups[i].name), ""});
    list(std::move(rows), now);
    shows_pitch(d_->tactic());
    view_.bench(d_->bench());
  }
  void moved(uint32_t now) override { d_->plan = before_; set_lineup(*d_, kLineups[at_.focus + 1].mode); show(now); }
  void taken(uint32_t now) override { d_->pages.close(now); }
  void back(uint32_t now) override { d_->plan = before_; d_->pages.close(now); }
  const ml::Team before_;
};

class SimpleTacticsPage : public ListPage {
 public:
  SimpleTacticsPage(Desk desk, uint32_t now) : ListPage(desk, desk->text(kSimpleTactics), now), before_(desk->plan) { moved(now); }

 private:
  void show(uint32_t now) override {
    static constexpr std::array<uint32_t, 11> kNames{1048633, 64881209, 3997780, 3997781, 3997782, 3997774, 3997775, 3997783, 3997784, 3997785, 3997786};   // 0x142619DC8 on
    std::vector<Row> rows;
    for (const uint32_t n : kNames) rows.push_back({d_->text(n), ""});
    list(std::move(rows), now);
    shows_pitch(d_->tactic());
    view_.instructions(d_->instructions(d_->tactic()));
  }
  void moved(uint32_t now) override {   // 0x1408FC3C0
    d_->plan = before_;
    TacticBlock& b = d_->tactic();
    if (at_.focus == 1) {
      const bool fluid = b.fluid();
      b = d_->stored.tactics.blocks[d_->block];
      b.set_fluid(fluid);
    } else if (at_.focus > 1) {
      plan::choose_style(b, at_.focus - 2);
    }
    if (const uint8_t mode = d_->plan.tactics.support.lineup; mode != 0) set_lineup(*d_, mode);
    show(now);
  }
  void taken(uint32_t now) override { d_->pages.close(now); }
  void back(uint32_t now) override { d_->plan = before_; d_->pages.close(now); }
  const ml::Team before_;
};

void open_menu(Desk desk, bool simple, uint32_t now);

class SimpleMenuPage : public PlanPage {
 public:
  SimpleMenuPage(Desk desk, uint32_t now) : PlanPage(desk, desk->text(kSimpleMenu), now) { show(now); }
  void act(const MenuInput& in, uint32_t now) override {
    if (common(in, now)) return;
    if (in.step && (in.step->direction == Direction::left || in.step->direction == Direction::right)) {
      focus_ = size_t(turned(int(focus_), in.step->direction == Direction::right ? 1 : -1, 3));
      show(now);
    } else if (in.back) {
      d_->leave(now);
    } else if (in.confirm) {
      if (focus_ == 0) d_->pages.open(std::make_shared<SimpleLineupPage>(d_, now));
      else if (focus_ == 1) d_->pages.open(std::make_shared<SimpleTacticsPage>(d_, now));
      else open_menu(d_, false, now);
    }
  }

 private:
  void show(uint32_t now) override {
    view_.icons(d_->icons);
    view_.pitch(d_->pitch(d_->tactic()));
    view_.bench(d_->bench());
    view_.simple_tiles(focus_, d_->text(std::array{kLineup, kSimpleTactics, kToNormal}[focus_]), now);
  }
  size_t focus_ = 1;                                         // as the original opens it (0x1408EF700)
};

class SupportPage : public ListPage {
 public:
  SupportPage(Desk desk, uint32_t now) : ListPage(desk, desk->text(kSupport), now) { show(now); }

 private:
  enum : size_t { simple, lineup, switch_preset, attack_level, substitutions, offside_trap, change_preset };
  void show(uint32_t now) override {
    static constexpr std::array<uint32_t, 4> kSubstitutions{3997740, 4325416, 4325437, 4325418};   // 0x142619DA8
    const auto& s = d_->plan.tactics.support;
    const auto choice = [&](uint32_t name, uint32_t value, bool enabled = true) { return Row{.name = d_->text(name), .value = d_->text(value), .kind = Kind::choice, .enabled = enabled}; };
    const auto on = [](uint8_t v) { return v ? kOn : kOff; };
    const auto mode = std::find_if(kLineups.begin(), kLineups.end(), [&](const Lineup& l) { return l.mode == s.lineup; });
    list({{d_->text(4325453), ""}, choice(kLineup, (mode == kLineups.end() ? kLineups.front() : *mode).name), choice(3670252, on(s.switch_preset)), choice(4325452, on(s.attack_level)),
          choice(3932272, kSubstitutions.at(s.substitutions)), choice(1245258, on(s.offside_trap)), choice(4325446, on(s.change_preset), s.switch_preset != 0)}, now);
    shows_pitch(d_->tactic());
    view_.bench(d_->bench());
  }
  void change(int by, uint32_t now) override {
    auto& s = d_->plan.tactics.support;
    switch (at_.focus) {
      case lineup: {
        const auto mode = std::find_if(kLineups.begin(), kLineups.end(), [&](const Lineup& l) { return l.mode == s.lineup; });
        set_lineup(*d_, kLineups[size_t(turned(mode == kLineups.end() ? 0 : int(mode - kLineups.begin()), by, int(kLineups.size())))].mode);
        break;
      }
      case switch_preset:
        s.switch_preset = !s.switch_preset;
        if (!s.switch_preset) s.change_preset = 0, d_->block = 0, d_->formation = 0;
        break;
      case attack_level: s.attack_level = !s.attack_level; break;
      case substitutions: s.substitutions = uint8_t(turned(s.substitutions, by, 4)); break;
      case offside_trap: s.offside_trap = !s.offside_trap; break;
      case change_preset: s.change_preset = !s.change_preset; break;
      default: return;
    }
    show(now);
  }
  void taken(uint32_t now) override { if (at_.focus == simple) open_menu(d_, true, now); }
};

// "Data Management" ----------------------------------------------------------------------------------------------------------------------------------------

class StoredPage : public PlanPage {
 public:
  StoredPage(Desk desk, bool saving, uint32_t now) : PlanPage(desk, desk->text(saving ? kSave : kLoad), now), saving_(saving) { pitch_ = false; show(now); }
  void act(const MenuInput& in, uint32_t now) override {
    if (in.step && (in.step->direction == Direction::up || in.step->direction == Direction::down)) {
      focus_ = size_t(turned(int(focus_), in.step->direction == Direction::down ? 1 : -1, 3));
      show(now);
    } else if (in.back) {
      d_->pages.close(now);
    } else if (in.confirm && saving_) {
      ml::store_game_plan(d_->session.career.world, focus_, d_->plan);
      d_->session.unsaved = true;
      d_->pages.close(now);
    } else if (in.confirm && d_->world().stored_plans[focus_].used) {
      plan::load(d_->world(), d_->plan, d_->world().stored_plans[focus_], d_->rating());
      d_->block = d_->formation = 0;
      d_->pages.close(now);
    }
  }

 private:
  void show(uint32_t now) override {
    std::array<View::Stored, 3> places;
    for (size_t i = 0; i < places.size(); ++i)
      if (const auto& s = d_->world().stored_plans[i]; s.used) places[i] = {d_->contents.club(s.team), "", true};
    view_.stored(places, saving_ ? d_->text(kCreateNew) : "-", saving_, focus_, now);
    confirms_ = saving_ || places[focus_].used;
  }
  bool saving_;
  size_t focus_ = 0;
};

class DefaultPage : public PlanPage {   // the question whether to take back all three
 public:
  DefaultPage(Desk desk, uint32_t now) : PlanPage(desk, desk->text(kDefault), now), seen_(desk->plan) {
    plan::restore_default(d_->world(), seen_, d_->stored, d_->rating());
    show(now);
  }
  void act(const MenuInput& in, uint32_t now) override {
    if (common(in, now)) return;
    if (in.step && (in.step->direction == Direction::left || in.step->direction == Direction::right)) { focus_ = 1 - focus_; show(now); }
    else if (in.back || in.confirm) {
      if (in.confirm && focus_ == 1) d_->plan = seen_, d_->block = d_->formation = 0;
      d_->pages.close(now);
    }
  }

 private:
  void show(uint32_t now) override {
    std::swap(d_->plan, seen_);
    view_.icons(d_->icons);
    view_.pitch(d_->pitch(d_->tactic()));
    view_.bench(d_->bench());
    std::swap(d_->plan, seen_);
    view_.question(d_->text(kResetAll), {d_->text(kCancel), d_->text(kReset)}, focus_, now);
  }
  ml::Team seen_;
  size_t focus_ = 0;
};

class DataPage : public ListPage {
 public:
  DataPage(Desk desk, uint32_t now) : ListPage(desk, desk->text(kData), now) { heat_ = false; show(now); }

 private:
  void show(uint32_t now) override {
    list({{d_->text(kSave), ""}, {d_->text(kLoad), ""}, {d_->text(kDefault), ""}}, now);
    ml::Team seen = d_->plan;
    if (at_.focus == 2) plan::restore_default(d_->world(), seen, d_->stored, d_->rating());   // the focus on it shows what it would bring back
    std::swap(d_->plan, seen);
    shows_pitch(d_->tactic());
    view_.bench(d_->bench());
    std::swap(d_->plan, seen);
  }
  void taken(uint32_t now) override {
    if (at_.focus == 2) d_->pages.open(std::make_shared<DefaultPage>(d_, now));
    else d_->pages.open(std::make_shared<StoredPage>(d_, at_.focus == 0, now));
  }
};

// The first page -------------------------------------------------------------------------------------------------------------------------------------------

class MainPlanPage : public PlanPage {
 public:
  MainPlanPage(Desk desk, uint32_t now) : PlanPage(desk, desk->text(kGamePlan), now) { show(now); }   // a plan to look at only has the first three tiles
  void act(const MenuInput& in, uint32_t now) override {
    if (common(in, now)) return;
    if (in.step) {
      const Direction d = in.step->direction;
      if (d == Direction::left || d == Direction::right) focus_ = size_t(turned(int(focus_), d == Direction::right ? 1 : -1, d_->look ? 3 : 5));
      else if (focus_ == 0 && d_->plan.tactics.support.switch_preset) d_->block = size_t(turned(int(d_->block), d == Direction::up ? 1 : -1, 3)), d_->formation = 0;   // 0x1408F08C0
      else return;
      show(now);
    } else if (in.back) {
      d_->leave(now);
    } else if (in.confirm) {
      switch (focus_) {
        case 0: d_->pages.open(std::make_shared<TacticsPage>(d_, now)); return;
        case 1: open_team_sheet(d_, now); return;
        case 2: d_->pages.open(std::make_shared<RolesPage>(d_, now)); return;
        case 3: d_->pages.open(std::make_shared<SupportPage>(d_, now)); return;
        default: d_->pages.open(std::make_shared<DataPage>(d_, now)); return;
      }
    }
  }

 private:
  void show(uint32_t now) override {
    view_.icons(d_->icons);
    view_.pitch(d_->pitch(d_->tactic()));
    if (focus_ == 0) view_.instructions(d_->instructions(d_->tactic()));
    else view_.bench(d_->bench());
    const std::array<std::string, 5> words{d_->tactics_title(), d_->text(d_->look ? kLookLineup : kTeamSheet), d_->text(kPlayerSettings), d_->text(kSupport), d_->text(kData)};
    view_.tiles(focus_, words[focus_], now, d_->plan.tactics.support.switch_preset ? std::optional(d_->block) : std::nullopt, d_->look);
  }
  size_t focus_ = 1;                                         // as the original opens it (0x1408EF700)
};

// One of the two menus lies at the bottom, and the next visit begins with the same one.
void open_menu(Desk desk, bool simple, uint32_t now) {
  ml::set_simple_plan(desk->session.career.world, simple);
  desk->formation = 0;
  desk->pages.close_to(desk->below, now);
  if (simple) desk->pages.open(std::make_shared<SimpleMenuPage>(desk, now));
  else desk->pages.open(std::make_shared<MainPlanPage>(desk, now));
}

}  // namespace

void open_game_plan(Pages& pages, CareerSession& session, const CareerScreens& contents, uint32_t now) {
  const uint32_t club = ml::view::manager_view(session.career.world).club;
  if (!session.career.world.team_of(club)) return;
  const auto desk = std::make_shared<PlanDesk>(pages, session, contents, club, false);
  desk->show_opponent(now);
  open_menu(desk, session.career.world.simple_plan, now);
}
bool open_team_plan(Pages& pages, CareerSession& session, const CareerScreens& contents, uint32_t team, uint32_t now) {
  if (const ml::Team* t = session.career.world.team_of(team); !t || t->roster.empty()) return false;
  pages.open(std::make_shared<MainPlanPage>(std::make_shared<PlanDesk>(pages, session, contents, team, true), now));
  return true;
}

}  // namespace pes::platform
