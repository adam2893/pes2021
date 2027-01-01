#include "player_screens.h"

#include <algorithm>
#include <array>
#include <numeric>
#include <span>

#include "ml/career_texts.h"
#include "ml/general_settings.h"
#include "ml/rating_course.h"
#include "ml/user_growth.h"

namespace pes::platform {
namespace {

namespace view = ml::view;
using view::Field;
using screens::PlayerListView;
using screens::PlayerRows;

// Numbers in the game's text files.
constexpr uint32_t kRating = 1638909, kValue = 1900784, kReleaseFee = 1901294, kAffection = 1900782, kContractEnds = 1704607, kUnavailable = 1704381;
constexpr uint32_t kDays = 1639085, kWeeks = 1704276, kMonths = 42008849, kFinalSeason = 43254219;
constexpr uint32_t kInfo = 1704102, kAbilities = 2162696, kSkills = 1901075, kAttack = 36700343, kDefence = 36700344, kRole = 1835188, kSheet = 1638566, kPosition = 2162693;
constexpr uint32_t kAndPart = 1639034, kPercent = 36831271;
constexpr uint32_t kPlayerSkills = 23068763, kComStyles = 23068765, kAge = 2293765, kHeight = 2293762, kWeight = 2294115, kLeg = 2293790;
constexpr uint32_t kCm = 7078153, kKg = 7078154, kRight = 64880724, kLeft = 64880726, kRoleAndLevel = 1639034, kLevel = 36700660;
constexpr std::array<uint32_t, 3> kRanks{33095869, 33095870, 33095871}, kInspires{3211309, 2359443, 2359442};

screens::PlayerFacts::Graph graph(const CareerSession& s, const view::PlayerCard& p) {
  const auto corners = view::ability_graph(s.tables.development, p.player);
  screens::PlayerFacts::Graph g{};
  for (size_t i = 0; i < g.size(); ++i) g[i] = corners[i] / 100.0;
  return g;
}

int compared(int own, int other) { return (own > other) - (own < other); }

screens::PlayerFacts facts(const CareerSession& s, const CareerScreens& c, const view::PlayerCard& p, const view::PlayerCard* other) {
  screens::PlayerFacts f;
  f.name = s.names.listed_player(s.career.world, p.player.player);
  f.rating = std::to_string(p.player.rating);
  f.position = int(p.player.position);
  const int foot = p.player.field(Field::StrongerFoot);
  f.foot = foot == 0 ? screens::PlayerFacts::Foot::right : foot == 1 ? screens::PlayerFacts::Foot::left : screens::PlayerFacts::Foot::both;
  f.graph = graph(s, p);
  if (other) f.other = graph(s, *other);
  f.pitch = p.positions;
  f.nationality = s.names.country(p.country);
  f.league = p.league < 0 ? "-" : s.names.whole_competition(p.league);
  f.team = c.club(p.player.team);
  f.playing_style = s.names.text(p.playing_style);
  f.age = std::to_string(p.player.age);
  for (size_t i = 0; i < kInspires.size(); ++i) f.inspires[i] = {s.names.text(kInspires[i]), view::inspire_stars(p.player, view::Inspires(i))};
  return f;
}

// The abilities in the original's order, 17 on the first page, 12 and the player's body on the second.
PlayerRows abilities(const CareerSession& s, const view::PlayerCard& p, const view::PlayerCard* other, bool second) {
  using Kind = PlayerRows::Row::Kind;
  const auto& order = s.tables.development.dev.ability_ids;
  PlayerRows out;
  const size_t first = second ? PlayerRows::kMost : 0;
  for (size_t i = first; i < std::min(order.size(), first + PlayerRows::kMost); ++i) {
    const Field f = Field(order[i]);
    const int own = view::written_ability(p.player, f);
    auto& r = out.rows.emplace_back();
    r.kind = p.trains ? Kind::trained : Kind::ability;
    r.name = s.names.text(ml::player_field_text(int(f)));
    r.value = std::to_string(own);
    r.good = view::ability_class(f, own);
    if (f != Field::WeakFootUsage) r.progress = double(p.progress[size_t(f)]) / view::kMostProgress;
    if (!other) continue;
    const int his = view::written_ability(other->player, f);
    r.other = {std::to_string(his), view::ability_class(f, his), compared(own, his)};
  }
  if (!second) return out;
  const auto row = [&](uint32_t name, const auto& write, int own, int his, bool higher) {
    auto& r = out.rows.emplace_back();
    r.kind = Kind::value;
    r.name = s.names.text(name);
    r.value = write(own);
    if (other) r.other = {write(his), 0, higher ? compared(own, his) : 0};
  };
  const auto of = [&](Field f) { return std::pair{p.player.field(f), other ? other->player.field(f) : 0}; };
  const auto [height, his_height] = of(Field::Height);
  const auto [weight, his_weight] = of(Field::Weight);
  const auto [leg, his_leg] = of(Field::StrongerFoot);
  row(kAge, [](int n) { return std::to_string(n); }, p.player.age, other ? other->player.age : 0, true);
  row(kHeight, [&](int n) { return s.names.text(kCm, {std::to_string(n)}); }, height, his_height, true);
  row(kWeight, [&](int n) { return s.names.text(kKg, {std::to_string(n)}); }, weight, his_weight, true);
  row(kLeg, [&](int n) { return s.names.text(n ? kLeft : kRight); }, leg, his_leg, false);
  return out;
}

PlayerRows skills(const CareerSession& s, const view::PlayerCard& p) {
  using Kind = PlayerRows::Row::Kind;
  constexpr int kFirstStyle = 60, kStyles = 7;
  constexpr size_t kSkillRows = 11;   // with the header
  PlayerRows out;
  std::array<int32_t, kStyles> styles;
  std::iota(styles.begin(), styles.end(), kFirstStyle);
  const auto list = [&](uint32_t header, std::span<const int32_t> fields, size_t until) {
    out.rows.push_back({Kind::header, s.names.text(header)});
    for (const int32_t f : fields)
      if (p.player.fields[size_t(f)] == 1) out.rows.push_back({Kind::item, s.names.text(ml::player_field_text(f))});
    while (out.rows.size() < until) out.rows.push_back({Kind::item, "-"});
  };
  list(kPlayerSkills, s.tables.development.dev.skill_ids, kSkillRows);
  list(kComStyles, styles, PlayerRows::kMost);
  return out;
}

screens::PlayerRole role(const CareerSession& s, const view::PlayerCard& p) {
  screens::PlayerRole r;
  r.role = s.names.text(p.role);
  if (p.role_level) r.role = s.names.text(kRoleAndLevel, {r.role, s.names.text(kLevel, {std::to_string(p.role_level)})});
  for (int i = 0; i < 4; ++i) r.personality[size_t(i)] = {s.names.text(view::personality_text(i, false)), s.names.text(view::personality_text(i, true)), (p.personality[size_t(i)] + 100) / 200.0};
  // The career does not keep what he had on the day he joined: shown as if nothing had grown since (register UI-P16).
  r.impact = r.impact_joined = double(p.impact) / view::kMostImpact;
  return r;
}

screens::PlayerPositions positions(const CareerSession& s, const view::PlayerCard& p) {
  // 0x142795DA0: goal, defence, midfield, front; the best rank, the second and the rest.
  static constexpr ui::Colour kColours[4][2] = {{{255, 221, 0, 255}, {136, 120, 9, 255}}, {{44, 208, 255, 255}, {31, 113, 137, 255}}, {{87, 228, 43, 255}, {52, 123, 31, 255}}, {{255, 44, 119, 255}, {136, 31, 69, 255}}};
  screens::PlayerPositions out;
  for (size_t i = 0; i < out.positions.size(); ++i) {
    const int m = p.mastery[i];
    const size_t rank = m >= view::kMostProgress ? 0 : m >= view::kMostProgress / 2 ? 1 : 2, line = i == 0 ? 0 : i < 4 ? 1 : i < 9 ? 2 : 3;
    out.positions[i] = {s.names.text(kRanks[rank]), rank < 2 ? kColours[line][rank] : ui::Colour{128, 128, 128, 255}, double(m) / view::kMostProgress};
  }
  return out;
}

}  // namespace

// 0x14150F630, how long a player is out: days, whole weeks, or months of 31 days, rounded.
std::string out_for(const CareerSession& s, int days) {
  if (days <= 0) return "";
  if (days < 7) return s.names.text(kDays, {std::to_string(days)});
  if (days < 31) return s.names.text(kWeeks, {std::to_string(days / 7)});
  return s.names.text(kMonths, {std::to_string(int(float(days) / 31.0f + 0.5f))});
}

std::string amount(const CareerSession& s, int64_t hundreds) { return s.names.amount(s.career.world, hundreds); }
std::string signed_amount(const CareerSession& s, int64_t hundreds) { return s.names.signed_amount(s.career.world, hundreds); }
std::string salary_amount(const CareerSession& s, int32_t salary) { return amount(s, ml::shown_salary(s.career.world, salary)); }
std::string signed_salary(const CareerSession& s, int32_t salary) { return signed_amount(s, ml::shown_salary(s.career.world, salary)); }
std::string salary_word(const CareerSession& s) { return s.names.text(ml::salary_text(s.career.world)); }

std::vector<std::string> squad_list_titles(const CareerSession& s, bool nation) {
  std::vector<std::string> out;
  for (const uint32_t t : {kRating, 0u, kValue, kReleaseFee, kAffection, kContractEnds, kUnavailable})
    if (!nation || (t != kAffection && t != kContractEnds)) out.push_back(t ? s.names.text(t) : salary_word(s));
  return out;
}

PlayerListView::Row squad_row(const CareerSession& s, const CareerScreens& c, const view::PlayerCard& p, bool nation) {
  using Kind = PlayerListView::Value::Kind;
  PlayerListView::Row r{s.names.listed_player(s.career.world, p.player.player), int(p.player.position), {}};
  r.values.push_back({Kind::rating, std::to_string(p.player.rating), {}});
  r.values.push_back(p.draws_salary ? PlayerListView::Value{Kind::right, salary_amount(s, p.player.salary), {}} : PlayerListView::Value{Kind::middle, "-", {}});
  r.values.push_back({Kind::right, amount(s, p.player.value), {}});
  r.values.push_back({Kind::right, p.release_fee ? amount(s, *p.release_fee) : "", {}});
  if (!nation) r.values.push_back({Kind::blocks, "", std::clamp(p.affection / 10, 0, 10)});
  if (!nation) r.values.push_back({Kind::middle, p.final_season ? s.names.text(kFinalSeason) : p.contract_end ? c.date(p.contract_end) : "-", {}});
  r.values.push_back({Kind::absent, out_for(s, p.player.days_injured), {}});
  return r;
}

screens::Development development(const CareerSession& s, const view::PlayerCard& p, int years, std::string training_words) {
  const ml::RatingCourse c = ml::rating_course(s.career.world, s.tables.development, p.player.player);
  screens::Development d;
  const size_t left_out = 2 * size_t(3 - years);
  const auto part = [&](const std::vector<int>& of) {
    std::vector<float> v;
    for (size_t i = left_out; i < std::min(of.size(), c.kPoints - left_out); ++i) v.push_back(float(of[i]) / 100.0f);
    return v;
  };
  for (size_t i = 0; i < d.ages.size(); ++i) d.ages[i] = c.first_age + (3 - years) + int(i) * years;
  d.now = c.now;
  d.within = c.within;
  d.actual = part(c.actual);
  d.actual.push_back(float(c.now) / 100.0f);
  d.expected = part(c.expected);
  d.training = part(c.training);
  d.training_words = std::move(training_words);
  return d;
}

PlayerPanel player_page(const CareerSession& s, const CareerScreens& c, const view::PlayerCard& p, size_t page, const view::PlayerCard* other) {
  switch (page) {
    case 0: return {s.names.text(kInfo), facts(s, c, p, other)};
    case 1: case 2: return {s.names.text(kAbilities), abilities(s, p, other, page == 2)};
    case 3: return {s.names.text(kSkills), skills(s, p)};
    case kRolePage: return {s.names.text(kRole), role(s, p)};
    case 8: return {s.names.text(kPosition), positions(s, p)};
    case 7: {
      const int more = int(ml::growth_teammate_factor(s.career.world, s.tables.development, p.player.player) * 100.0f + 0.5f);
      std::string words = s.names.text(kTrainingEffect);
      if (more) words = s.names.text(kAndPart, {words, s.names.text(kPercent, {std::to_string(more)})});
      return {s.names.text(kSheet), development(s, p, 3, std::move(words))};
    }
    default: return {s.names.text(page == 4 ? kAttack : kDefence), screens::PlayerPageMissing{}};
  }
}

}  // namespace pes::platform
