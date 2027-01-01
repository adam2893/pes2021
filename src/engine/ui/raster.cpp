#include "ui/raster.h"

#include <algorithm>
#include <cmath>
#include <map>

#include "formats/afp/afp.h"
#include "ui/blur.h"

namespace pes::ui {
namespace {

struct Area { int x0, y0, x1, y1; };
struct Pixels { int width, height; std::vector<uint8_t> rgba; };

// `round`: beyond an edge the picture goes on at its other side; otherwise the edge itself goes on.
void sample(const Pixels& t, double u, double v, double out[4], bool round = false) {
  const double fx = std::floor(u * t.width - 0.5), fy = std::floor(v * t.height - 0.5), ax = u * t.width - 0.5 - fx, ay = v * t.height - 0.5 - fy;
  const auto on = [&](double at, int size) { return round ? int(at - std::floor(at / size) * size) : int(std::clamp(at, 0.0, size - 1.0)); };
  const int x0 = on(fx, t.width), x1 = on(fx + 1, t.width), y0 = on(fy, t.height), y1 = on(fy + 1, t.height);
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
template <class F> void triangle(const Vertex* t, float s, const Canvas& cv, const Area& in, F&& f) {
  double x[3], y[3];
  for (int i = 0; i < 3; ++i) { x[i] = cv.left + double(t[i].x) * s; y[i] = cv.top + double(t[i].y) * s; }
  int o[3] = {0, 1, 2};
  double area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
  if (std::fabs(area) < 1e-9) return;
  if (area < 0) { std::swap(o[1], o[2]); area = -area; }
  const auto edge = [&](int a, int b, double px, double py) { return (x[b] - x[a]) * (py - y[a]) - (px - x[a]) * (y[b] - y[a]); };
  const auto owns = [&](int a, int b) { return y[b] < y[a] || (y[b] == y[a] && x[b] > x[a]); };   // left or top edge
  const auto [xl, xh] = std::minmax_element(x, x + 3);
  const auto [yl, yh] = std::minmax_element(y, y + 3);
  const int x0 = std::max(in.x0, int(std::floor(*xl))), x1 = std::min(in.x1, int(std::ceil(*xh)));
  const int y0 = std::max(in.y0, int(std::floor(*yl))), y1 = std::min(in.y1, int(std::ceil(*yh)));
  for (int py = y0; py < y1; ++py)
    for (int px = x0; px < x1; ++px) {
      double w[3];
      bool inside = true;
      for (int i = 0; i < 3 && inside; ++i) {
        const int a = o[(i + 1) % 3], b = o[(i + 2) % 3];
        const double e = edge(a, b, px + 0.5, py + 0.5);
        inside = e > 0 || (e == 0 && owns(a, b));
        w[o[i]] = e / area;
      }
      if (inside) f(size_t(py) * cv.width + px, w);
    }
}

// The second picture of ui/blur.h, in 8 bits after each step as on a graphics card.
Pixels second_picture(const Canvas& screen) {
  Canvas opaque = screen;
  for (size_t k = 3; k < opaque.rgba.size(); k += 4) opaque.rgba[k] = 1;
  const Pixels from{screen.width, screen.height, opaque.rgba8()};
  Canvas to(screen.width, screen.height);
  for (const BlurStep& b : kBlurSteps) {
    const Pixels& read = b.of_screen ? from : Pixels{to.width, to.height, to.rgba8()};
    const auto t = corners(b, float(to.width), float(to.height));
    const double across = b.across / to.width, down = b.down / to.height;
    for (size_t i = 0; i < t.size(); i += 3)
      triangle(&t[i], 1, to, {0, 0, to.width, to.height}, [&](size_t at, const double w[3]) {
        const double u = w[0] * t[i].u + w[1] * t[i + 1].u + w[2] * t[i + 2].u, v = w[0] * t[i].v + w[1] * t[i + 1].v + w[2] * t[i + 2].v;
        double c[4], sum[4];
        sample(read, u, v, sum);
        if (!b.of_screen) {
          for (double& x : sum) x *= kBlurOwnShare;
          for (const BlurPoint& p : kBlurPoints)
            for (const float side : {-p.away, p.away}) {
              sample(read, u + side * across, v + side * down, c, true);
              for (int k = 0; k < 4; ++k) sum[k] += c[k] * p.share;
            }
        }
        for (int k = 0; k < 4; ++k) to.rgba[at * 4 + size_t(k)] = float(sum[k]);
      });
  }
  return {to.width, to.height, to.rgba8()};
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
  const Area stage{int(cv.left), int(cv.top), std::min(cv.width, int(cv.left) + int(std::ceil(1920 * scale))), std::min(cv.height, int(cv.top) + int(std::ceil(1080 * scale)))};
  std::map<const Image*, Pixels> pictures;
  for (const Draw& d : list) {
    const Pixels* picture = nullptr;
    if (d.image) {
      auto& p = pictures[d.image.get()];
      if (p.rgba.empty()) p = {d.image->width, d.image->height, pixels(*d.image)};
      picture = &p;
    }
    Pixels second;
    std::vector<Vertex> panel;
    if (d.softens) { second = second_picture(cv); panel = softened(d.vertices, cv.left, cv.top, scale, float(cv.width), float(cv.height)); picture = &second; }
    const std::vector<Vertex>& vertices = d.softens ? panel : d.vertices;
    if (d.mask == Mask::close) { std::fill(mask.begin(), mask.end(), uint8_t(0)); continue; }
    for (size_t i = 0; i + 2 < vertices.size(); i += 3) {
      const Vertex* t = &vertices[i];
      triangle(t, scale, cv, stage, [&](size_t at, const double w[3]) {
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
