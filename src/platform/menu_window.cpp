#include "menu_window.h"

#include <algorithm>
#include <cmath>

namespace pes::platform {

uint32_t PictureClock::at(double seconds) {
  const double exact = seconds * 60;
  if (std::fabs(exact - (double(now_) + 1)) <= 0.75) return ++now_;   // the next one is near enough
  return now_ = std::max(now_, uint32_t(std::lround(std::max(exact, 0.0))));
}

}  // namespace pes::platform
