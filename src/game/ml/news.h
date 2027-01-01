#pragma once
// The news report over a career's main menu: at a stop a row of passes looks at what has happened and what is ahead and proposes stories (0x1412EE300 runs
// eight process::InfoNews* classes); the last pass keeps at most eight of them (0x141275C80).
// fidelity: read from the Windows binary, static (probable); the story of 22 August 2020 agrees with a capture of the running original. The draws are not the
// career's own (docs/s1b-obligations.md, S1b-M8).
// Told: see the head of each news_*.cpp. All others are still missing (docs/ui9-plan.md, stage UI-9b).
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <vector>

#include "competition/league_order.h"
#include "ml/ml_day.h"
#include "ml/ml_tables.h"

namespace pes::ml {

// Writes World::news for the day the career stands at. Nothing where the tables are missing. Only for careers a person plays.
// last_stop: the date he went on from; kDateInvalid on a career's first day. simulated: he has not played his last match (EditData +0x17893FC).
void write_news(World& w, const MlTables& t, uint32_t last_stop, bool simulated = false);

namespace detail {

// A player's reference as the records of matches and the texts hold it.
inline uint64_t record_ref(const World& w, uint32_t player) { return uint64_t(player) | uint64_t(w.players[player].id30) << 32; }
inline TextValue name_of(const World& w, uint32_t player) { return {TextValue::Kind::Player, record_ref(w, player)}; }

struct NewsPass {
  const World& w;
  const MlTables& t;
  pes::competition::Xorshift128& rng;
  uint32_t last_stop = kDateInvalid;
  std::vector<NewsItem> found;
  bool simulated = false;

  const NewsTables::Row* row(int story, int variant) const;
  // One of the story's variants this mode tells, by chance (0x141337080); none when it has no such.
  std::optional<int> draw_variant(int story);
  // A new story with its texts' numbers and its picture. about: which of the row's picture classes (0x141337330).
  NewsItem& tell(int story, int variant, std::vector<TextValue> title, std::vector<TextValue> body, size_t about = 0);
  // The player's place among the men of his team by rating, 1 = the best (0x141273AD0).
  int place_in_squad(const Team& team, uint32_t player) const;
  // One of the team's `best` men for this match, by chance (0x141273EC0); none for a team without a coach.
  // With `over`, a match: one of those who played 70 minutes of it. not_he: anybody else.
  std::optional<uint32_t> speaker(uint32_t team, uint32_t best, const Match* over = nullptr, std::optional<uint32_t> not_he = {});
  // The one at this place among those who can play, 1 = the best; by chance one of them when they are fewer.
  std::optional<uint32_t> speaker_at(uint32_t team, uint32_t place);
  // The team's best man, also when he cannot play.
  std::optional<uint32_t> best_man(uint32_t team, std::optional<uint32_t> not_he = {}) const;
  // One of the team's three best of this match (without one: of those who can play), and the best of the others. When they are not there and `anybody`,
  // men who did not play it. None when either is missing.
  struct Men { uint32_t speaks, other; };
  std::optional<Men> two_men(uint32_t team, const Match* over, bool anybody = true);
};

// The messages with these ids about players who are there, id by id.
struct Note { const World::Message* m; uint32_t player; };
std::vector<Note> notes_of(const World& w, std::initializer_list<uint32_t> ids);

// The match of the step to this stop, for his club or his nation, once it has a result (World::Job::last_match).
struct HisMatch {
  const Match& m;
  int side;   // his: 0 home, 1 away
  uint32_t own, opponent;
};
std::optional<HisMatch> his_last_match(const World& w);

// The outcomes of the team's matches this season, the latest first (0x141273400): 0 won, 1 lost, 2 drawn. reg -1: of every competition.
std::vector<int> results_of(const World& w, int reg, uint32_t team);

// What kind of competition a story speaks of (0x1412738D0). opening and closing: the halves of a season; the two after them: the title's round of each half.
enum class CompetitionClass {
  league, second_division, opening, closing, opening_title, closing_title, before_split, championship_group, lower_group, cup, super_cup, promotion, continental_cup, continental_super_cup,
  champions_cup, world_selection, other, nations_cup, nations_qualifiers, nations_friendly, other_nations
};
CompetitionClass competition_class(const World& w, int reg);

inline constexpr int kTopMove = 298;              // the story of the league's top move: each player once in a window (World::news_moves)
inline constexpr size_t kMostTopMoves = 90;

void news_after_match(NewsPass& n);    // process::InfoNewsAfterMatch
void news_preseason(NewsPass& n);      // one of its passes: the pre-season tournament
void news_preview(NewsPass& n);        // its last pass: the league season ahead
void news_before_match(NewsPass& n);   // process::InfoNewsBeforeMatch 0x1412997B0
void news_competitions(NewsPass& n);   // process::InfoNewsCompe 0x1412AFE50
void news_titles(NewsPass& n);         // its second half: what his club has won and lost
void news_growth(NewsPass& n);         // process::InfoNewsGrowth 0x1412BCF70
void news_scenes(NewsPass& n);         // process::InfoNewsScenario 0x1412C0EC0
void news_general(NewsPass& n);        // process::InfoNewsGeneral 0x1412B8AB0
void news_transfers(NewsPass& n);      // process::InfoNewsTransfer 0x1412D9A60
void news_market(NewsPass& n);         // the rest of it: other clubs' moves and his own post

// 0x141275C80 for a career: what the report keeps of the stories found. told: the stories told before, which then come later.
std::vector<NewsItem> select_news(const NewsTables& t, std::vector<NewsItem> found, const std::vector<int>& told, pes::competition::Xorshift128& rng);

// 0x1415895E0: the followers a story brings his club, by what it is worth (NewsTables::Row::followers), his league and his place in the ranking of clubs.
int32_t story_followers(const World& w, const MlTables& t, int worth, pes::competition::Xorshift128& rng);

}  // namespace detail
}  // namespace pes::ml
