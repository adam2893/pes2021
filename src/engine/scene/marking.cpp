#include "scene/marking.h"

#include <algorithm>
#include <cmath>

namespace pes::scene {
namespace {

struct Area { float x, y, wide, high; };  // of the picture that is made, 0 to 1

// The digit's piece of a sheet. Sheets have the digits side by side, or below each other when the sheet is taller than wide. `trim`: how much of the whole
// width of the number the narrow 1 leaves out.
struct Digit { float u, v, wide, high, trim; };
Digit digit_of(const ftex::Texture& sheet, int d) {
  const float n = float(d);
  if (sheet.height > sheet.width) return {0, n * 0.099609375f, d == 1 ? 0.75f : 1.0f, 0.099609375f, d == 1 ? 0.15625f : 0.0f};
  return {d > 1 ? n * 0.09765625f - 0.029296875f : n * 0.09765625f, 0, d == 1 ? 0.0546875f : 0.0859375f, 1, d == 1 ? 0.1875f : 0.0f};
}

// Puts a number of up to three digits into `area` of the picture. `margin`: points left free above and below together. `turned`: the digits follow each other down the
// picture and lie on their side, as on the shorts.
void stamp(Marking& to, const Picture& sheet, int number, float spacing, bool two_digits, const Area& area, float margin, bool turned) {
  if (!sheet || number <= 0 || number > 999) return;
  constexpr float kStep = 0.052083332f;  // what a digit moves beside a 1
  const float wide = float(to.width), high = float(to.height), apart = (spacing * 0.16f - 0.16f) * 0.5f;
  std::array<int, 3> digits{};
  std::array<float, 3> begins{}, moves{};  // in points along the number; in shares of the area
  size_t count;
  float room;  // points for one digit
  const int units = number % 10, tens = number / 10 % 10;
  const auto trimmed = [&](int d) { return wide * digit_of(*sheet, d).trim; };
  if (number < 10 && !two_digits) {
    count = 1, room = float(to.width / 2);
    digits = {number};
    begins = {float(to.width / 2 - to.width / 4) + trimmed(number) * 0.5f};
  } else if (number < 100) {
    count = 2, room = float(to.width / 2);
    digits = {tens, units};
    begins = {0, wide * 0.5f};
    if (number == 11) moves = {2 * kStep - apart, apart};
    else if (units == 1) moves = {kStep - apart, apart + kStep};
    else if (tens == 1) moves = {kStep - apart, apart - kStep};
    else moves = {-apart, apart};
  } else {
    count = 3, room = wide / 3;
    digits = {number / 100, tens, units};
    for (size_t i = 0; i < 3; ++i) begins[i] = room * float(i) + trimmed(digits[i]) * 0.5f;
    const bool first = number < 200;  // a 1 in front
    if (tens == 1 && units == 1) moves = first ? std::array{2 * kStep - apart, 0.0f, apart - 2 * kStep} : std::array{2 * kStep - apart, kStep, apart - kStep};
    else if (tens == 1) moves = first ? std::array{kStep - apart, -kStep, apart - 2 * kStep} : std::array{kStep - apart, 0.0f, apart - kStep};
    else if (units == 1) moves = first ? std::array{kStep - apart, 0.0f, apart - kStep} : std::array{kStep - apart, 0.052086666f, apart};
    else moves = first ? std::array{-apart, -kStep, apart - kStep} : std::array{-apart, 0.0f, apart};
  }
  margin /= area.high;
  for (size_t i = 0; i < count; ++i) {
    const Digit d = digit_of(*sheet, digits[i]);
    const float length = room - wide * d.trim, u1 = d.u + d.wide, v1 = d.v + d.high;
    Stamp s{sheet, {}};
    if (turned) {
      const float x0 = area.x + margin * 0.5f / wide * area.wide, x1 = x0 + (high - margin) / wide * area.wide;
      const float y0 = area.y + begins[i] / high * area.high + moves[i] * area.wide, y1 = y0 + length / high * area.high;
      s.corners = {{{x0, y0, d.u, v1}, {x1, y0, d.u, d.v}, {x0, y1, u1, v1}, {x1, y1, u1, d.v}}};
    } else {
      const float x0 = area.x + begins[i] / wide * area.wide + moves[i] * area.wide, x1 = x0 + length / wide * area.wide;
      const float y0 = area.y + margin * 0.5f / high * area.high, y1 = y0 + (high - margin) / high * area.high;
      s.corners = {{{x0, y0, d.u, d.v}, {x1, y0, u1, d.v}, {x0, y1, d.u, v1}, {x1, y1, u1, v1}}};
    }
    to.stamps.push_back(std::move(s));
  }
}

// Letters side by side, or on a bow. They are laid out on 512 x 128 points, the whole turned upside down: the back of the shirt lies so in its picture.
// Returns the width of the letters before they are pressed together.
int stamp_name(Marking& to, const Sheets& sheets, const std::vector<const Letter*>& letters, int shape) {
  constexpr std::array<float, 4> kBow{0, 672, 336, 292};
  int sum = 0;
  for (const Letter* l : letters) sum += l->wide;
  int all = sum / 2;
  const int gap = shape && all < 512 ? 6 : 0;
  if (gap && letters.size() > 1) all += gap * int(letters.size() - 1);
  const float pressed = all ? std::min(1.0f, 512.0f / float(all)) : 1;
  float at = float(std::min(all, 512) / 2) + 256;
  for (const Letter* l : letters) {
    const float sheet_high = l->second ? 512.0f : 256.0f, wide = float(l->wide) / 1024 * pressed * 512, high = float(Letter::high) / sheet_high * (l->second ? 256 : 128) * 0.98f;
    const float u = float(l->x) / 1024, v = float(l->y) / sheet_high, u1 = u + float(l->wide) / 1024, v1 = v + float(Letter::high) / sheet_high;
    at -= wide * 0.5f;
    const Picture& sheet = l->second ? sheets.name_more : sheets.name;
    Stamp s{sheet, {{{-0.5f, -0.5f, u1, v}, {-0.5f, 0.5f, u1, v1}, {0.5f, -0.5f, u, v}, {0.5f, 0.5f, u, v1}}}};
    for (Stamp::Corner& c : s.corners) {
      float x = c.x * wide, y = c.y * high;
      if (shape) {
        const float bow = kBow[size_t(shape)], angle = (at - 256) / bow;
        x *= pressed * 0.95f, y -= bow * 0.8f;
        const float turned = x * std::cos(angle) - y * std::sin(angle);
        y = x * std::sin(angle) + y * std::cos(angle) + bow * 0.8f + bow * 0.09f;
        x = turned + 256;
      } else x += at, y += 64;
      c.x = x / 512 * 0.64f, c.y = 1 - y / 128;
    }
    if (sheet) to.stamps.push_back(std::move(s));
    at -= wide * 0.5f + float(gap);
  }
  return sum;
}

float over(float a, float b) { return b == 0 ? 0.0001f : a / b; }

}  // namespace

std::shared_ptr<const Marking> shirt_marking(const kit::Kit& kit, const Sheets& sheets, int number, const std::vector<const Letter*>& name) {
  auto m = std::make_shared<Marking>();
  m->width = 1600, m->height = 256;
  if (!name.empty() && kit.name.shape <= 3) {
    const int wide = stamp_name(*m, sheets, name, kit.name.shape);
    constexpr std::array<float, 4> kLower{0, -0.002f, -0.016f, -0.019f};  // a bent name sits a little elsewhere
    const float size = std::max(kit.name.size, 0.0001f), share = std::min(1.0f, float(wide / 2) / 512), y = kLower[size_t(kit.name.shape)] + kit.name.y;
    const float widest = share * size <= 1 ? size : 1 / std::max(share, 0.0001f), across = 4 / (widest * kit.name.stretch);
    m->places.push_back({"NameScaleXParam", {across, 16 / size, 0.5f - 16 / size * y, 0}});
  }
  stamp(*m, sheets.back, number, kit.spacing, kit.two_digits, {0.64f, 0, 0.24f, 1}, 0, false);
  stamp(*m, sheets.chest, number, kit.spacing, kit.two_digits, {0.88f, 0, 0.12f, 0.5f}, 26, false);
  const float back = -(20 - kit.back.size * 12);  // below zero: the back of the shirt lies upside down
  m->places.push_back({"BNumberScaleXParam", {back * 0.5f, back, -((0.275573f - kit.back.y * 0.1f) * back), 0}});
  const float chest = over(16, kit.chest.size);
  m->places.push_back({"FNumberScaleXParam", {chest, chest, 0.5f - chest * kit.chest.x, 0.5f - chest * kit.chest.y}});
  return m;
}

std::shared_ptr<const Marking> shorts_marking(const kit::Kit& kit, const Sheets& sheets, int number) {
  if (!sheets.leg) return nullptr;
  auto m = std::make_shared<Marking>();
  m->width = m->height = 128;
  stamp(*m, sheets.leg, number, kit.spacing, kit.two_digits, {0, 0, 1, 1}, 26, true);
  const float size = over(16, kit.leg.x > 0.5f ? -kit.leg.size : kit.leg.size);
  m->places.push_back({"NumberScaleXParam", {size, size, 0.5f - size * kit.leg.x, 0.5f - size * kit.leg.y}});
  return m;
}

}  // namespace pes::scene
