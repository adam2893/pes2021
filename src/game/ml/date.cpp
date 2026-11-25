#include "ml/date.h"

#include <algorithm>

namespace pes::ml {
namespace {

constexpr int kMonthStart[13] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334, 365};
int64_t days_from_civil(int y, int m, int d) { return int64_t(y) * 365 + kMonthStart[std::clamp(m, 1, 12) - 1] + d - 1; }

}  // namespace

int64_t day_number(uint32_t d) { return days_from_civil(date_year(d), date_month(d), date_day(d)); }

uint32_t date_from_day_number(int64_t z) {
  const int64_t y = (z >= 0 ? z : z - 364) / 365;
  const int doy = int(z - y * 365);
  int m = 1;
  while (m < 12 && doy >= kMonthStart[m]) ++m;
  return make_date(int(y), m, doy - kMonthStart[m - 1] + 1);
}

int day_of_year(uint32_t d) { return int(day_number(d) - days_from_civil(date_year(d), 1, 1)); }

int days_between(uint32_t a, uint32_t b) {
  if (a == b || is_invalid_date(a) || is_invalid_date(b) || !is_supported_date(a) || !is_supported_date(b)) return 0;
  const int64_t d = day_number(a) - day_number(b);
  return int(d < 0 ? -d : d);
}

}  // namespace pes::ml
