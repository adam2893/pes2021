#include "team/inspire.h"

#include <algorithm>

namespace pes::team {

int inspire_stars(const std::array<int, 108>& fields, int position, Inspires what) {
  const auto has = [&](int field) { return fields[field] != 0; };
  int needed = 83, value = 0;
  switch (what) {
    case Inspires::dribbling: {
      const int dribbling = fields[17], speed = fields[33], balance = fields[37];
      value = int(float(dribbling + speed + balance) / 3.0f + 0.5f);
      if (dribbling < 82 || speed < 82) value -= 2;
      int skills = 0;
      for (const int f : {67, 68, 69, 99, 104, 105}) skills += has(f);
      value += std::min(skills, 3);
      break;
    }
    case Inspires::low_pass:
      if (position <= 3 || position > 8) needed = 82;
      value = fields[21] + 3 * has(107) + 2 * has(79) + has(95);
      break;
    case Inspires::lofted_pass:
      if (position <= 1 || position > 8) needed = 82;
      value = fields[22] + 2 * has(80) + 2 * has(81) + has(84);
      break;
  }
  return value < needed ? 0 : value >= 88 ? 2 : 1;
}

}  // namespace pes::team
