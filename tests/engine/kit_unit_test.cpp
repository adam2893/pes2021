// The record of a kit, the letters of a name, and how digits and letters are put side by side. Made-up data only.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <stdexcept>

#include "scene/marking.h"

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
  CHECK(k && !kit::parse(std::span(r).first(96)));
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
