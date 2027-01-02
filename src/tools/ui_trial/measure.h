// What both renderer trials report in the same way: the difference from the software drawer, and the time of a picture.
#pragma once
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <vector>

#include "ui/raster.h"

namespace pes::ui::trial {

inline constexpr int kWidth = 1920, kHeight = 1080;

// `brightness`: the original's menu shaders write a quarter of it.
inline void compare(const DrawList& list, const std::vector<uint8_t>& got, const char* who, float brightness = 1) {
  Canvas c(kWidth, kHeight);
  for (size_t k = 3; k < c.rgba.size(); k += 4) c.rgba[k] = 1;
  rasterise(list, c);
  for (size_t k = 0; k < c.rgba.size(); ++k) if (k % 4 != 3) c.rgba[k] *= brightness;
  const auto want = c.rgba8();
  size_t over[4] = {};   // pixels differing by more than 0, 1, 2, 8 of 255
  int worst = 0, wx = 0, wy = 0;
  for (size_t p = 0; p < want.size(); p += 4) {
    int d = 0;
    for (size_t k = 0; k < 3; ++k) d = std::max(d, std::abs(int(want[p + k]) - int(got[p + k])));
    const int limit[4] = {0, 1, 2, 8};
    for (int k = 0; k < 4; ++k) over[k] += d > limit[k];
    if (d > worst) worst = d, wx = int(p / 4 % kWidth), wy = int(p / 4 / kWidth);
  }
  const double all = double(want.size() / 4) / 100;
  std::printf("%s against the software drawer: %.3f %% of the pixels differ, %.4f %% by more than 1 of 255, %.4f %% by more than 2, %.4f %% by more than 8; largest %d at %d,%d\n",
              who, double(over[0]) / all, double(over[1]) / all, double(over[2]) / all, double(over[3]) / all, worst, wx, wy);
}

struct Times {
  std::vector<double> ms;
  std::chrono::steady_clock::time_point last;
  void start() { last = std::chrono::steady_clock::now(); }
  void stop() { ms.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - last).count()); }
  void print(const char* what) {
    if (ms.empty()) return;
    std::sort(ms.begin(), ms.end());
    std::printf("%s: median %.3f ms, 99 %% below %.3f ms, longest %.3f ms, %zu pictures\n", what, ms[ms.size() / 2], ms[ms.size() * 99 / 100], ms.back(), ms.size());
  }
};

}  // namespace pes::ui::trial
