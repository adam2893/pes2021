#include "training_pages.h"

#include <array>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "ml/career_texts.h"
#include "ml/player_card.h"
#include "ml/player_search.h"
#include "ml/training_view.h"
#include "ml/user_training.h"
#include "screens/player_parts.h"
#include "screens/training_view.h"
#include "squad_page.h"

namespace pes::platform {
namespace {

namespace view = pes::ml::view;
using screens::SkillTrainingView;
using screens::TrainingView;
using view::Field;

// Texts of the game.
constexpr uint32_t kConfirm = 0x6C0023, kReturn = 0x6C0029, kNo = 0x6C0007, kYes = 0x6C0006, kOk = 0x6C0019;
constexpr uint32_t kFocusPointsLeft = 42008608, kDays = 1704342, kDaysLeft = 3342459, kOver = 3342462, kOrHigher = 3342460, kAlreadyHas = 3342461, kRemark = 1639034,
                   kInTraining = 3342468, kOthers = 36765717, kSelectPlayer = 17694878, kNobody = 17694879, kSuspend = 17694880;

ui::Scene club_head(Pages& pages, const CareerSession& s, const CareerScreens& contents) {
  const uint32_t team = view::manager_view(s.career.world).club;
  return screens::team_header(pages.lib(), view::team_id(team), contents.club(team));
}

class TrainingPage : public Page {
 public:
  TrainingPage(Pages& pages, CareerSession& session, const CareerScreens& contents, uint32_t player, bool youth, view::Training training, std::function<void(uint32_t)> then, uint32_t now)
      : pages_(pages), s_(session), then_(std::move(then)), player_(player), card_(view::player_card(session.career.world, session.tables, player)), points_(training.points),
        view_(pages.lib(), session.names.listed_player(session.career.world, player), kinds(), size_t(training.kind), now) {
    if (!youth) head_.emplace(club_head(pages, session, contents));
    abilities();
  }

  void act(const MenuInput& in, uint32_t now) override {
    if (on_areas_ && in.step && view_.focus() < TrainingView::kOk && (in.step->direction == ui::Direction::left || in.step->direction == ui::Direction::right)) {
      int& points = points_[view_.focus()];
      const int more = points + (in.step->direction == ui::Direction::right ? 1 : -1);
      if (more < 0 || (more > points && left() == 0)) return;
      points = more;
      view_.points(points_, now);
      abilities();
      return;
    }
    if (in.step) { if (view_.move(*in.step, now) && !on_areas_) abilities(); return; }
    if (in.back && on_areas_) { on_areas_ = false; view_.kinds(ml::kFocusedTraining, now); return; }
    if (in.back) { pages_.close(now); return; }
    if (!in.confirm) return;
    if (on_areas_) { if (view_.focus() == TrainingView::kOk) take(ml::kFocusedTraining, now); return; }
    const int kind = int(view_.focus());
    if (kind == ml::kFocusedTraining) areas(now);
    else if (ml::training_kind_allowed(s_.career.world, player_, kind, s_.tables.development.training)) take(kind, now);
  }
  ui::DrawList draw(uint32_t now, bool covered) const override {
    ui::DrawList out;
    const auto add = [&](ui::DrawList d) { out.insert(out.end(), std::make_move_iterator(d.begin()), std::make_move_iterator(d.end())); };
    if (head_) add(head_->draw(now));
    if (on_areas_) add(ui::information_bar(pages_.lib(), "", {{pages_.text(kFocusPointsLeft), std::to_string(left())}}).draw(now));
    add(view_.draw(now, nullptr, covered));
    return out;
  }
  std::vector<ui::ButtonHint> hints() const override {
    std::vector<ui::ButtonHint> out{{ui::kReturnButton, pages_.text(kReturn)}};
    if (!on_areas_ || view_.focus() == TrainingView::kOk) out.insert(out.begin(), {ui::kConfirmButton, pages_.text(kConfirm)});
    return out;
  }
  Behind behind() const override { return head_ ? Behind::moving : Behind::named; }

 private:
  std::vector<TrainingView::Kind> kinds() const {
    std::vector<TrainingView::Kind> out;
    for (int k = 0; k <= ml::kFocusedTraining; ++k)
      out.push_back({pages_.text(ml::training_kind_text(k)), k == ml::kFocusedTraining || ml::training_kind_allowed(s_.career.world, player_, k, s_.tables.development.training)});
    return out;
  }
  int left() const {
    int n = ml::kFocusPoints;
    for (const int p : points_) n -= p;
    return n;
  }
  void areas(uint32_t now) {
    on_areas_ = true;
    std::array<std::string, TrainingView::kAreas> names;
    for (size_t i = 0; i < names.size(); ++i) names[i] = pages_.text(ml::training_area_text(int(i)));
    view_.areas(pages_.text(ml::training_kind_text(ml::kFocusedTraining)), names, points_, ml::kFocusPoints, now);
  }
  // What the training with the focus does for each of his abilities.
  void abilities() {
    const auto& d = s_.tables.development;
    const view::Training shown{on_areas_ ? ml::kFocusedTraining : int(view_.focus()), points_};
    std::vector<TrainingView::Ability> out;
    for (size_t i = 0; i < d.dev.ability_ids.size(); ++i) {
      const Field f = Field(d.dev.ability_ids[i]);
      const int value = view::written_ability(card_.player, f);
      auto& a = out.emplace_back(TrainingView::Ability{pages_.text(ml::player_field_text(int(f))), std::to_string(value), view::ability_class(f, value), view::training_arrows(d, i, shown), {}});
      if (f != Field::WeakFootUsage) a.progress = double(card_.progress[size_t(f)]) / view::kFullBar;
    }
    view_.abilities(out);
  }
  // Points that were given stay with him, whatever training he gets.
  void take(int kind, uint32_t now) {
    ml::World& w = s_.career.world;
    ml::set_focused_training(w, player_, points_);
    if (kind != ml::kFocusedTraining) ml::set_training_kind(w, player_, kind, s_.tables.development.training);
    s_.unsaved = true;
    const auto then = std::move(then_);   // the page is gone after the next line
    pages_.close(now);
    then(now);
  }

  Pages& pages_;
  CareerSession& s_;
  std::function<void(uint32_t)> then_;
  uint32_t player_;
  view::PlayerCard card_;
  std::array<int, TrainingView::kAreas> points_;
  bool on_areas_ = false;
  std::optional<ui::Scene> head_;               // the club's; over a youth the game's name
  TrainingView view_;
};

class SkillTrainingPage : public Page {
 public:
  SkillTrainingPage(Pages& pages, CareerSession& session, const CareerScreens& contents, uint32_t now)
      : pages_(pages), s_(session), contents_(contents), head_(club_head(pages, session, contents)),
        view_(pages.lib(), rows(), trained() ? trained()->skill : 0, now) { details(); }

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step) { if (view_.move(*in.step, now)) details(); return; }
    if (in.back) { pages_.close(now); return; }
    if (!in.confirm) return;
    const auto now_trained = trained();
    if (!now_trained) { choose(now); return; }
    const bool same = now_trained->skill == view_.focus();
    pages_.ask({"", pages_.text(kSuspend), {{pages_.text(kNo)}, {pages_.text(kYes)}}}, [this, same, player = now_trained->player](size_t answer, uint32_t then) {
      if (answer != 1) return;
      if (same) set(player, ml::kNoSkill, then);
      else choose(then);
    }, 0, now);
  }
  ui::DrawList draw(uint32_t now, bool covered) const override {
    ui::DrawList out = head_.draw(now), page = view_.draw(now, nullptr, covered);
    out.insert(out.end(), std::make_move_iterator(page.begin()), std::make_move_iterator(page.end()));
    return out;
  }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kConfirmButton, pages_.text(kConfirm)}, {ui::kReturnButton, pages_.text(kReturn)}}; }
  Behind behind() const override { return Behind::moving; }

 private:
  const ml::DevelopmentTables& tables() const { return s_.tables.development; }
  std::optional<view::SkillInTraining> trained() const { return view::skill_in_training(s_.career.world, tables()); }
  std::string name(uint32_t player) const { return s_.names.listed_player(s_.career.world, player); }
  std::vector<SkillTrainingView::Row> rows() const {
    std::vector<SkillTrainingView::Row> out;
    for (const int id : tables().dev.skill_ids) out.push_back({pages_.text(ml::player_field_text(id)), false});
    if (const auto t = trained()) out[t->skill].ticked = true;
    return out;
  }

  void choose(uint32_t now) {
    const size_t skill = view_.focus();
    std::vector<uint32_t> players = view::skill_candidates(s_.career.world, tables(), skill);
    const bool some = !players.empty();
    pages_.ask({"", pages_.text(some ? kSelectPlayer : kNobody), {{pages_.text(kOk)}}}, [this, some, skill, players = std::move(players)](size_t, uint32_t then) {
      if (some) open_skill_players(pages_, s_, contents_, players, [this, skill](uint32_t player, uint32_t at) { set(player, tables().dev.skill_ids[skill], at); }, then);
    }, std::nullopt, now);
  }
  void set(uint32_t player, int field, uint32_t now) {
    if (!ml::set_skill_training(s_.career.world, player, field)) return;
    s_.unsaved = true;
    view_.rows(rows(), now);
    details();
  }

  void details() {
    const size_t skill = view_.focus();
    const auto now_trained = trained();
    const bool here = now_trained && now_trained->skill == skill;
    const auto& w = s_.career.world;
    SkillTrainingView::Details d;
    d.name = pages_.text(ml::player_field_text(tables().dev.skill_ids[skill]));
    d.help = pages_.text(view::skill_help_text(skill));
    for (const uint32_t t : view::skill_command_texts(tables(), skill)) d.command += (d.command.empty() ? "" : "\n") + ui::pad_text(pages_.text(t));
    const std::string days = std::to_string(view::skill_days(tables(), skill));
    d.period = here ? s_.names.text(kDaysLeft, {days, std::to_string(now_trained->days_left)}) : s_.names.text(kDays, {days});
    for (const auto& c : view::skill_conditions(tables(), skill)) {
      const std::string field = pages_.text(ml::player_field_text(c.field)), least = std::to_string(c.least);
      using Kind = view::SkillCondition::Kind;
      d.conditions.push_back(c.kind == Kind::age ? s_.names.text(kOver, {least}) : c.kind == Kind::skill ? s_.names.text(kAlreadyHas, {field}) : s_.names.text(kOrHigher, {field, least}));
    }
    std::vector<uint32_t> players = view::skill_candidates(w, tables(), skill);
    if (here) players.insert(players.begin(), now_trained->player);
    constexpr size_t kRows = 4;
    const size_t shown = players.size() > kRows ? kRows - 1 : players.size();
    for (size_t i = 0; i < shown; ++i)
      d.players.push_back({int(view::player_view(w, tables(), players[i]).position), here && i == 0 ? s_.names.text(kRemark, {name(players[i]), pages_.text(kInTraining)}) : name(players[i])});
    if (shown < players.size()) d.others = s_.names.text(kOthers, {std::to_string(players.size() - shown)});
    view_.details(d);
  }

  Pages& pages_;
  CareerSession& s_;
  const CareerScreens& contents_;
  ui::Scene head_;
  SkillTrainingView view_;
};

}  // namespace

void open_training(Pages& pages, CareerSession& session, const CareerScreens& contents, uint32_t player, bool youth, std::function<void(uint32_t)> then, uint32_t now) {
  const auto training = view::training_of(session.career.world, player);
  if (training) pages.open(std::make_shared<TrainingPage>(pages, session, contents, player, youth, *training, std::move(then), now));
}

void open_skill_training(Pages& pages, CareerSession& session, const CareerScreens& contents, uint32_t now) {
  if (view::manager_view(session.career.world).club != view::kNoTeam) pages.open(std::make_shared<SkillTrainingPage>(pages, session, contents, now));
}

}  // namespace pes::platform
