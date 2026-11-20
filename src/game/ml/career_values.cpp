#include "ml/career_values.h"

#include <algorithm>

namespace pes::ml {

int club_rank_byte(uint32_t rank) {
  if (rank == 0 || rank > 400) return 0;
  if (rank <= 10) return 9;
  if (rank <= 30) return 8;
  if (rank <= 60) return 7;
  if (rank <= 100) return 6;
  return 5 - int((rank - 101) / 60);
}

int fame_rank_term(uint32_t state, bool has_team, int rank_byte) {
  if (state == 2 || state == 6) return 2;
  if (state == 1) return 5;
  if (state == 0 && has_team) return std::min(rank_byte, 9);
  return 0;
}

int creation_fame(int rating, int cls, int k) {
  return std::max(0, (k + (std::min(cls, 7) - 12) * 2) * 50 + rating * 20);
}

int32_t creation_wage(uint32_t stored_wage, const WageInput& in) {
  if (int32_t(stored_wage) > 0) return int32_t(stored_wage);
  return player_value(in);
}

}  // namespace pes::ml
