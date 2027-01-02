// In which order the pages around a match list an eleven. Evidence: FINDINGS 2027-01-02 (matches outside the career).
#pragma once
#include <array>
#include <cstddef>

namespace pes::menu {

using Eleven = std::array<size_t, 11>;   // places of the formation
// The menu before the match: by position, and equal ones as the Windows C library's qsort leaves them, which the original sorts with (0x140AA9960, 0x140AA5FD0).
Eleven match_menu_order(const std::array<int, 11>& positions);
// The ratings after it: by position, equal ones in the formation's order. As seen; not read.
Eleven ratings_order(const std::array<int, 11>& positions);

}  // namespace pes::menu
