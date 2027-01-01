// The course of a player's rating: what the original's development sheet draws. A player of the user's club has his rating noted at every half year of
// his life (World::TrainingEntry::ratings); the years before he had an entry are worked back from his age and his growth, the years to come are the
// daily growth run ahead on a copy. Read from 0x140CCC5D0 (the sheet), 0x1415352E0, 0x1415310B0, 0x141531160 (the table), 0x1415336B0 (ahead) and
// 0x141532D10 (back); FINDINGS 2027-01-01 "development sheet". No draws; nothing in the career reads it.
#pragma once
#include <cstdint>
#include <vector>

#include "ml/ml_day.h"

namespace pes::ml {

struct RatingCourse {
  // Half years from 1 January of `first_age` on; 0 where there is nothing.
  static constexpr size_t kPoints = 13;
  int first_age = 0;                    // three years ago
  float within = 0;                     // how much of the present half year has passed, 0 to 5/6
  int now = 0;                          // his rating today
  std::vector<int> actual;              // the half years so far, the present one last
  std::vector<int> expected, training;  // kPoints each: from the present half year on (there: today's); empty when the sheet does not show the curve
};

RatingCourse rating_course(const World& w, const DevelopmentTables& t, uint32_t player);

// A new entry's table: every half year up to now worked back. Does nothing for a player without an entry or whose table is there.
void start_ratings(World& w, const DevelopmentTables& t, uint32_t player);
// 1 January and 1 July, after the season's development: today's rating of everyone with an entry.
void note_ratings(World& w, const DevelopmentTables& t);

}  // namespace pes::ml
