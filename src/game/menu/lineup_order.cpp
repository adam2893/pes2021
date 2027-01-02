#include "menu/lineup_order.h"

#include <algorithm>
#include <numeric>
#include <utility>

namespace pes::menu {
namespace {

// That qsort: up to eight rows by moving the greatest to the end, more by parting them about a middle one that is the median of three. Not stable.
class Qsort {
 public:
  Qsort(Eleven& rows, const std::array<int, 11>& keys) : rows_(rows), keys_(keys) { sort(0, int(rows.size()) - 1); }

 private:
  int compare(int a, int b) const { return keys_[rows_[size_t(a)]] - keys_[rows_[size_t(b)]]; }
  void swap(int a, int b) { std::swap(rows_[size_t(a)], rows_[size_t(b)]); }
  void sort_few(int low, int high) {
    for (; high > low; --high) {
      int greatest = low;
      for (int i = low + 1; i <= high; ++i) if (compare(i, greatest) > 0) greatest = i;
      swap(greatest, high);
    }
  }
  void sort(int low, int high) {
    const int size = high - low + 1;
    if (size <= 8) { sort_few(low, high); return; }
    int middle = low + size / 2;
    if (compare(low, middle) > 0) swap(low, middle);
    if (compare(low, high) > 0) swap(low, high);
    if (compare(middle, high) > 0) swap(middle, high);
    int up = low, down = high;
    for (;;) {
      if (middle > up) do ++up; while (up < middle && compare(up, middle) <= 0);
      if (middle <= up) do ++up; while (up <= high && compare(up, middle) <= 0);
      do --down; while (down > middle && compare(down, middle) > 0);
      if (down < up) break;
      swap(up, down);
      if (middle == down) middle = up;
    }
    ++down;
    if (middle < down) do --down; while (down > middle && compare(down, middle) == 0);
    if (middle >= down) do --down; while (down > low && compare(down, middle) == 0);
    if (low < down) sort(low, down);
    if (up < high) sort(up, high);
  }

  Eleven& rows_;
  const std::array<int, 11>& keys_;
};

Eleven as_they_stand() {
  Eleven e;
  std::iota(e.begin(), e.end(), size_t{0});
  return e;
}

}  // namespace

Eleven match_menu_order(const std::array<int, 11>& positions) {
  Eleven e = as_they_stand();
  Qsort(e, positions);
  return e;
}

Eleven ratings_order(const std::array<int, 11>& positions) {
  Eleven e = as_they_stand();
  std::stable_sort(e.begin(), e.end(), [&](size_t a, size_t b) { return positions[a] < positions[b]; });
  return e;
}

}  // namespace pes::menu
