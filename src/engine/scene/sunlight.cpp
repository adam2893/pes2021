#include "scene/sunlight.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <numbers>

#include "formats/fox2/fox2.h"
#include "formats/fpk/fpk.h"

namespace pes::scene {
namespace {

constexpr double kDegree = std::numbers::pi / 180;

Point cross(const Point& a, const Point& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
float dot(const Point& a, const Point& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Point unit(const Point& a) { const float l = std::sqrt(dot(a, a)); return {a.x / l, a.y / l, a.z / l}; }
struct Axes { Point right, up, sun; };
Axes axes_of(const Point& to_sun) {
  const Point sun = unit(to_sun), right = unit(cross(sun, std::abs(sun.y) < 0.999f ? Point{0, 1, 0} : Point{0, 0, 1}));
  return {right, cross(sun, right), sun};
}

ftex::Texture table(uint32_t width, uint32_t height, ftex::PixelFormat format, size_t depth = 1) {
  ftex::Texture t;
  t.format = format;
  t.width = width;
  t.height = height;
  t.depth = uint32_t(depth);
  t.mips.resize(1);
  return t;
}
void put(ftex::Texture& t, const std::array<float, 4>& rgba) {  // as bytes, or as half numbers
  if (t.format == ftex::PixelFormat::BGRA8) {
    for (const size_t c : {2, 1, 0, 3}) t.mips[0].push_back(uint8_t(std::clamp(rgba[c], 0.0f, 1.0f) * 255 + 0.5f));
    return;
  }
  for (const float v : rgba) {
    int power = 0;
    const float part = std::frexp(std::abs(v), &power);  // 0.5 to 1
    const int whole = v == 0 || power < -13 ? 0 : std::min(0x7BFF, ((power + 14) << 10) + int(std::lround((part * 2 - 1) * 1024)));
    const uint16_t half = uint16_t(whole | (v < 0 ? 0x8000 : 0));
    t.mips[0].push_back(uint8_t(half));
    t.mips[0].push_back(uint8_t(half >> 8));
  }
}
Picture done(ftex::Texture t) { return std::make_shared<const ftex::Texture>(std::move(t)); }

// What each kind of cloth, skin and grass does with light: 256 rows of eight numbers in the file, two rows of colours for the programs.
Picture matters(const vfs::Vfs& files) {
  const std::string path = "Fox/Asset/#Win/material_params.fmtt";
  if (!files.exists(path)) return nullptr;
  const auto bytes = fpk::plain(files.read(path));
  if (bytes.size() < 256 * 32) return nullptr;
  ftex::Texture t = table(256, 2, ftex::PixelFormat::BGRA8);
  for (const size_t half : {16, 0})
    for (size_t i = 0; i < 256; ++i) {
      std::array<float, 4> four;
      std::memcpy(four.data(), &bytes[i * 32 + half], sizeof four);
      put(t, four);
    }
  return done(std::move(t));
}

// How much more a surface mirrors at a flat angle (Schlick): across, the cosine of the angle; down, what it mirrors when one looks straight at it. Equal to the
// original's table in every number.
Picture flat_mirror() {
  ftex::Texture t = table(64, 64, ftex::PixelFormat::BGRA8);
  for (int y = 0; y < 64; ++y)
    for (int x = 0; x < 64; ++x) {
      const double f = y / 63.0, c = x / 63.0;
      t.mips[0].insert(t.mips[0].end(), {0, 0, uint8_t(255 * (f + (1 - f) * std::pow(1 - c, 5)) + 1e-9), 0});
    }
  return done(std::move(t));
}

// The original keeps the indirect light of a stadium in volumes that it counts itself: for each colour a brightness and the direction most of it comes from. Ours is
// the same everywhere (placeholder PH-G2): what the volumes of a captured match by day and of one by night hold over the middle of the pitch, from above and from below.
constexpr float kAround[2][3][2] = {{{43.91f, 12.37f}, {57.95f, 9.92f}, {37.63f, 27.72f}}, {{16.3f, -6.02f}, {24.29f, -10.52f}, {5.83f, -0.28f}}};
constexpr std::array<float, 3> kSky{86.6f, 119.7f, 159.2f};  // the strength of the sky in the same match

Picture same_everywhere(const std::array<float, 4>& four, ftex::PixelFormat format) {
  ftex::Texture t = table(2, 2, format, 2);
  for (int i = 0; i < 8; ++i) put(t, four);
  return done(std::move(t));
}

}  // namespace

Point sun_at(const Moment& m) {
  using namespace std::chrono;
  const auto day = sys_days{year{m.year} / m.month / m.day} - sys_days{year{2000} / 1 / 1};
  const double n = double(day.count()) - 0.5 + (m.hour - m.ahead) / 24;  // days since noon of the first day of 2000
  const double mean = (280.46 + 0.9856474 * n) * kDegree, way = (357.528 + 0.9856003 * n) * kDegree, tilt = 23.439 * kDegree;
  const double along = mean + (1.915 * std::sin(way) + 0.02 * std::sin(2 * way)) * kDegree;
  const double ascent = std::atan2(std::cos(tilt) * std::sin(along), std::cos(along)), above = std::asin(std::sin(tilt) * std::sin(along));
  const double turned = (std::fmod(18.697374558 + 24.06570982441908 * n, 24) * 15 + m.longitude) * kDegree - ascent, place = m.latitude * kDegree;
  const double height = std::asin(std::sin(place) * std::sin(above) + std::cos(place) * std::cos(above) * std::cos(turned));
  const double round = std::atan2(-std::sin(turned) * std::cos(above), std::cos(place) * std::sin(above) - std::sin(place) * std::cos(above) * std::cos(turned)) - m.north * kDegree;
  return {float(std::sin(round) * std::cos(height)), float(std::sin(height)), float(-std::cos(round) * std::cos(height))};
}

// What a captured match by day has, 27.5 degrees high, is the strength times pi, thinned by the air's blue scattering over 36.0 km of it. For other heights the way grows as
// through air of one density by Kasten and Young (1989); the original counts the air by its tables (placeholder PH-G2).
std::array<float, 3> sun_through_air(const Point& to_sun, float lux) {
  const double height = std::asin(std::clamp(double(unit(to_sun).y), -0.05, 1.0)) / kDegree;
  const double way = 16.62 / (std::sin(std::max(height, 0.0) * kDegree) + 0.50572 * std::pow(std::max(height, 0.0) + 6.07995, -1.6364));
  std::array<float, 3> out;
  for (size_t i = 0; i < 3; ++i) out[i] = float(lux / 1000 * std::numbers::pi * std::exp(-std::array{0.0058, 0.0135, 0.0331}[i] * way));
  return out;
}

std::array<Affine, 3> near_sun(const Camera& c, float shape, const Point& to_sun, uint32_t points) {
  const Axes a = axes_of(to_sun);
  const Point ahead = unit({c.target.x - c.eye.x, c.target.y - c.eye.y, c.target.z - c.eye.z});
  const float up = std::tan(c.angle * float(kDegree) / 2), wide = up * up * (1 + shape * shape);
  constexpr float kFrom[] = {1, 36, 68, 128.2f};
  std::array<Affine, 3> out;
  for (size_t i = 0; i < 3; ++i) {  // the sphere through the corners of the slice; its box does not change when the camera turns
    const float from = kFrom[i], to = kFrom[i + 1], far = (from + to) / 2 * (1 + wide), half = std::sqrt((to - far) * (to - far) + to * to * wide);
    const Point middle{c.eye.x + ahead.x * far, c.eye.y + ahead.y * far, c.eye.z + ahead.z * far};
    const float point = 2 * half / float(points);  // it moves by whole points, so that edges do not crawl
    const auto row = [&](const Point& axis) { return std::array{axis.x / half, axis.y / half, axis.z / half, -std::round(dot(axis, middle) / point) * point / half}; };
    out[i] = {row(a.right), row(a.up), {a.sun.x / half / 32, a.sun.y / half / 32, a.sun.z / half / 32, (1 - dot(a.sun, middle) / half) / 32}};
  }
  return out;
}

Affine far_sun(const Point& to_sun) {
  const Axes a = axes_of(to_sun);
  const Point middle{0, 25, 0}, half{135.5f, 25, 114.5f};  // as in the captured match
  const auto reach = [&](const Point& axis) { return std::abs(axis.x) * half.x + std::abs(axis.y) * half.y + std::abs(axis.z) * half.z; };
  const auto row = [&](const Point& axis, float scale, float add) { const float s = scale / reach(axis); return std::array{axis.x * s, axis.y * s, axis.z * s, add - dot(axis, middle) * s}; };
  return {row(a.right, 1, 0), row(a.up, 1, 0), row(a.sun, 0.5f, 0.5f)};
}

std::shared_ptr<const Lighting> lighting_of(Assets& assets, const std::string& stadium, const Occasion& occasion) {
  const auto file = light_file(assets, stadium, occasion);
  if (!file) return nullptr;
  const auto air = std::ranges::find(file->entities, "TppAtmosphere", &fox2::Entity::type);
  const auto clock = clock_of(*file, occasion);
  if (air == file->entities.end() || !clock) return nullptr;
  const auto number = [&](const char* name) { return (*air)[name].number; };
  const Point to_sun = sun_at({number("latitude"), number("longitude"), number("northAngle"), int(number("gmtTimeDifference")), int(number("year")), int(number("month")), int(number("day")), *clock});
  const bool day = to_sun.y > 0;

  auto out = std::make_shared<Lighting>();
  out->to_sun = to_sun;
  if (day) out->sun = sun_through_air(to_sun, float(number("sunLux")));
  out->lamps = lamps_of(*file, occasion);
  out->exposure = day ? 0.00584266f : 0.00636452f;  // as captured; the original finds it from the picture before (placeholder PH-G2)
  const auto& around = kAround[day ? 0 : 1];
  for (size_t i = 0; i < 3; ++i) out->sky[i] = day ? kSky[i] : 0;
  out->around = assets.program("EnlightenPPPI");
  out->direct = assets.program("SSLighting_Sun_PrecomputeShadow");
  out->lamp = assets.program("SSLighting_Spot_NoShadow");
  out->plain_lamp = assets.program("SSLighting_Spot_NoSpec_NoShadow");
  out->six_lamps = assets.program("SSLighting_MultiSpot6_NoShadow");
  out->six_plain_lamps = assets.program("SSLighting_MultiSpot6_NoSpec_NoShadow");
  out->join = assets.program("DR_VolFog_TppTonemap_SpecShift");
  out->soft = {assets.program("VSM_Generate"), assets.program("VSM_HBlur"), assets.program("VSM_VBlur")};
  out->matters = matters(assets.files());
  static const Picture flat = flat_mirror(), index = same_everywhere({0, 0, 0, 1 / 255.0f}, ftex::PixelFormat::BGRA8), there = same_everywhere({1, 1, 1, 1}, ftex::PixelFormat::BGRA8);
  out->flat = flat;
  out->where = index;
  out->there = there;
  for (size_t i = 0; i < 3; ++i) out->indirect[i] = same_everywhere({around[i][0], 0, around[i][1], 0}, ftex::PixelFormat::RGBA16F);
  // The picture of the haze holds 32 depths side by side. Two are used, half a picture apart: clear air, and the sky behind everything.
  ftex::Texture haze = table(64, 1, ftex::PixelFormat::RGBA16F);
  for (int i = 0; i < 64; ++i) put(haze, i >= 32 && i < 48 ? std::array{out->sky[0] * out->exposure / 2, out->sky[1] * out->exposure / 2, out->sky[2] * out->exposure / 2, 0.0f} : std::array{0.0f, 0.0f, 0.0f, 1.0f});
  out->haze = done(std::move(haze));
  const bool whole = out->around && out->direct && out->join && out->lamp && out->plain_lamp && out->six_lamps && out->six_plain_lamps && std::ranges::all_of(out->soft, [](const auto& p) { return bool(p); }) && out->matters;
  return whole ? out : nullptr;
}

}  // namespace pes::scene
