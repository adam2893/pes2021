#pragma once
// A story of the report over a career's main menu, as the career keeps it (ml/news.h writes them).
#include <cstddef>
#include <cstdint>
#include <vector>

#include "ml/text_line.h"

namespace pes::ml {

// What stands beside a story. 1 to 44 are scenes with players the original builds in 3D.
struct NewsPicture {
  static constexpr int kMatch = 0;         // taken in the match just played
  static constexpr int kLastScene = 44;
  static constexpr int kCompetition = 45;  // the competition's picture
  static constexpr int kTeam = 46;         // a team's badge
  static constexpr int kStock = 47;        // one of four fixed pictures
  static constexpr int kNone = 49;
};

struct NewsItem {
  int story = 0, variant = 0;              // the row of NewsTables that tells it
  int picture = NewsPicture::kNone;
  TextLine title, body, quote;             // quote: text 0 when nobody speaks
  uint32_t team = 0xFFFFFFFFu, other_team = 0xFFFFFFFFu;
  uint32_t player = 0xFFFFFFFFu, other_player = 0xFFFFFFFFu;  // the pictures' players, as indices
  int reg = -1;                            // the competition told about
  bool operator==(const NewsItem&) const = default;
};
inline constexpr size_t kNewsItems = 8;

}  // namespace pes::ml
