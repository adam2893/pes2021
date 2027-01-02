#include "ml/rules_view.h"

#include <algorithm>
#include <array>

#include "ml/competition_mode.h"
#include "ml/regulation_queries.h"

namespace pes::ml::view {
namespace {

using Words = World::RegWords;
constexpr uint32_t kFormat = 131125, kStandings = 1966263, kCards = 1966264, kPromotion = 1966151, kGroupStage = 4915218, kPlayoffs = 4915226,
                   kQualifying = 60948574, kGroupsAfter = 60948575, kKnockout = 60948500, kReserves = 60948655, kOutline = 73859077, kMatchRules = 5112085,
                   kTeams = 1901065, kSuperCupFormat = 45875513, kEligibility = 42008757;   // headings
constexpr int kMainCup = 2, kSecondCup = 3, kSpanishSecond = 67;                            // competitions with texts of their own

// The rules of one competition: `code` its number in the game's files, `part` the regulation the page was opened for (-1: the whole of it).
class Rules {
 public:
  Rules(const World& w, const MlTables& t, int code, int part) : w_(w), t_(t), code_(code), part_(part >= 0 ? part : stage(3)) {}

  std::vector<RuleTopic> all() {   // 0x140A9D9E0
    const Words* words = reg_of(w_, part_);
    if (code_ >= 70 && code_ <= 72) promotion_playoff();
    else if (words && words->period() == 3) super_cup(*words);
    else if (code_ == 47 || code_ == 97 || (code_ >= 100 && code_ <= 103)) special_match();
    else {
      qualifying();
      groups();
      league(words);
      group_standings();
      knockout(words);
      if (stage(1) >= 0 || stage(5) >= 0) league_standings(words);
      cards();
      promotion(words);
      reserves();
      const auto* row = t_.competitions.kickoff.find(part_);
      if (row && row->eligibility != 0xFFFFFFFFu) add(kEligibility, {{row->eligibility, {}}});
    }
    return std::move(out_);
  }

 private:
  void add(uint32_t title, std::vector<RuleText> texts) { out_.push_back({title, std::move(texts)}); }
  RuleCompetition name(int regulation) const { return {regulation}; }

  int stage(int which) const { return competition_stage(w_, code_, which); }
  static bool of_league(const Words* r) { return r && (r->type == 1 || r->type == 5 || r->type == 6); }

  void qualifying() {   // 0x140A9BE80
    const Words* r = reg_of(w_, stage(0));
    if (!r) return;
    const int teams = int(r->places());
    if (code_ == kMainCup) add(kPlayoffs, {{17957647, {teams}}});
    else if (code_ == 5 || code_ == 6 || code_ == 48 || code_ == 91) add(kQualifying, {{17957717, {teams}}});
  }

  void groups() {   // 0x140A9B6D0
    const Words* r = reg_of(w_, stage(2));
    if (!r || !r->groups()) return;
    const int teams = int(r->places()), groups = int(r->groups()), through = int(r->places_through());
    const int each = teams / groups, matches = (each - 1) * int(r->legs());
    const bool dated = r->date_mode() != 0;
    const std::vector<RuleValue> usual{teams, each, matches, through};
    switch (code_) {
      case kMainCup: add(kGroupStage, {{17957648, usual}}); break;
      case 3: case 8: add(kGroupStage, {{17957715, usual}}); break;
      case 5: case 48: add(kGroupsAfter, {{17957715, usual}}); break;
      case 6: case 91: add(kGroupsAfter, {{17957717, {teams - 1}}}); break;
      case 28: case 29: case 30: case 31: case 32:
        if (groups == 1) add(kGroupStage, {{17957812, {teams, matches, through}}});
        else add(kGroupStage, {{17957714, usual}});
        break;
      case 33: case 34:
        if (dated) add(kGroupStage, {{17957815, usual}});
        else add(kGroupStage, {{17957806, {teams, each, matches, through, code_ == 33 ? 4 : 2}}});
        break;
      case 37: {
        const int entered = int(r->live_teams());
        add(kGroupStage, {{dated ? 17957715u : 17957713u, {entered, entered / groups, (entered / groups - 1) * int(r->legs()), through}}});
        break;
      }
      case 59: case 60: case 61: case 62: case 63: add(0, {}); break;   // an entry without a word, as the original has it
      default: add(kGroupStage, {{dated ? 17957715u : 17957713u, usual}});
    }
  }

  // The regulation itself when it is of the period, else the first that its row of the kick-off table links to (0x1414CA4C0, 0x1414CA610, 0x1414CA760, 0x1414CA8B0).
  int linked(int regulation, int period) const {
    const auto is = [&](int id) { const Words* r = reg_of(w_, id); return r && r->period() == period; };
    const auto* row = t_.competitions.kickoff.find(regulation);
    if (!row || !reg_of(w_, regulation)) return -1;
    if (is(regulation)) return regulation;
    for (const int link : row->links) if (const auto* to = t_.competitions.kickoff.find(link); to && is(to->id)) return to->id;
    return -1;
  }

  void league(const Words* r) {   // 0x140A9B310
    if (!of_league(r)) return;
    int teams = int(r->may_enter() ? r->live_teams() : r->places());
    const auto show = [&](uint32_t text, int first, int second) {
      std::vector<RuleValue> values;
      if (teams) values.push_back(teams);
      if (teams && first) values.push_back(first);
      if (teams && first && second) values.push_back(second);
      add(kFormat, {{text, std::move(values)}});
    };
    if (r->period() == 6) {   // a season in two halves
      teams = int(r->live_teams());
      const int first = linked(part_, 7);
      const Words* half = reg_of(w_, first);
      const int filed = half ? filed_rounds(w_, first) : 0, rounds = filed || !half || !teams ? filed : (teams - 1) * int(half->legs());
      show(linked(part_, 9) >= 0 ? 17957823 : 17957822, rounds, linked(part_, 8) >= 0 ? rounds : 0);   // the second half is told by the first one's rounds
      return;
    }
    if (r->period() == 9 || r->period() == 10) { show(17957643, 0, 0); return; }
    if (const auto* row = t_.competitions.kickoff.find(part_); row && row->format != 0xFFFFFFFFu) { add(kFormat, {{row->format, {}}}); return; }
    if (r->period() == 8) if (const Words* whole = reg_of(w_, linked(part_, 6))) teams = int(whole->live_teams());
    const int filed = filed_rounds(w_, part_);
    show(r->legs() == 2 ? 17957457 : 17957810, filed ? filed : (teams % 2 ? teams : teams - 1) * int(r->legs()), 0);
  }

  std::vector<RuleText> order_of(const Words* r) const {   // how clubs level on points are told apart
    std::vector<RuleText> texts;
    if (const uint32_t text = standings_order_text(r ? r->w2f8 : 0)) texts.push_back({text, {}});
    if (code_ == 33 || code_ == 34) texts.push_back({17957805, {}, 2});
    return texts;
  }
  void group_standings() {   // 0x140A9BC80
    const int at = stage(2);
    const bool known = code_ == 2 || code_ == 3 || code_ == 5 || code_ == 6 || code_ == 8 || code_ == 48 || code_ == 91;
    if ((at >= 0 || known) && code_ != 6 && code_ != 91) add(kStandings, order_of(reg_of(w_, at)));
  }
  void league_standings(const Words* part) {   // 0x140A9C3F0
    if (part && !of_league(part)) return;
    const int first = stage(1);
    add(kStandings, order_of(reg_of(w_, first >= 0 ? first : stage(5))));
  }

  void knockout(const Words* part) {   // 0x140A9D190
    const Words* r = reg_of(w_, stage(3));
    if (!r || of_league(part)) return;
    const bool after_groups = stage(2) >= 0;
    int teams = int(!after_groups && r->may_enter() ? r->live_teams() : r->places());
    if (after_groups && code_ == 37) { const Words* groups = reg_of(w_, 47); teams = groups ? int(groups->groups() * groups->places_through()) : 0; }
    const uint32_t format = r->date_mode() == 0 ? 17957654 : r->date_mode() == 1 ? (code_ == kSecondCup ? 17957761 : 17957655) : 17957643;
    add(after_groups ? kKnockout : kFormat, {{format, {teams}}, {r->third_place_match() ? 17957579u : 17957571u, {}}});
  }

  void cards() {   // 0x140A9B130
    int at = part_;
    for (const int which : {2, 3, 1, 5, 0}) if (at < 0) at = stage(which);
    if (at < 0) return;
    const auto rule = t_.competitions.card_rules.find(at);
    const bool chosen = w_.mode.kind != World::Mode::Kind::career && own_rules(w_.mode);
    out_.push_back(card_rules_of_type(chosen ? w_.mode.cards : rule == t_.competitions.card_rules.end() ? 0 : size_t(rule->second)));
  }

  void promotion(const Words* part) {   // 0x140A9BF90
    if (stage(1) < 0 && stage(5) < 0 && stage(6) < 0) return;
    if (part && !of_league(part)) return;
    const auto* row = t_.competitions.kickoff.find(part_);
    const RuleValue league = name(part_);
    switch (code_) {
      case 9: case 10: case 11: case 12: case 21: add(kPromotion, {{17957858, {league, row ? row->relegated : 0}}}); break;
      case 66: add(kPromotion, {{17957781, {league}}}); break;
      case kSpanishSecond: add(kPromotion, {{17957782, {league}}}); break;
      case 68: case 90: add(kPromotion, {{17957857, {league, row ? row->promoted : 0}}}); break;
      case 69: add(kPromotion, {{17957784, {league}}}); break;
      default: add(kPromotion, {{17957785, {}}});
    }
  }

  void reserves() {   // 0x140A9C6B0
    if (code_ != kSpanishSecond) return;
    std::vector<uint32_t> clubs;
    if (const auto table = w_.reg_teams.find(80); table != w_.reg_teams.end())
      for (const uint32_t handle : table->second)
        if (const Team* club = w_.team_of(handle); club && club->parent != 0xFFFFFFFFu) clubs.push_back(handle);
    if (clubs.empty()) { add(kReserves, {{17957795, {name(19)}}, {17957796, {name(80)}}}); return; }
    std::vector<RuleText> texts{{17957797, {name(80)}}};   // the sentence about the first division is lost here in the original too
    for (const uint32_t club : clubs) texts.push_back({0, {RuleClub{club}}});
    add(kReserves, std::move(texts));
  }

  void promotion_playoff() {   // 0x140A9C2D0
    add(kTeams, {{uint32_t(17957789 + code_ - 70), {}}});
    add(kFormat, {{uint32_t(17957792 + code_ - 70), {}}});
  }

  void super_cup(const Words& r) {   // 0x140A9CE70
    const auto from = t_.competitions.supercup_shown.find(part_);
    if (from != t_.competitions.supercup_shown.end() && reg_of(w_, from->second[0]) && reg_of(w_, from->second[1])) {
      std::vector<RuleText> texts{{17957798, {name(from->second[0]), name(from->second[1])}}};
      if (reg_of(w_, from->second[2])) texts.push_back({17957800, {name(from->second[2])}});
      add(kTeams, std::move(texts));
    }
    if (r.penalties() && (r.date_mode() != 2 || r.extra_time())) add(kSuperCupFormat, {{r.date_mode() == 2 ? 17957803u : r.extra_time() ? 17957804u : 17957802u, {}}});
  }

  void special_match() {   // 0x140A9CC80; a farewell match of the career of one player has another text there
    if (code_ == 47 || code_ == 97) {
      add(kOutline, {{17957818, {}}});
      add(kMatchRules, {{17957819, {}}});
    } else if (code_ == 103) {
      int first = -1;
      for (const auto& [id, _] : w_.regs) if (const Words* r = reg_of(w_, id); first < 0 && r && r->kind == 1) first = id;
      add(kOutline, {{17957817, {name(first)}}});
      add(kMatchRules, {{17957802, {}}});
    } else {
      add(kOutline, {{17957816, {}}});
      if (stage(1) >= 0 || stage(5) >= 0) league_standings(reg_of(w_, part_));
    }
  }

  const World& w_;
  const MlTables& t_;
  int code_, part_;
  std::vector<RuleTopic> out_;
};

}  // namespace

uint32_t standings_order_text(uint32_t type) {
  constexpr std::array<uint32_t, 9> kOrders{17957769, 17957460, 17957472, 17957644, 17957464, 17957711, 17957768, 17957770, 17957821};   // 0x142668D20
  return type < kOrders.size() ? kOrders[type] : 0;
}

RuleTopic card_rules_of_type(size_t type) {
  constexpr std::array<uint32_t, 1 + kCardTypes> kYellow{0, 17957775, 17957774, 17957776, 17957772, 17957773, 17957771, 17957777};    // 0x142668EC0
  constexpr std::array<uint32_t, 1 + kCardTypes> kRed{0, 17957779, 17957778, 17957778, 17957778, 17957778, 17957778, 17957778};       // 0x142668EE0
  RuleTopic topic{kCards, {}};
  if (type < kYellow.size()) topic.yellow = kYellow[type], topic.red = kRed[type];
  return topic;
}

std::vector<RuleTopic> competition_rules(const World& w, const MlTables& t, const ListedCompetition& c) {
  const Words* words = reg_of(w, c.competition);
  return words ? Rules(w, t, words->kind, c.whole ? -1 : c.competition).all() : std::vector<RuleTopic>{};
}

}  // namespace pes::ml::view
