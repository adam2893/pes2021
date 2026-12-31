#include "ui/raster.h"

#include <algorithm>
#include <cmath>
#include <map>

#include "formats/afp/afp.h"

namespace pes::ui {
namespace {

struct Pixels { int width, height; std::vector<uint8_t> rgba; };

void sample(const Pixels& t, double u, double v, double out[4]) {
  const double fx = std::clamp(u * t.width - 0.5, 0.0, t.width - 1.0), fy = std::clamp(v * t.height - 0.5, 0.0, t.height - 1.0);
  const int x0 = int(fx), y0 = int(fy), x1 = std::min(x0 + 1, t.width - 1), y1 = std::min(y0 + 1, t.height - 1);
  const double ax = fx - x0, ay = fy - y0;
  const auto px = [&](int x, int y, int k) { return t.rgba[(size_t(y) * t.width + x) * 4 + k] / 255.0; };
  for (int k = 0; k < 4; ++k)
    out[k] = (px(x0, y0, k) * (1 - ax) + px(x1, y0, k) * ax) * (1 - ay) + (px(x0, y1, k) * (1 - ax) + px(x1, y1, k) * ax) * ay;
}

void blend(float* d, const double c[4]) {
  const double a = std::clamp(c[3], 0.0, 1.0), rest = d[3] * (1 - a), out = a + rest;
  if (a <= 0) return;
  for (int k = 0; k < 3; ++k) d[k] = float((std::clamp(c[k], 0.0, 1.0) * a + d[k] * rest) / out);
  d[3] = float(out);
}

// Calls f(pixel index, weights) for each pixel centre in the triangle. A centre on a shared edge belongs to one side only.
template <class F> void triangle(const Vertex* t, float s, const Canvas& cv, F&& f) {
  double x[3], y[3];
  for (int i = 0; i < 3; ++i) { x[i] = double(t[i].x) * s; y[i] = double(t[i].y) * s; }
  int o[3] = {0, 1, 2};
  double area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
  if (std::fabs(area) < 1e-9) return;
  if (area < 0) { std::swap(o[1], o[2]); area = -area; }
  const auto edge = [&](int a, int b, double px, double py) { return (x[b] - x[a]) * (py - y[a]) - (px - x[a]) * (y[b] - y[a]); };
  const auto owns = [&](int a, int b) { return y[b] < y[a] || (y[b] == y[a] && x[b] > x[a]); };   // left or top edge
  const auto [xl, xh] = std::minmax_element(x, x + 3);
  const auto [yl, yh] = std::minmax_element(y, y + 3);
  const int x0 = std::max(0, int(std::floor(*xl))), x1 = std::min(cv.width, int(std::ceil(*xh)));
  const int y0 = std::max(0, int(std::floor(*yl))), y1 = std::min(cv.height, int(std::ceil(*yh)));
  for (int py = y0; py < y1; ++py)
    for (int px = x0; px < x1; ++px) {
      double w[3];
      bool in = true;
      for (int i = 0; i < 3 && in; ++i) {
        const int a = o[(i + 1) % 3], b = o[(i + 2) % 3];
        const double e = edge(a, b, px + 0.5, py + 0.5);
        in = e > 0 || (e == 0 && owns(a, b));
        w[o[i]] = e / area;
      }
      if (in) f(size_t(py) * cv.width + px, w);
    }
}

}  // namespace

std::vector<uint8_t> pixels(const Image& i) {
  if (i.form == Image::Form::rgba) return i.bytes;
  std::vector<uint8_t> stored = i.bytes;
  afp::exchange_bytes(stored);
  return afp::bc3_to_rgba(stored.data(), stored.size(), uint32_t(i.width), uint32_t(i.height));
}

std::vector<uint8_t> Canvas::rgba8() const {
  std::vector<uint8_t> o(rgba.size());
  for (size_t i = 0; i < o.size(); ++i) o[i] = uint8_t(std::lround(std::clamp(rgba[i], 0.f, 1.f) * 255));
  return o;
}

void rasterise(const DrawList& list, Canvas& cv, float scale) {
  std::vector<uint8_t> mask(size_t(cv.width) * cv.height);
  std::map<const Image*, Pixels> pictures;
  for (const Draw& d : list) {
    const Pixels* picture = nullptr;
    if (d.image) {
      auto& p = pictures[d.image.get()];
      if (p.rgba.empty()) p = {d.image->width, d.image->height, pixels(*d.image)};
      picture = &p;
    }
    if (d.mask == Mask::close) { std::fill(mask.begin(), mask.end(), uint8_t(0)); continue; }
    for (size_t i = 0; i + 2 < d.vertices.size(); i += 3) {
      const Vertex* t = &d.vertices[i];
      triangle(t, scale, cv, [&](size_t at, const double w[3]) {
        if (d.mask == Mask::open) { mask[at] = 1; return; }
        if (d.mask == Mask::inside && !mask[at]) return;
        double c[4] = {1, 1, 1, 1};
        if (picture) sample(*picture, w[0] * t[0].u + w[1] * t[1].u + w[2] * t[2].u, w[0] * t[0].v + w[1] * t[1].v + w[2] * t[2].v, c);
        for (int k = 0; k < 4; ++k)
          c[k] = c[k] * (w[0] * t[0].colour[k] + w[1] * t[1].colour[k] + w[2] * t[2].colour[k]) / 255.0 * d.mul[k] + d.add[k];
        blend(&cv.rgba[at * 4], c);
      });
    }
  }
}

}  // namespace pes::ui
