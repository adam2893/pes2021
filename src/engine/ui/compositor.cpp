#include "ui/compositor.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <memory>

namespace pes::ui {
namespace {

struct Mat { double a = 1, b = 0, c = 0, d = 1, e = 0, f = 0; };   // x' = a*u + c*v + e ; y' = b*u + d*v + f
Mat mul(const Mat& p, const Mat& q) {
  return {p.a * q.a + p.c * q.b, p.b * q.a + p.d * q.b, p.a * q.c + p.c * q.d, p.b * q.c + p.d * q.d,
          p.a * q.e + p.c * q.f + p.e, p.b * q.e + p.d * q.f + p.f};
}
Mat of(const afp::Command& s) { return {s.sx, s.rb, s.rc, s.sy, s.x, s.y}; }

struct Cx { double m[4] = {1, 1, 1, 1}, a[3] = {0, 0, 0}; };
Cx mul(const Cx& p, const afp::Command& s) {   // child transform first, then the parent's
  Cx r;
  for (int i = 0; i < 4; ++i) r.m[i] = p.m[i] * s.mul[i] / 255.0;
  for (int i = 0; i < 3; ++i) r.a[i] = s.add[i] / 255.0 * p.m[i] + p.a[i];
  return r;
}

struct PkgCache {
  const afp::Package* pkg;
  std::map<std::string, size_t> plates;
  std::map<size_t, afp::Texture> tex;
};

class Renderer {
 public:
  Renderer(const afp::Package& pkg, const afp::Movie& mv, const RenderOptions& o,
           const std::vector<const afp::Package*>& external, RenderStats& st, Canvas& cv, int nesting)
      : opt_(o), st_(st), cv_(cv), nesting_(nesting), tl_(afp::load_timeline(pkg, mv)), shapes_(afp::decode_shapes(pkg)) {
    pk_.push_back({&pkg, afp::plate_index(pkg), {}});
    for (auto* e : external) pk_.push_back({e, afp::plate_index(*e), {}});
  }

  void run(const Mat& base, const Cx& cx, uint32_t frame) {
    const uint32_t f = local_frame(tl_.root_clip, frame);
    // A movie's own root placements are never slot targets: a slot movie's root instance carries the slot's name
    // (topModeSelectDMM_topMenuIcon's root clip is named topMenuIcon), so binding it would nest the movie into itself.
    for (const auto& [dp, p] : afp::display_list(tl_.root_clip, f)) draw(p.state, base, cx, child_age(frame, f, p.born), 0, false);
  }

 private:
  // Ticks since a child was born: every clip has its own playhead, so a child keeps playing after its parent stops
  // (guess, SWF behaviour). In loop mode the parent replays its frames, so the child restarts with each loop.
  uint32_t child_age(uint32_t parent_age, uint32_t parent_frame, uint16_t born) const {
    return opt_.loop && !opt_.label_stops ? parent_frame - born : parent_age - born;
  }
  uint32_t local_frame(const afp::Clip& c, uint32_t age) const {
    const uint32_t n = std::max<uint32_t>(1, uint32_t(c.frames.size()));
    if (opt_.label_stops && !c.labels.empty()) return label_segment_frame(c, age, opt_.play);
    return opt_.loop ? age % n : std::min(age, n - 1);
  }

  void draw(const afp::Command& s, const Mat& pm, const Cx& pc, uint32_t age, int depth, bool slot_ok = true) {
    if (!s.place() && !s.char_id) return;
    const Mat m = mul(pm, of(s));
    const Cx cx = mul(pc, s);
    if (slot_ok && s.has(5) && nesting_ < 8) {
      if (auto sl = opt_.slots.find(tl_.name_at(s.name_off)); sl != opt_.slots.end()) {
        // shortcut: the slot movie is drawn at its natural size at the instance origin (instance scale and skew
        // dropped; they equal movie size / 100 on every slot checked); upgrade when the C++ slot code is read.
        // Origin (probable, 2026-11-29): the placeholder is a 100 x 100 quad at 0..100 scaled to the movie size, and the
        // movie's root placement maps its stage [-W,0] x [-H,0] onto [0,W] x [0,H], so both cover the same rectangle
        // (topMenuIcon: instance (0,0) x 1.26, root (126,126); alertIcon: (18,42) x 0.18, root (-6,-6) on an 18 x 18 stage).
        // The placeholder's own colour transform is dropped too (guess: the placeholder rects are authored with
        // alpha 0 to stay invisible, e.g. every topMenuIcon instance, so inheriting it hides the attached movie).
        const Slot& d = sl->second;
        for (const auto& mv : d.pkg->movies)
          if (mv.name == d.movie) {
            ++st_.slots;
            Renderer(*d.pkg, mv, opt_, d.external, st_, cv_, nesting_ + 1).run(mul(pm, Mat{1, 0, 0, 1, s.x, s.y}), pc, age);
            return;
          }
        ++st_.unresolved;
        return;
      }
    }
    if (auto it = tl_.clips.find(s.char_id); it != tl_.clips.end()) {
      if (depth > 24) return;
      ++st_.clips;
      const auto& clip = it->second;
      const uint32_t f = local_frame(clip, age);
      for (const auto& [dp, p] : afp::display_list(clip, f)) draw(p.state, m, cx, child_age(age, f, p.born), depth + 1);
      return;
    }
    if (auto nt = tl_.char_names.find(s.char_id); nt != tl_.char_names.end())
      for (auto& pc2 : pk_)
        if (auto pi = pc2.plates.find(nt->second); pi != pc2.plates.end()) { plate(pc2, pi->second, m, cx); return; }
    if (auto sh = shapes_.find(s.char_id); sh != shapes_.end()) { shape(sh->second, m, cx); return; }
    ++st_.unresolved;
  }

  void blend(int x, int y, double r, double g, double b, double a) {
    if (a <= 0) return;
    a = std::min(a, 1.0);
    float* d = &cv_.rgba[(size_t(y) * cv_.w + x) * 4];
    const double da = d[3], oa = a + da * (1 - a);
    if (oa <= 0) return;
    d[0] = float((r * a + d[0] * da * (1 - a)) / oa);
    d[1] = float((g * a + d[1] * da * (1 - a)) / oa);
    d[2] = float((b * a + d[2] * da * (1 - a)) / oa);
    d[3] = float(oa);
  }
  void tint(const Cx& c, double rgba[4]) {
    for (int i = 0; i < 3; ++i) rgba[i] = std::clamp(rgba[i] * c.m[i] + c.a[i], 0.0, 1.0);
    rgba[3] *= c.m[3];
  }

  void plate(PkgCache& pc, size_t pi, const Mat& m, const Cx& cx) {
    const auto& pl = pc.pkg->plates.at(pi);
    const size_t ti = pl.f[0];
    if (ti >= pc.pkg->texture_records.size()) { ++st_.unresolved; return; }
    auto it = pc.tex.find(ti);
    if (it == pc.tex.end()) it = pc.tex.emplace(ti, pc.pkg->decode_texture(ti)).first;
    const afp::Texture& t = it->second;
    // Plate units are half texels with a one-unit border: the sprite is texels ((x0-1)/2, (y0-1)/2)-((x1+1)/2, (y1+1)/2)
    // and one texel is one stage px (areafillBg: six 6x6 tiles fill its 24x12 texture, scale 320 x 6 px = 1920).
    const double x0 = (pl.f[1] - 1) / 2.0, y0 = (pl.f[2] - 1) / 2.0, W = (pl.f[3] + 1) / 2.0 - x0, H = (pl.f[4] + 1) / 2.0 - y0;
    if (W <= 0 || H <= 0) return;
    const double det = m.a * m.d - m.b * m.c;
    if (std::fabs(det) < 1e-12) return;
    ++st_.plates;
    // Bounding box of the quad (0,0)-(W,H).
    double xs[4], ys[4];
    const double us[4] = {0, W, 0, W}, vs[4] = {0, 0, H, H};
    for (int k = 0; k < 4; ++k) { xs[k] = m.a * us[k] + m.c * vs[k] + m.e; ys[k] = m.b * us[k] + m.d * vs[k] + m.f; }
    const int bx0 = std::max(0, int(std::floor(*std::min_element(xs, xs + 4)))), bx1 = std::min(cv_.w, int(std::ceil(*std::max_element(xs, xs + 4))));
    const int by0 = std::max(0, int(std::floor(*std::min_element(ys, ys + 4)))), by1 = std::min(cv_.h, int(std::ceil(*std::max_element(ys, ys + 4))));
    const double tu0 = x0, tv0 = y0, tu1 = x0 + W, tv1 = y0 + H;
    for (int py = by0; py < by1; ++py)
      for (int px = bx0; px < bx1; ++px) {
        const double X = px + 0.5 - m.e, Y = py + 0.5 - m.f;
        const double u = (m.d * X - m.c * Y) / det, v = (-m.b * X + m.a * Y) / det;
        if (u < 0 || v < 0 || u >= W || v >= H) continue;
        double c[4];
        sample(t, std::clamp(x0 + u, tu0 + 0.5, tu1 - 0.5), std::clamp(y0 + v, tv0 + 0.5, tv1 - 0.5), c);
        tint(cx, c);
        blend(px, py, c[0], c[1], c[2], c[3]);
      }
  }

  static void sample(const afp::Texture& t, double u, double v, double out[4]) {   // bilinear, texel centres at +0.5
    const double fx = u - 0.5, fy = v - 0.5;
    const int x0 = std::clamp(int(std::floor(fx)), 0, int(t.width) - 1), y0 = std::clamp(int(std::floor(fy)), 0, int(t.height) - 1);
    const int x1 = std::min(x0 + 1, int(t.width) - 1), y1 = std::min(y0 + 1, int(t.height) - 1);
    const double ax = std::clamp(fx - x0, 0.0, 1.0), ay = std::clamp(fy - y0, 0.0, 1.0);
    auto px = [&](int x, int y, int k) { return t.rgba[(size_t(y) * t.width + x) * 4 + k] / 255.0; };
    for (int k = 0; k < 4; ++k)
      out[k] = (px(x0, y0, k) * (1 - ax) + px(x1, y0, k) * ax) * (1 - ay) + (px(x0, y1, k) * (1 - ax) + px(x1, y1, k) * ax) * ay;
  }

  void shape(const afp::ShapeGeom& g, const Mat& m, const Cx& cx) {
    const bool vc = g.vertex_colour.size() * 2 >= g.xy.size() && !g.vertex_colour.empty();
    if (!vc && (g.colour & 255) == 0) { ++st_.hidden_shapes; return; }
    ++st_.shapes;
    auto rgba = [](uint32_t c, double o[4]) { o[0] = (c >> 24) / 255.0; o[1] = (c >> 16 & 255) / 255.0; o[2] = (c >> 8 & 255) / 255.0; o[3] = (c & 255) / 255.0; };
    for (size_t i = 0; i + 2 < g.index.size(); i += 3) {
      double X[3], Y[3], C[3][4];
      for (int k = 0; k < 3; ++k) {
        const uint16_t vi = g.index[i + k];
        const double u = g.xy[2 * vi], v = g.xy[2 * vi + 1];
        X[k] = m.a * u + m.c * v + m.e; Y[k] = m.b * u + m.d * v + m.f;
        rgba(vc ? g.vertex_colour[vi] : g.colour, C[k]);
      }
      const double area = (X[1] - X[0]) * (Y[2] - Y[0]) - (X[2] - X[0]) * (Y[1] - Y[0]);
      if (std::fabs(area) < 1e-12) continue;
      const int bx0 = std::max(0, int(std::floor(std::min({X[0], X[1], X[2]})))), bx1 = std::min(cv_.w, int(std::ceil(std::max({X[0], X[1], X[2]}))));
      const int by0 = std::max(0, int(std::floor(std::min({Y[0], Y[1], Y[2]})))), by1 = std::min(cv_.h, int(std::ceil(std::max({Y[0], Y[1], Y[2]}))));
      for (int py = by0; py < by1; ++py)
        for (int px = bx0; px < bx1; ++px) {
          double cov = 0, acc[4] = {0, 0, 0, 0};
          for (int s = 0; s < 4; ++s) {   // 2x2 supersampling for edge coverage
            const double sx = px + 0.25 + 0.5 * (s & 1), sy = py + 0.25 + 0.5 * (s >> 1);
            const double w0 = ((X[1] - sx) * (Y[2] - sy) - (X[2] - sx) * (Y[1] - sy)) / area;
            const double w1 = ((X[2] - sx) * (Y[0] - sy) - (X[0] - sx) * (Y[2] - sy)) / area;
            const double w2 = 1 - w0 - w1;
            if (w0 < 0 || w1 < 0 || w2 < 0) continue;
            cov += 0.25;
            for (int k = 0; k < 4; ++k) acc[k] += 0.25 * (w0 * C[0][k] + w1 * C[1][k] + w2 * C[2][k]);
          }
          if (cov <= 0) continue;
          double c[4] = {acc[0] / cov, acc[1] / cov, acc[2] / cov, acc[3] / cov};
          tint(cx, c);
          blend(px, py, c[0], c[1], c[2], c[3] * cov);
        }
    }
  }

  const RenderOptions& opt_;
  RenderStats& st_;
  Canvas& cv_;
  int nesting_;
  afp::Timeline tl_;
  std::map<uint32_t, afp::ShapeGeom> shapes_;
  std::vector<PkgCache> pk_;
};

}  // namespace

uint32_t label_segment_frame(const afp::Clip& c, uint32_t age, const std::vector<std::string>& play) {
  const uint32_t n = std::max<uint32_t>(1, uint32_t(c.frames.size()));
  uint32_t start = 0;
  for (const auto& l : c.labels)
    if (std::find(play.begin(), play.end(), l.name) != play.end()) { start = l.frame; break; }
  uint32_t end = n - 1;   // the segment ends before the next label after `start`
  for (const auto& l : c.labels) if (l.frame > start && l.frame - 1u < end) end = l.frame - 1u;
  return std::min(start + age, end);
}

std::vector<uint8_t> Canvas::rgba8() const {
  std::vector<uint8_t> o(rgba.size());
  for (size_t i = 0; i < o.size(); ++i) o[i] = uint8_t(std::lround(std::clamp(rgba[i], 0.f, 1.f) * 255));
  return o;
}

Canvas render_movie(const afp::Package& pkg, const afp::Movie& movie, const RenderOptions& opt, RenderStats* stats) {
  RenderStats local;
  Canvas cv;
  cv.w = int(std::lround(movie.width * opt.scale));
  cv.h = int(std::lround(movie.height * opt.scale));
  cv.rgba.assign(size_t(cv.w) * cv.h * 4, 0.f);
  if (opt.stage_background) {
    const auto h = pkg.span(movie.offset + 0x1c, 4);
    const float bg[4] = {h[1] / 255.f, h[2] / 255.f, h[3] / 255.f, h[0] / 255.f};
    for (size_t i = 0; i < cv.rgba.size(); ++i) cv.rgba[i] = bg[i % 4];
  }
  Renderer(pkg, movie, opt, opt.external, stats ? *stats : local, cv, 0).run(Mat{opt.scale, 0, 0, opt.scale, 0, 0}, Cx{}, opt.frame);
  return cv;
}

}  // namespace pes::ui
