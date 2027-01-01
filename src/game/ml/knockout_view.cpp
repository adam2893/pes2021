#include "ml/knockout_view.h"

#include <algorithm>

#include "ml/ml_day_internal.h"
#include "ml/regulation_queries.h"

namespace pes::ml::view {
namespace {

constexpr int kFirst = 46, kSecond = 47, kThird = 48, kQuarterFinals = 51, kSemifinals = 52, kFinal = 53, kThirdPlace = 54;   // the numbers of the rounds
constexpr size_t kTiesOnPage = 8;

// The regulation with the knockout rounds; a super cup of two legs is of a type of its own.
int knockout_part(const World& w, const ListedCompetition& c) {
  const World::RegWords* r = reg_of(w, c.competition);
  if (!r || !c.whole) return r ? c.competition : -1;
  const int part = competition_stage(w, r->kind, 3);
  return part >= 0 ? part : competition_stage(w, r->kind, 4);
}

std::vector<TieView> ties_of(const World& w, int reg, int round) {   // in the order of the match table
  std::vector<TieView> out;
  for (const Match& m : w.matches) if (m.reg == reg && m.round == round && m.rules.leg != 1) out.push_back(tie_view(w, m));
  return out;
}

bool all_known(const std::vector<TieView>& ties) { return std::all_of(ties.begin(), ties.end(), [](const TieView& t) { return t.known(); }); }

const Match* a_match(const World& w, int reg, int round) {
  const auto m = std::find_if(w.matches.begin(), w.matches.end(), [&](const Match& x) { return x.reg == reg && x.round == round; });
  return m == w.matches.end() ? nullptr : &*m;
}

void add_pages(RoundsView& out, TextLine title, const std::vector<TieView>& ties) {
  for (size_t first = 0; first < ties.size(); first += kTiesOnPage)
    out.pages.push_back({title, {ties.begin() + long(first), ties.begin() + long(std::min(ties.size(), first + kTiesOnPage))}});
}

bool rounds_of_their_own(const World::RegWords& r) {   // the competitions of 0x140AF9810: by their number, the super cups and the clubs' world cup
  static constexpr std::array<int, 14> kKinds{2, 3, 5, 6, 8, 47, 48, 70, 71, 72, 91, 97, 103, 128};
  constexpr int kSuperCup = 3, kWorldCup = 31;
  return std::find(kKinds.begin(), kKinds.end(), r.kind) != kKinds.end() || r.period() == kSuperCup || r.period() == kWorldCup;
}

// 0x140CA6D40 for a tree of all clubs, 0x140CA8F60 for one from the second round on.
int column_of(int round, size_t teams, int rounds, bool from_second) {
  const bool small = teams <= 8;
  switch (round) {
    case kFirst: return !from_second && rounds <= (small ? 2 : 4);
    case kSecond: return !from_second;
    case kThird: return from_second ? 1 : small ? 2 : 0;
    case kQuarterFinals: return small ? 0 : 2;
    case kSemifinals: return small ? 1 : 3;
    case kFinal: return small ? 2 : 4;
    default: return 0;
  }
}

}  // namespace

RoundsView playoff_rounds(const World& w, const ListedCompetition& c) {
  RoundsView out;
  const World::RegWords* words = reg_of(w, c.competition);
  const int stage = !words ? -1 : c.whole ? competition_stage(w, words->kind, 0) : c.competition;
  if (stage < 0) return out;
  std::vector<TieView> ties;
  const Match* named = nullptr;
  for (const int part : regulation_children(w, stage)) {
    const Match* m = a_match(w, part, kFinal);
    if (!m) break;
    if (!named) named = m;
    const std::vector<TieView> more = ties_of(w, part, kFinal);
    ties.insert(ties.end(), more.begin(), more.end());
  }
  if (named) add_pages(out, round_text(w, *named, false), ties);
  return out;
}

RoundsView knockout_rounds(const World& w, const ListedCompetition& c) {
  RoundsView out;
  const int reg = knockout_part(w, c);
  if (reg < 0) return out;
  const World::RegWords& words = *reg_of(w, reg);
  constexpr uint32_t kFixtures = 0x1A022F;   // a text of the game
  const bool plain = is_super_cup(w, reg) || words.kind == 4 || words.kind == 47 || words.kind == 97 || words.kind == 103;   // 0x140CAAA70
  const std::vector<int> rounds = words.kind == 47 || words.kind == 97 ? std::vector<int>{0}
                                  : words.kind == 3 ? std::vector<int>{kFirst, kSecond, kQuarterFinals, kSemifinals, kFinal}
                                                    : std::vector<int>{kFirst, kQuarterFinals, kSemifinals, kFinal};
  for (const int round : rounds) {
    const Match* m = a_match(w, reg, round);
    if (!m) continue;
    const size_t before = out.pages.size();
    const std::vector<TieView> ties = ties_of(w, reg, round);
    add_pages(out, plain ? TextLine{kFixtures, {}} : round_text(w, *m, false), ties);
    if (all_known(ties)) out.opens = before;   // the latest round with all its teams
  }
  return out;
}

bool shown_as_tree(const World& w, const ListedCompetition& c) {
  const int reg = knockout_part(w, c);
  return reg >= 0 && !rounds_of_their_own(*reg_of(w, reg));
}

TreeView tree_view(const World& w, const ListedCompetition& c) {
  TreeView out;
  const int reg = knockout_part(w, c);
  if (reg < 0) return out;
  const World::RegWords& words = *reg_of(w, reg);
  out.competition = reg;
  out.third_place_match = words.third_place_match();
  if (const auto list = w.reg_teams.find(reg); list != w.reg_teams.end()) out.teams = list->second;
  const bool from_second = out.teams.size() > TreeView::kPlaces;
  if (from_second) {   // 0x140CA8FE0
    out.teams.clear();
    for (const TieView& t : ties_of(w, reg, kSecond)) out.teams.insert(out.teams.end(), t.teams.begin(), t.teams.end());
    const std::vector<TieView> first = ties_of(w, reg, kFirst);
    const auto middle = first.begin() + long((first.size() + 1) / 2);   // 0x140CAA130
    out.first_round = {{first.begin(), middle}, {middle, first.end()}};
    // It opens on the tree once a team of the manager is in it or the first round is over, else where his team plays (0x140CA8BC0).
    const ManagerView m = manager_view(w);
    const auto own = [&](const TieView& t) { return std::any_of(t.teams.begin(), t.teams.end(), [&](uint32_t x) { return x != kNoTeam && (x == m.club || x == m.nation); }); };
    const std::vector<TieView> second = ties_of(w, reg, kSecond);
    if (all_known(second) || std::any_of(second.begin(), second.end(), own)) {
      out.opens = out.first_round.size();
    } else {
      const auto at = std::find_if(first.begin(), first.end(), own);
      out.opens = at != first.end() && first.size() > kTiesOnPage && size_t(at - first.begin()) > first.size() / 2;   // the original's: one too late
    }
  }

  std::vector<uint32_t> beaten;
  struct Round { int number; std::vector<TieView> ties; };
  std::vector<Round> rounds;
  for (int n = from_second ? kSecond : kFirst; n <= kFinal; ++n) if (auto ties = ties_of(w, reg, n); !ties.empty()) rounds.push_back({n, std::move(ties)});
  for (const Round& r : rounds) for (const TieView& t : r.ties) if (t.winner >= 0) beaten.push_back(t.teams[size_t(1 - t.winner)]);
  for (const Round& r : rounds) {
    for (const TieView& t : r.ties) {
      const uint32_t team = t.winner >= 0 ? t.teams[size_t(t.winner)] : t.teams[0] != kNoTeam ? t.teams[0] : t.teams[1];
      const auto place = std::find(out.teams.begin(), out.teams.end(), team);
      if (team == kNoTeam || place == out.teams.end()) continue;
      out.ties.push_back({column_of(r.number, out.teams.size(), filed_rounds(w, reg) - out.third_place_match, from_second), size_t(place - out.teams.begin()), t,
                          t.winner >= 0 && std::find(beaten.begin(), beaten.end(), team) != beaten.end()});
    }
  }
  for (const auto& [round, card] : {std::pair{kFinal, &out.final}, std::pair{kThirdPlace, &out.third}})
    if (const auto ties = ties_of(w, reg, round); !ties.empty() && ties.front().known()) *card = ties.front();
  return out;
}

}  // namespace pes::ml::view
