// The record of a kit, the letters of a name, and how digits and letters are put side by side. Made-up data only.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <stdexcept>

#include "scene/marking.h"
#include "scene/painted_kit.h"

static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)
using namespace pes;
using namespace pes::scene;

static bool near(float a, float b, float off = 1e-4f) { return std::abs(a - b) < off; }
static void put(std::vector<uint8_t>& to, size_t at, uint32_t word) { std::memcpy(&to.at(at), &word, 4); to.at(at + 3); }
static Picture sheet(uint32_t width, uint32_t height) {
  auto t = std::make_shared<ftex::Texture>();
  t->width = width, t->height = height;
  return t;
}

int main() {
  std::vector<uint8_t> r(120);
  put(r, 0, 2 | 3001u << 12 | 15u << 24);
  r[20] = 7, r[21] = 129;
  put(r, 20, r[20] | r[21] << 8 | 29u << 16 | 0u << 21 | 28u << 26 | 1u << 31);
  put(r, 24, 29 | 14u << 5 | 7u << 10 | 0u << 14 | 29u << 19 | 0u << 24);
  put(r, 28, 1u << 2 | 39u << 3 | 20u << 9 | 2u << 14);
  put(r, 36, 3u << 5 | 1u << 8);
  std::memcpy(&r[40], "u0001p1", 7), std::memcpy(&r[56], "sixteen_letters_", 16);
  const auto k = kit::parse(r);
  CHECK(k && !k->paint && !kit::parse(std::span(r).first(95)));
  CHECK(k->short_sleeve.kind == kit::SleeveKind::short_one && k->short_sleeve.number == 2 && k->long_sleeve.kind == kit::SleeveKind::inner && k->long_sleeve.number == 1);
  CHECK(k->shorts == 15 && k->short_collar == 7 && k->long_collar == 129 && !k->tight && k->pattern == 3 && k->two_digits);
  CHECK(near(k->leg.x, 0.04f) && near(k->leg.y, 0.76f) && near(k->leg.size, 1.8f));
  CHECK(near(k->back.y, 0) && near(k->back.size, 0.5f) && near(k->spacing, 0.5f));
  CHECK(near(k->chest.x, 0.607f) && near(k->chest.y, 0.78f) && near(k->chest.size, 0.6f));
  CHECK(near(k->name.y, 0.42f) && near(k->name.size, 2.4f) && near(k->name.stretch, 0.5f + 0.5f / 3) && k->name.shape == 2);
  CHECK(k->colours == "u0001p1" && k->back_file == "sixteen_letters_" && k->chest_file.empty());
  put(r, 20, 0u << 21);
  CHECK(near(kit::parse(r)->leg.x, 0.96f));   // from the other edge
  put(r, 24, 1u << 29 | 1u << 31);
  CHECK(kit::parse(r)->short_sleeve.kind == kit::SleeveKind::inner && kit::parse(r)->tight);  // only the long ones
  put(r, 24, 2u << 29);
  CHECK(kit::parse(r)->long_sleeve.kind == kit::SleeveKind::short_one);

  // A painted kit: colours of six bits in two words or three, patterns by number, and what it leaves out.
  std::vector<uint8_t> d(96);
  put(d, 0, 12), put(d, 4, 0 | 7u << 8);
  put(d, 12, 63u << 20 | 1u << 26), put(d, 16, 2u << 20);                       // the whole shirt
  put(d, 44, 3u << 18), put(d, 52, 4), put(d, 56, 5 | 6u << 24);                 // its second pattern, and red of the first on the shorts
  put(d, 20, 29 | 0u << 5 | 29u << 10), put(d, 24, 28u << 5 | 28u << 10), put(d, 28, 9u << 15);
  put(d, 32, 7u << 24 | 1u << 31), put(d, 36, 11u << 24 | 4u << 28 | 8u << 6), put(d, 40, 2u << 28), put(d, 48, 3u << 24), put(d, 92, 39u << 6);
  const auto p = kit::parse(d);
  CHECK(p && p->paint && p->colours.empty() && p->short_collar == 904 && p->long_collar == 904 && p->short_sleeve.number == 1 && p->shorts == 1);
  const auto& cloth = p->paint->cloth;
  CHECK(cloth.size() == 7 && cloth[0].picture == "sh_base" && cloth[1].picture == "sh_007" && cloth[2].picture == "pa_base" && cloth[3].picture == "pa_012" && cloth[6].picture == "ca_009");
  CHECK(cloth[0].colour.red == 252 && cloth[0].colour.green == 4 && cloth[0].colour.blue == 8);
  CHECK(cloth[1].colour.red == 12 && cloth[1].colour.green == 16 && cloth[1].colour.blue == 20 && cloth[3].colour.red == 24);
  CHECK(p->paint->back.picture == "font/nb11a" && p->paint->chest.picture == "font/nb04b" && p->paint->leg.picture == "font/nb00b" && p->paint->name.picture == "font/name02");
  CHECK(p->paint->chest.colour.red == 32 && near(p->leg.x, 0.04f) && near(p->leg.y, 0.76f) && near(p->chest.x, 0.4f) && near(p->chest.y, 0.54f) && near(p->chest.size, 1.8f));
  CHECK(near(p->back.size, 1) && near(p->spacing, 0.5f) && near(p->name.y, 0.42f) && near(p->name.stretch, 1));

  // Patterns lie over each other by how opaque they are. The upper half of "half" hides all; below, one point in sixteen does so by 140 of 255 and the others by 200.
  const auto pattern = [](const std::string& name) -> Picture {
    if (name == "none") return nullptr;
    auto t = std::make_shared<ftex::Texture>();
    t->format = ftex::PixelFormat::BC3, t->width = t->height = 1024;
    t->mips.emplace_back(1024 * 1024);
    for (size_t i = 0; i < t->mips[0].size(); i += 16) {
      uint8_t* b = &t->mips[0][i];
      const bool whole = name == "whole" || i < t->mips[0].size() / 2;
      b[0] = whole ? 255 : 200, b[1] = whole ? 0 : 60;
      if (!whole) b[2] = 4;   // the first point: step 4 of 200 to 60, which is 140
    }
    return t;
  };
  const kit::Layer layers[] = {{"whole", {10, 20, 30}}, {"none", {1, 1, 1}}, {"half", {210, 120, 130}}};
  const Picture made = painted(layers, pattern);
  const auto point = [&](size_t x, size_t y, size_t c) { return int(made->mips[0][(y * 1024 + x) * 4 + c]); };
  CHECK(made->mips.size() == 11 && made->mips[10].size() == 4 && point(5, 5, 2) == 210 && point(5, 5, 0) == 130 && point(5, 5, 3) == 255);
  CHECK(point(0, 1023 - 3, 2) == (210 * 140 + 10 * 115 + 127) / 255 && point(1, 1023, 2) == (210 * 200 + 10 * 55 + 127) / 255);
  CHECK(int(made->mips[1][2]) == 210);
  CHECK(!coloured({"none", {}}, pattern) && coloured({"half", {1, 2, 3}}, pattern)->mips[0][4 * 1024 * 1023 + 4 + 3] == 200);

  // The file of all records: one row, its record of four bytes and its name.
  std::vector<uint8_t> file(28);
  put(file, 0, 1), put(file, 4, 8), put(file, 8, 20), put(file, 12, 4), put(file, 16, 24), put(file, 20, 77);
  std::memcpy(&file[24], "abc", 3);
  const kit::Records records(file);
  CHECK(records.find("abc").size() == 4 && records.find("abc")[0] == 77 && records.find("ab").empty());
  put(file, 12, 9);
  bool refused = false;
  try { kit::Records{file}; } catch (const std::runtime_error&) { refused = true; }
  CHECK(refused);

  // a and Á print as A, Ö as OE; team 5 has Á on its second sheet.
  std::vector<uint8_t> plain(48), allowed(12);
  const uint32_t rows[4][3] = {{'a', 'A', 'A'}, {'A', 'A', 'A'}, {0xc381, 0xc381, 'A'}, {0xc396, 0xc396, 'O' << 8 | 'E'}};
  std::memcpy(plain.data(), rows, 48);
  put(allowed, 0, 5u << 14 | 265), put(allowed, 4, 1), put(allowed, 8, 0xc381);
  const Letters letters(plain, allowed);
  const auto text = [&](const char* name, uint32_t team, bool accents) { std::string s; for (const Letter* l : letters.of(name, team, accents)) s += l->second ? '*' : char(l->code); return s; };
  CHECK(text("aA\xC3\x81\xC3\x96!", 5, true) == "AA*OE");
  CHECK(text("aA\xC3\x81\xC3\x96!", 5, false) == "AAAOE" && text("\xC3\x81", 6, true) == "A" && text("\xC3", 6, true).empty());

  // Digits. Sheets lie (ten digits side by side) or stand.
  kit::Kit plain_kit;
  plain_kit.spacing = 1;   // no change of the gap
  plain_kit.back = {0.5f, 0.5f, 0.6f}, plain_kit.leg = {1, 0.2f, 0.8f}, plain_kit.chest = {1, 0.5f, 0.7f};
  const Sheets sheets{sheet(2048, 256), sheet(128, 1024), sheet(1024, 128), sheet(1024, 256), nullptr};
  const auto digits = [&](int number) { auto m = shirt_marking(plain_kit, {sheets.back, {}, {}, {}, {}}, number, {}); return m->stamps; };
  const auto one = digits(7), two = digits(23), eleven = digits(11), three = digits(234);
  CHECK(digits(0).empty() && one.size() == 1 && two.size() == 2 && eleven.size() == 2 && three.size() == 3 && digits(1000).empty());
  CHECK(near(one[0].corners[0].x, 0.64f + 0.24f / 4) && near(one[0].corners[3].x, 0.64f + 0.24f * 3 / 4) && near(one[0].corners[3].y, 1));
  CHECK(near(one[0].corners[0].u, 7 * 0.09765625f - 0.029296875f) && near(one[0].corners[1].u - one[0].corners[0].u, 0.0859375f));
  CHECK(near(two[0].corners[1].x, 0.76f) && near(two[1].corners[0].x, 0.76f));
  CHECK(near(eleven[0].corners[1].x, eleven[1].corners[0].x + 2 * 0.0520833f * 0.24f - 0.1875f * 0.24f));  // narrow ones, moved together
  CHECK(near(three[2].corners[1].x, 0.88f));
  plain_kit.two_digits = true;
  CHECK(digits(7).size() == 2 && near(digits(7)[0].corners[0].u, 0));
  const auto shirt = shirt_marking(plain_kit, sheets, 23, letters.of("Aa", 1, false));
  const auto place = [](const auto& m, std::string_view name) { for (const auto& [n, p] : m->places) if (name == n) return p; return fmdl::Float4{}; };
  const auto back = place(shirt, "BNumberScaleXParam"), name = place(shirt, "NameScaleXParam"), chest = place(shirt, "FNumberScaleXParam");
  CHECK(shirt->places.size() == 3 && shirt->stamps.size() == 6 && near(shirt->stamps[4].corners[0].v, 2 * 0.0996094f));  // the chest's sheet stands
  // The first letter lies on the right, upside down: so is the back of the shirt in its picture.
  CHECK(shirt->stamps[0].corners[0].x > shirt->stamps[1].corners[0].x && shirt->stamps[0].corners[0].u > shirt->stamps[0].corners[2].u);
  CHECK(shirt->stamps[0].corners[0].y > shirt->stamps[0].corners[1].y && shirt->stamps[0].corners[0].v < shirt->stamps[0].corners[1].v);
  CHECK(near(back[0], -7) && near(back[1], -14) && near(name[1], 16));
  CHECK(near(0.8f * name[1] + name[2], 0.5f));   // the name's middle at its place
  CHECK(near(0.5f * chest[0] + chest[2], 0.5f) && near(0.7f * chest[1] + chest[3], 0.5f));
  plain_kit.name.shape = 1;   // bent: the outer letters turn
  const auto bent = shirt_marking(plain_kit, sheets, 0, letters.of("AAAAA", 1, false));
  CHECK(bent->stamps.size() == 5 && near(bent->stamps[2].corners[0].y, bent->stamps[2].corners[2].y) && std::abs(bent->stamps[0].corners[0].y - bent->stamps[0].corners[2].y) > 0.01f);
  plain_kit.name.shape = 5;
  CHECK(shirt_marking(plain_kit, sheets, 0, letters.of("A", 1, false))->stamps.empty());
  const auto shorts = shorts_marking(plain_kit, sheets, 8);
  CHECK(shorts && shorts->width == 128 && shorts->stamps.size() == 2 && near(0.2f * place(shorts, "NumberScaleXParam")[0] + place(shorts, "NumberScaleXParam")[2], 0.5f));
  CHECK(shorts->stamps[0].corners[0].v == 1 && shorts->stamps[0].corners[1].v == 0);   // on their side
  CHECK(!shorts_marking(plain_kit, {}, 8));
  std::printf("%s\n", failures ? "kit_unit: failed" : "kit_unit: ok");
  return failures != 0;
}
