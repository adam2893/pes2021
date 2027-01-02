#include "menu/strips.h"

#include <algorithm>
#include <cmath>

namespace pes::menu {
namespace {

// 0x14297EBC0: the share of the first colour, by pattern.
constexpr float kShares[] = {1, .6f, .6f, .8f, .8f, .8f, .8f, .6f, .6f, .8f, .6f, .6f, .6f, .6f, .6f, .6f, .6f, .7f, .2f, .2f, .2f, .2f, .2f, .3f};
constexpr double kApart = 32;

struct Lab { double l, a, b; };

Lab lab(const Strip::Rgb& c) {   // 0x141522790
  const auto light = [](uint8_t v) { return std::pow(v / 255.0, 2.2); };
  const double r = light(c[0]), g = light(c[1]), b = light(c[2]);
  const double y = std::cbrt(g * .701 + r * .2123 + b * .0858);
  const double x = std::cbrt((r * .3933 + g * .3651 + b * .1903) * 100 / 95.045), z = std::cbrt((r * .0182 + g * .1117 + b * .957) * 100 / 108.892);
  return {y * 116 - 16, (x - y) * 500, (y - z) * 200};
}

double distance(const Lab& p, const Lab& q) {   // 0x14152A3B0
  constexpr double kDark = 27.621858, kColoured = 400;
  const double light = std::max(p.l, 0.0) - std::max(q.l, 0.0);
  double d = std::sqrt((p.a - q.a) * (p.a - q.a) + light * light + (p.b - q.b) * (p.b - q.b));
  if (std::abs(light) <= 20) d *= p.l <= kDark || q.l <= kDark ? .25 : .5;
  if (p.a * p.a + p.b * p.b > kColoured && q.a * q.a + q.b * q.b > kColoured && std::abs(light) < 45)
    d *= std::clamp(1 - std::cos(std::atan2(p.a, p.b) - std::atan2(q.a, q.b)), .2, 1.0);
  return d;
}

// How well two strips can be told apart (0x14152BF10): all pairs of their colours, each by how much there is of it; less where two large parts are alike.
double apart(const Strip& home, const Strip& away) {
  const auto share = [](const Strip& s) { return kShares[std::min<size_t>(s.pattern, std::size(kShares) - 1)]; };
  const float h = share(home), a = share(away);
  double sum = 0, of = 0, alike = 1;
  const auto pair = [&](float by, const Strip::Rgb& p, const Strip::Rgb& q) {
    const double d = distance(lab(p), lab(q));
    if (d < 15 && by > .79f) alike *= .75;
    of += by;
    sum += by * d;
  };
  pair(a + h, home.first, away.first);
  if (a < 1) pair((1 - a) + h, home.first, away.second);
  if (h < 1) pair((1 - h) + a, home.second, away.first);
  if (h < 1 && a < 1) pair((1 - a) + (1 - h), home.second, away.second);
  return sum / of * alike;
}

}  // namespace

std::map<uint32_t, std::vector<Strip>> team_strips(std::span<const uint8_t> file) {
  constexpr size_t kTeam = 85, kHead = 5, kStrip = 8, kStrips = 10;
  constexpr uint8_t kNone = 0xFF, kKeeper = 0x10;
  std::map<uint32_t, std::vector<Strip>> out;
  for (; file.size() >= kTeam; file = file.subspan(kTeam)) {
    std::vector<Strip>& strips = out[uint32_t(file[0] | file[1] << 8 | file[2] << 16) | uint32_t(file[3]) << 24];
    strips.clear();
    for (size_t i = 0; i < std::min<size_t>(file[4], kStrips); ++i) {
      const auto s = file.subspan(kHead + i * kStrip, kStrip);
      if (s[0] != kNone && !(s[0] & kKeeper)) strips.push_back({uint8_t(s[0] & 15), s[1], {s[2], s[3], s[4]}, {s[5], s[6], s[7]}});
    }
    std::stable_sort(strips.begin(), strips.end(), [](const Strip& a, const Strip& b) { return a.order < b.order; });
  }
  return out;
}

std::vector<Strip> usual_strips() { return {{0, 0, {0x28, 0x48, 0x80}, {0x28, 0xB0, 0xD8}}, {1, 0, {0xA0, 0, 0}, {0xA0, 0, 0}}}; }   // 0x1414C59F0

std::array<size_t, 2> strips_apart(std::span<const Strip> home, std::span<const Strip> away, bool one_team) {
  std::array<size_t, 2> best{};
  double most = 0;
  for (size_t h = 0; h < home.size(); ++h)
    for (size_t a = 0; a < away.size(); ++a) {
      const double d = apart(home[h], away[a]);
      if (d > most + .001) most = d, best = {h, a};
      if (d > kApart) h = home.size() - 1, a = away.size() - 1;   // good enough
    }
  if (one_team && best[0] == best[1]) best = {0, std::min<size_t>(1, away.empty() ? 0 : away.size() - 1)};   // 0x1415296D0
  return best;
}

}  // namespace pes::menu
