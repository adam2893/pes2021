#include "screens/tournament_view.h"

#include <algorithm>
#include <map>
#include <stdexcept>
#include <utility>

#include "screens/emblems.h"
#include "screens/long_lists.h"
#include "ui/shared_parts.h"

namespace pes::screens {
namespace {

constexpr size_t kPlaces = 32, kSmall = 8;   // places of the layout; and up to how many teams all stand on one side
constexpr int kColumns = 5, kOutermostTies = 16, kFinalColumn = 4;
constexpr float kWidth = 1710, kSmallWidth = 1422, kRowEmblem = 38, kCardEmblem = 75;

// The places of the layout that stay empty with so many teams (the original's tables at 0x14269AE80 and before it).
const std::vector<int>* empty_places(size_t teams) {
  static const std::map<size_t, std::vector<int>> kTables = [] {
    const auto and_from = [](std::vector<int> some, int first) { for (; first < int(kPlaces); ++first) some.push_back(first); return some; };
    return std::map<size_t, std::vector<int>>{
        {2, and_from({0, 1, 3, 4}, 6)}, {3, and_from({0, 3, 4}, 6)}, {4, and_from({0, 3, 4}, 7)}, {5, and_from({0, 4}, 7)},
        {6, and_from({0}, 7)}, {7, and_from({}, 7)}, {8, and_from({}, 8)},
        {9, {0, 1, 3, 4, 6, 7, 8, 9, 11, 12, 14, 15, 16, 17, 19, 20, 22, 23, 24, 27, 28, 30, 31}},
        {10, {0, 1, 3, 4, 6, 7, 8, 11, 12, 14, 15, 16, 17, 19, 20, 22, 23, 24, 27, 28, 30, 31}},
        {11, {0, 1, 3, 4, 6, 7, 8, 11, 12, 14, 15, 16, 17, 19, 20, 23, 24, 27, 28, 30, 31}},
        {12, {0, 1, 3, 4, 7, 8, 11, 12, 14, 15, 16, 17, 19, 20, 23, 24, 27, 28, 30, 31}},
        {13, {0, 1, 3, 4, 7, 8, 11, 12, 14, 15, 16, 17, 19, 20, 23, 24, 27, 28, 31}},
        {14, {0, 1, 3, 4, 7, 8, 11, 12, 15, 16, 17, 19, 20, 23, 24, 27, 28, 31}},
        {15, {0, 1, 3, 4, 7, 8, 11, 12, 15, 16, 19, 20, 23, 24, 27, 28, 31}},
        {16, {0, 3, 4, 7, 8, 11, 12, 15, 16, 19, 20, 23, 24, 27, 28, 31}},
        {18, {0, 3, 4, 7, 8, 12, 15, 16, 19, 20, 23, 24, 28, 31}},
        {20, {0, 3, 7, 8, 12, 15, 16, 19, 23, 24, 28, 31}},
        {24, {0, 4, 8, 12, 16, 20, 24, 28}}, {28, {0, 8, 16, 24}}, {30, {0, 31}}, {32, {}}};
  }();
  const auto t = kTables.find(teams);
  return t == kTables.end() ? nullptr : &t->second;
}

std::string line(int column, int tie) { return "main/window/tLines/tLine_m" + std::to_string(column) + "_" + std::to_string(tie); }

// How the five lines of a tie and its two results look in each of the layout's states (its script: setResult).
enum class State { plain, first_known, second_known, both_known, first_won, second_won, first_won_out, second_won_out };
void mark(ui::Scene& s, int column, int tie, State state) {
  static constexpr const char* kLooks[] = {"_result_default", "_result_win", "_result_lose", "_result_winning"};
  static constexpr int kStates[][7] = {{0, 0, 0, 0, 0, 0, 0}, {3, 0, 0, 0, 0, 0, 0}, {0, 3, 0, 0, 0, 0, 0}, {3, 3, 0, 0, 0, 0, 0},
                                       {3, 1, 3, 2, 3, 3, 2}, {1, 3, 2, 3, 3, 2, 3}, {1, 1, 1, 2, 1, 1, 2}, {1, 1, 2, 1, 1, 2, 1}};
  static constexpr const char* kParts[] = {"line_0", "line_1", "line_2", "line_3", "line_4", "score_0", "score_1"};
  for (size_t i = 0; i < 7; ++i) {
    int look = kStates[size_t(state)][i];
    if (column == kFinalColumn && ((state == State::first_won && i == 3) || (state == State::second_won && i == 2))) look = 1;
    if (column == kFinalColumn && ((state == State::first_won && i == 6) || (state == State::second_won && i == 5))) look = 1;
    s.part(line(column, tie) + "/" + kParts[i]).label = kLooks[look];
  }
}

void card(ui::Library& lib, ui::Scene& s, const std::string& path, uint32_t title, const std::optional<TournamentView::Card>& c) {
  s.part(path + "/matchName").text = std::string(lib.text(title).value_or(""));
  s.part(path + "/score_hyphen").text = "-";
  for (size_t side = 0; side < 2; ++side) {
    const std::string half = path + "/c_matchCard_" + std::to_string(side), score = half + "/score_" + std::to_string(side);
    s.part(half + "/emblem").file = c ? team_emblem(lib, c->emblems[side], kCardEmblem, Ground::light) : team_emblem(lib, 0, kCardEmblem, Ground::light);
    s.part(score).visible = c && c->goals;
    if (!c || !c->goals) continue;
    s.part(score).text = (*c->goals)[side];
    s.part(half).label = c->winner == int(side) ? "score_active" : "score_inactive";
  }
}

}  // namespace

std::vector<int> TournamentView::places(size_t teams) {
  std::vector<int> out;
  if (const std::vector<int>* empty = empty_places(teams))
    for (int p = 0; p < int(kPlaces); ++p) if (std::find(empty->begin(), empty->end(), p) == empty->end()) out.push_back(p);
  return out;
}

TournamentView::TournamentView(ui::Library& lib, const Contents& c)
    : scene_((lib.open("common/menu/general/tournament.bin"), lib.open(lib.language() + "/menu/system/cmnIcon.bin"), lib), c.teams.size() > kSmall ? "tournamentBoth" : "tournamentSingle") {
  constexpr uint32_t kTitle = 1703973, kFinal = 60948509, kThirdPlace = 1638433;   // texts of the game
  const std::vector<int> places = TournamentView::places(c.teams.size());
  if (places.empty()) throw std::invalid_argument("tournament table: no places for so many teams");
  const float width = c.teams.size() > kSmall ? kWidth : kSmallWidth;
  ui::headline(scene_, "main/window/headline", c.title.empty() ? std::string(lib.text(kTitle).value_or("")) : c.title, width, true);
  if (c.pages > 1) ui::page_switch(scene_, "main/window/headline", width, c.page, c.pages);
  scene_.part("main/window").label = "btn_off";
  scene_.part("main/window/p_btn").visible = false;

  scene_.part("main/window/p_team").label = "numTeams_" + std::to_string(c.teams.size());
  std::vector<bool> taken(kPlaces);
  for (const int p : places) taken[size_t(p)] = true;
  for (size_t p = 0; p < kPlaces; ++p) scene_.part("main/window/p_team/c_team_" + std::to_string(p)).visible = taken[p];
  for (size_t i = 0; i < c.teams.size(); ++i) {
    const Team& t = c.teams[i];
    const std::string row = "main/window/p_team/c_team_" + std::to_string(places[i]);
    scene_.part(row + "/teamName").text = t.name;
    scene_.part(row + "/teamName").visible = t.known;
    if (t.known) scene_.part(row + "/emblem").file = team_emblem(lib, t.emblem, kRowEmblem, Ground::light);
    else scene_.part(row + "/emblem").visible = false;
    mark_own(scene_, row + "/iconUserHighlight", t.own);
  }

  // A tie's lines are there when a team can come from both halves of its places; how long each of the two is depends on whether that is a team
  // or the winner of another tie.
  for (int column = 0; column < kFinalColumn; ++column) {
    const int half = 1 << column;
    for (int tie = 0; tie < kOutermostTies >> column; ++tie) {
      const auto first = taken.begin() + 2 * half * tie;
      const auto upper = std::count(first, first + half, true), lower = std::count(first + half, first + 2 * half, true);
      ui::Part& p = scene_.part(line(column, tie));
      p.visible = upper && lower;
      // The layout stands still on one of four frames; for the upper and the lower half: short short, long short, long long, short long.
      const bool long_upper = column > 0 && upper == 1, long_lower = column > 0 && lower == 1;
      p.frame = long_upper ? long_lower ? 2 : 1 : long_lower ? 3 : 0;
    }
  }

  if (c.teams.size() <= kSmall) scene_.part(line(kFinalColumn, 0)).visible = false;   // it joins the halves of the large table (seen with four teams)

  for (const Tie& t : c.ties) {
    if (t.team >= places.size() || t.column < 0 || t.column >= kColumns) continue;
    const int tie = places[t.team] >> (t.column + 1);
    const State state = t.winner < 0 ? t.known[0] && t.known[1] ? State::both_known : t.known[0] ? State::first_known : State::second_known
                        : t.winner == 0 ? t.winner_out ? State::first_won_out : State::first_won
                                        : t.winner_out ? State::second_won_out : State::second_won;
    mark(scene_, t.column, tie, state);
    if (t.winner < 0) continue;
    for (size_t side = 0; side < 2; ++side) scene_.part(line(t.column, tie) + "/score_" + std::to_string(side) + "/score_" + std::to_string(t.column)).text = t.goals[side];
    if (c.teams.size() <= kSmall && t.column == 2 && !t.winner_out) mark(scene_, kFinalColumn, 1, State::first_won);   // the champion's own line
  }

  card(lib, scene_, "main/window/p_matchCard_final", kFinal, c.final);
  scene_.part("main/window/p_matchCard_third").visible = c.third_place_match;
  if (c.third_place_match) card(lib, scene_, "main/window/p_matchCard_third", kThirdPlace, c.third);
}

}  // namespace pes::screens
