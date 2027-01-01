#pragma once
// The news report over a career's main menu: at a stop a row of passes looks at what has happened and what is ahead and proposes stories (0x1412EE300 runs
// eight process::InfoNews* classes); the last pass keeps at most eight of them (0x141275C80).
// fidelity: read from the Windows binary, static (probable); the story of 22 August 2020 agrees with a capture of the running original. The draws are not the
// career's own (docs/s1b-obligations.md, S1b-M8).
// Told: the stories before a match 9 to 16, 32 and 33, those of a call-up 87 to 89 and the interest of another club 103. All others are still missing (docs/ui9-plan.md, stage UI-9b).
#include <cstdint>
#include <optional>
#include <vector>

#include "competition/league_order.h"
#include "ml/ml_day.h"
#include "ml/ml_tables.h"

namespace pes::ml {

// Writes World::news for the day the career stands at. Nothing where the tables are missing. Only for careers a person plays.
// last_stop: the date he went on from; kDateInvalid on a career's first day.
void write_news(World& w, const MlTables& t, uint32_t last_stop);

namespace detail {

struct NewsPass {
  const World& w;
  const MlTables& t;
  pes::competition::Xorshift128& rng;
  uint32_t last_stop = kDateInvalid;
  std::vector<NewsItem> found;

  const NewsTables::Row* row(int story, int variant) const;
  // One of the story's variants this mode tells, by chance (0x141337080); none when it has no such.
  std::optional<int> draw_variant(int story);
  // A new story with its texts' numbers and its picture. about: which of the row's picture classes (0x141337330).
  NewsItem& tell(int story, int variant, std::vector<TextValue> title, std::vector<TextValue> body, size_t about = 0);
  // The player's place among the men of his team by rating, 1 = the best (0x141273AD0).
  int place_in_squad(const Team& team, uint32_t player) const;
  // One of the team's `best` men for this match, by chance (0x141273EC0); none for a team without a coach.
  std::optional<uint32_t> speaker(uint32_t team, uint32_t best);
};

void news_before_match(NewsPass& n);   // process::InfoNewsBeforeMatch 0x1412997B0
void news_general(NewsPass& n);        // process::InfoNewsGeneral 0x1412B8AB0
void news_transfers(NewsPass& n);      // process::InfoNewsTransfer 0x1412D9A60

// 0x141275C80 for a career: what the report keeps of the stories found. told: the stories told before, which then come later.
std::vector<NewsItem> select_news(const NewsTables& t, std::vector<NewsItem> found, const std::vector<int>& told, pes::competition::Xorshift128& rng);

}  // namespace detail
}  // namespace pes::ml
