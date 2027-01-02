// The game's own quicksort (0x141E53540). It leaves entries of equal rank in another order than a stable sort would.
#pragma once

#include <cstdint>
#include <utility>

namespace pes::match {

// behind(a, b): a belongs behind b.
template <typename T, typename Behind>
void game_sort(T* first, int32_t count, const Behind& behind) {
  while (count > 1) {
    int32_t low = 0, high = count - 1, middle = count >> 1;
    const auto not_behind = [&](int32_t a, int32_t b) { return !behind(first[a], first[b]); };
    for (;;) {
      if (not_behind(low, middle))
        while (low < middle && not_behind(low, middle)) ++low;
      if (not_behind(middle, high))
        while (middle < high && not_behind(middle, high)) --high;
      if (high <= low) break;
      const int32_t pivot = middle;
      if (low == pivot) middle = high;
      else if (high == pivot) middle = low;
      std::swap(first[low], first[high]);
    }
    if (middle > 1) game_sort(first, middle, behind);
    if (middle + 2 >= count) return;
    first += middle + 1, count -= middle + 1;
  }
}

}  // namespace pes::match
