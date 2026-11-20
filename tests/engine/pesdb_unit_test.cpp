// pesdb unit test: hand-built records, WESYS wrapper, malformed sizes. No game data.
#include <zlib.h>

#include <cstdio>
#include <cstring>

#include "formats/pesdb/pesdb.h"

using namespace pes::pesdb;
using Bytes = std::vector<uint8_t>;
static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++failures; } } while (0)

static void put32(Bytes& b, size_t o, uint32_t v) { for (int i = 0; i < 4; ++i) b[o + i] = uint8_t(v >> (8 * i)); }
static void set_bits(Bytes& r, size_t bit, unsigned w, uint32_t v) {
  for (unsigned i = 0; i < w; ++i) {
    const size_t p = bit + i;
    r[p / 8] = uint8_t((r[p / 8] & ~(1u << (p % 8))) | (((v >> i) & 1u) << (p % 8)));
  }
}
static Bytes wrap(const Bytes& raw) {
  uLongf n = compressBound(raw.size());
  Bytes z(n);
  compress(z.data(), &n, raw.data(), raw.size());
  Bytes f = {0xff, 0x10, 0x81, 'W', 'E', 'S', 'Y', 'S', 0, 0, 0, 0, 0, 0, 0, 0};
  put32(f, 8, uint32_t(n));
  put32(f, 12, uint32_t(raw.size()));
  f.insert(f.end(), z.begin(), z.begin() + n);
  return f;
}
template <class F> static bool throws(F f) { try { f(); } catch (const Error&) { return true; } return false; }

int main() {
  // player
  Bytes p(kPlayerSize * 2, 0);
  put32(p, 8, 4242); put32(p, 4, 108); put32(p, 0x10, 0xfe000000u | 20200630u); put32(p, 0x0C, 0xfe000000u | 20230630u);
  set_bits(p, 155, 5, 21); set_bits(p, 216, 7, 85); set_bits(p, 233, 9, 300);
  set_bits(p, 256, 7, 44); set_bits(p, 408, 6, 20); set_bits(p, 434, 4, 12); set_bits(p, 451, 3, 5);
  set_bits(p, 160, 24, 560000); set_bits(p, 184, 8, 175); set_bits(p, 192, 24, 45000);
  set_bits(p, 438, 3, 6); set_bits(p, 458, 2, 2); set_bits(p, 454, 2, 3); set_bits(p, 529, 1, 1); set_bits(p, 287, 1, 1);
  std::memcpy(&p[0x44], "Full Name", 9);
  std::memcpy(&p[0x44 + 3 * 0x3d], "Printed", 7);
  put32(p, kPlayerSize + 8, 7);
  for (const Bytes& f : {p, wrap(p)}) {  // raw and wrapped give the same result
    auto v = parse_players(f.data(), f.size());
    CHECK(v.size() == 2);
    CHECK(v[0].id == 4242 && v[0].playing_style == 21 && v[0].height_cm == 185 && v[0].nationality == 300);
    CHECK(v[0].weight_kg == 74 && v[0].age == 35 && v[0].registered_position == 12);
    CHECK(v[0].names[0] == "Full Name" && v[0].names[1].empty() && v[0].names[3] == "Printed");
    CHECK(v[0].contract_end == 20230630 && v[1].contract_end == 0);
    CHECK(v[0].loan_owner == 108 && v[0].loan_end == 20200630 && v[1].loan_owner == 0 && v[1].loan_end == 0);
    CHECK(v[0].field_0x30 == 5 && v[1].field_0x30 == 0);
    CHECK(v[0].stored_value == 560000 && v[0].value_bonus == 175 && v[0].stored_wage == 45000 && v[1].stored_value == 0);
    CHECK(v[0].field_0x28 == 6 && v[0].injury_res == 2 && v[0].field_0x2c == 3 && v[0].skills == ((1ull << 0) | (1ull << 41)) && v[1].skills == 0);
    CHECK(v[1].id == 7 && v[1].age == 15 && v[1].height_cm == 100);
  }
  // team, competition, entry, kind
  Bytes t(kTeamSize, 0);
  put32(t, 0, 99); put32(t, 8, 1234);
  std::memcpy(&t[0x170], "Club", 4);
  t[70] = uint8_t(0xEC << 2); t[71] = 0xEC >> 6;  // country 0xEC at bit 562 w9
  t[71] |= uint8_t(9 << 3);                         // tier 9 at bit 571 w4
  put32(t, 0x34, 0x7A000000u | 1118233u);           // preset 1,118,233 under an unrelated top byte
  auto tv = parse_teams(t.data(), t.size());
  CHECK(tv.size() == 1 && tv[0].id == 1234 && tv[0].first_dword == 99 && tv[0].name == "Club" && tv[0].country == 0xEC && tv[0].raw.size() == kTeamSize);
  CHECK(tv[0].tier == 9 && tv[0].preset_transfer == 1118233);
  Bytes c(kCompetitionSize, 0);
  c[3] = 5 << 3; c[4] = 2; c[5] = 77; c[6] = 0x22;
  std::memcpy(&c[8], "LEAGUE_X", 8);
  auto cv = parse_competitions(c.data(), c.size());
  CHECK(cv.size() == 1 && cv[0].area == 5 && cv[0].parent == 2 && cv[0].id == 77 && cv[0].flags == 0x22 && cv[0].code == "LEAGUE_X");
  Bytes e(kEntrySize, 0);
  put32(e, 0, 1234); put32(e, 4, 9); put32(e, 8, 77 | (3u << 8));
  auto ev = parse_entries(e.data(), e.size());
  CHECK(ev.size() == 1 && ev[0].team_id == 1234 && ev[0].row_id == 9 && ev[0].comp_id == 77 && ev[0].slot == 3);
  Bytes dr(kDerbySize * 2, 0);
  put32(dr, 0, 100); put32(dr, 4, 173); put32(dr, 8, 1);
  put32(dr, 12, 7); put32(dr, 16, 9); put32(dr, 20, 0x1ff | (3u << 10) | (1u << 9));
  auto dv = parse_derbies(wrap(dr).data(), wrap(dr).size());
  CHECK(dv.size() == 2 && dv[0].team_a == 100 && dv[0].team_b == 173 && dv[0].x == 1 && dv[0].kind == 0);
  CHECK(dv[1].team_a == 7 && dv[1].team_b == 9 && dv[1].x == 0x1ff && dv[1].kind == 3 && dv[1].c == 0xfff);
  CHECK(throws([&] { parse_derbies(dr.data(), 13); }));
  Bytes as(kAssignmentSize * 2, 0);
  put32(as, 0, 5); put32(as, 4, 1234); put32(as, 8, 108); put32(as, 12, 23 | (11u << 10) | (1u << 20));
  put32(as, 16, 6);
  auto av = parse_assignments(as.data(), as.size());
  CHECK(av.size() == 2 && av[0].row_id == 5 && av[0].player_id == 1234 && av[0].team_id == 108 && av[0].shirt == 23 && av[0].order == 11);
  CHECK(av[1].row_id == 6 && av[1].shirt == 0);
  CHECK(throws([&] { parse_assignments(as.data(), 17); }));
  {
    Bytes pr(kPlayerSize, 0);  // getter 0 = registered position (bit 434 w4), 0xe = bit 370 w6 +40, 0x28 = form
    set_bits(pr, 434, 4, 9); set_bits(pr, 370, 6, 7); set_bits(pr, 438, 3, 5); set_bits(pr, 350, 2, 2);
    auto pg = parse_players(pr.data(), pr.size());
    auto ga = player_getters(pg[0]);
    CHECK(ga[0] == 9 && ga[0xe] == 47 && ga[0x28] == 5 && ga[0xd] == 2 && ga[1] == 0 && ga[0xf] == 40);
  }
  Bytes k(kKindSize, 0);
  k[0] = 4; std::memcpy(&k[0x41], "LEAGUE", 6);
  auto kv = parse_kinds(k.data(), k.size());
  CHECK(kv.size() == 1 && kv[0].id == 4 && kv[0].code == "LEAGUE" && kv[0].name.empty());
  Bytes g(kRegulationSize, 0);
  g[2] = 0x02; g[3] = 0x04; g[6] = 2; g[8] = 9; g[0xa] = 0xff; g[0xb] = 0x60;
  std::memcpy(&g[0x1e0], "English League", 14); std::memcpy(&g[0x41f], "ENGLAND_D1_LEAGUE", 17);
  auto gv = parse_regulations(g.data(), g.size());
  CHECK(gv.size() == 1 && gv[0].id == 0x402 && gv[0].parent == 2 && gv[0].comp_id == 9 && gv[0].group == 0xff &&
        gv[0].teams == 32 && gv[0].seeded && gv[0].name_en == "English League" && gv[0].code == "ENGLAND_D1_LEAGUE");
  CHECK(throws([&] { parse_regulations(g.data(), kRegulationSize - 1); }));
  // malformed
  CHECK(parse_players(nullptr, 0).empty());
  CHECK(throws([&] { parse_players(p.data(), kPlayerSize + 1); }));
  CHECK(throws([&] { parse_teams(t.data(), kTeamSize - 1); }));
  CHECK(throws([&] { parse_entries(e.data(), 13); }));
  Bytes w = wrap(p);
  CHECK(throws([&] { parse_players(w.data(), w.size() - 1); }));      // zsize != file size
  CHECK(throws([&] { parse_players(w.data(), 12); }));                // truncated header
  Bytes bad = w; bad[20] ^= 0xff; bad[21] ^= 0xff;
  CHECK(throws([&] { parse_players(bad.data(), bad.size()); }));      // corrupt zlib
  Bytes lie = w; put32(lie, 12, 1u << 30);
  CHECK(throws([&] { parse_players(lie.data(), lie.size()); }));      // oversize claim, rejected before allocation
  Bytes lie2 = w; put32(lie2, 12, uint32_t(p.size()) + 1);
  CHECK(throws([&] { parse_players(lie2.data(), lie2.size()); }));    // usize mismatch
  CHECK(throws([&] { bit_field(p.data(), 4, 30, 5); }));
  CHECK(bit_field(p.data(), kPlayerSize, 0, 32) == 0);
  if (!failures) std::printf("pesdb unit: ok\n");
  return failures ? 1 : 0;
}
