// K5b rules of ml::build_creation_regulations on a synthetic load-time table (no game data): selection, the entry-key fill with the 0x1A /
// 0x1F additions, the mapping (types 1, 6, 11 kept and mapped, others cleared), w304 bit 8, the linked-list copy (earlier records only, no-link types) and the count bits;
// and ml::build_nation_ranking's order. ml::club_record_order on a synthetic setup table.
#include <cstdio>

#include "ml/regulation_setup.h"

using namespace pes;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static ml::Regulation reg(int id, int kind, uint32_t type, int parent = -1, std::vector<uint32_t> teams = {}) {
  ml::Regulation r;
  r.id = id;
  r.kind = kind;
  r.parent = parent;
  r.w308 = type << 23 | uint32_t(teams.size()) << 16;
  r.teams = std::move(teams);
  return r;
}
static const ml::Regulation* find(const std::vector<ml::Regulation>& t, int id) {
  for (const auto& r : t) if (r.id == id) return &r;
  return nullptr;
}

int main() {
  std::vector<ml::Regulation> load = {
      reg(3, 2, 20, -1, {7u << 14}),  // a cup: its load list is cleared
      reg(17, 1, 1),                  // a league: entry key 7
      reg(18, 1, 1, -1, {101u << 14}),  // type 1 without a kick-off row: keeps its load list, mapped
      reg(30, 1, 1),                  // key 0x1A with its four additions
      reg(47, 1, 49),                 // class 49: dropped
      reg(51, 5, 6),                  // the linked regulation (type 6), key 17
      reg(105, 1, 32, -1, {9u << 14}),  // lead record of type 32: untouched, list cleared, no bit 8
      reg(149, 1, 1),                 // hard-coded exclusion
      reg(160, 3, 8),                 // type 8 linked to a later regulation: nothing to copy
      reg(166, 1, 7, 51),             // type 7 with its own key: cleared by the mapping, then takes 51's teams
      reg(170, 3, 9),                 // type 9 is a no-link type
      reg(200, 5, 6),
  };
  competition::KickoffTable ko;
  auto row = [&](int id, int key, std::vector<int> links = {}) { competition::KickoffRow r; r.id = id; r.key = key; r.links = std::move(links); ko.rows.push_back(r); };
  row(17, 7); row(30, 0x1A); row(51, 17); row(160, 0x7B, {200}); row(166, 17, {51}); row(170, 0x7B, {51}); row(200, 40);
  std::map<int, std::vector<uint32_t>> keys = {{7, {100, 101}}, {17, {102, 0x40000}}, {0x1A, {1}}, {0xE, {2}}, {0xD, {3}}, {0x49, {4}}, {0x4A, {5}}, {40, {6}}};
  std::map<uint32_t, uint32_t> handle = {{100, 100u << 14 | 5}, {101, 101u << 14 | 6}, {102, 102u << 14 | 7}};
  ml::RegulationRules rules;
  rules.no_link_types = {5, 4, 9, 10, 18, 24, 42, 44};

  const auto t = ml::build_creation_regulations(load, ko, keys, handle, rules);
  CHECK(t.size() == 10 && !find(t, 47) && !find(t, 149));
  const auto* r18 = find(t, 18);
  CHECK(r18 && r18->teams == (std::vector<uint32_t>{101u << 14 | 6}) && (r18->w304 & 0x100));
  const auto* r3 = find(t, 3);
  CHECK(r3 && r3->teams.empty() && !(r3->w304 & 0x100) && (r3->w308 >> 16 & 0x7F) == 0);
  const auto* r17 = find(t, 17);
  CHECK(r17 && r17->teams == (std::vector<uint32_t>{100u << 14 | 5, 101u << 14 | 6}) && (r17->w304 & 0x100) && (r17->w308 >> 16 & 0x7F) == 2);
  const auto* r30 = find(t, 30);
  CHECK(r30 && r30->teams == (std::vector<uint32_t>{1u << 14, 2u << 14, 3u << 14, 4u << 14, 5u << 14}));  // unmapped ids keep id << 14
  const auto* r51 = find(t, 51);
  CHECK(r51 && r51->teams == (std::vector<uint32_t>{102u << 14 | 7, 0xFFFFFFFFu}) && (r51->w304 & 0x100));
  const auto* r105 = find(t, 105);
  CHECK(r105 && r105->teams.empty() && !(r105->w304 & 0x100));
  const auto* r160 = find(t, 160);
  CHECK(r160 && r160->teams.empty() && !(r160->w304 & 0x100));
  const auto* r166 = find(t, 166);
  CHECK(r166 && r166->teams == r51->teams && (r166->w304 & 0x100) && (r166->w308 >> 16 & 0x7F) == 2);
  const auto* r170 = find(t, 170);
  CHECK(r170 && r170->teams.empty() && !(r170->w304 & 0x100));
  const auto* r200 = find(t, 200);
  CHECK(r200 && r200->teams == (std::vector<uint32_t>{6u << 14}));

  ml::World w;
  {
    auto t2 = t;
    t2[0].next = 77;  // RegWords::next (+0x78) is carried into the World (T7-A8-1)
    ml::World w2;
    ml::set_regulation_state(w2, t2);
    CHECK(w2.reg_words.at(t2[0].id).next == 77 && w2.reg_words.at(t2[1].id).next == t2[1].next);
  }
  ml::set_regulation_state(w, t);
  CHECK(w.regs.size() == 10 && w.reg_teams.count(17) && !w.reg_teams.count(3) && w.reg_words.at(166).w304 == 0x100);
  size_t leagues = 0;
  for (const auto& r : t) leagues += (r.w308 >> 23 & 0x3F) < 16 && (0xF9C2u >> (r.w308 >> 23 & 0x3F) & 1);
  CHECK(w.league_keys.size() == leagues);

  const auto nr = ml::build_nation_ranking({{1u << 14 | 0, 10}, {2u << 14 | 1, 30}, {3u << 14 | 2, 20}});
  CHECK(nr.size() == 3 && nr[0] == std::make_pair(2u << 14 | 1, 1u) && nr[1].first == (3u << 14 | 2) && nr[2] == std::make_pair(1u << 14 | 0, 3u));

  // club_record_order (synthetic): type 1/6/11 lists in table order (type 7 and cleared lists ignored, -1 skipped), then the extra keys in
  // order; a base id (id & 0x23FFF) already held is skipped (0x10065 is a variant of 101), and `keep` filters.
  {
    std::vector<ml::Regulation> s = {reg(1, 1, 7, -1, {50u << 14}), reg(2, 1, 1, -1, {101u << 14, 0xFFFFFFFFu, 100u << 14}),
                                     reg(3, 5, 6, -1, {100u << 14, 102u << 14}), reg(4, 1, 11, -1, {103u << 14})};
    const std::map<int, std::vector<uint32_t>> ek = {{69, {0x10065, 104, 999}}, {71, {102, 105}}, {0, {200}}};
    const auto o = ml::club_record_order(s, ek, {69, 71}, [](uint32_t id) { return id != 999; });
    CHECK(o == (std::vector<uint32_t>{101, 100, 102, 103, 104, 105}));
  }

  std::printf(fails ? "FAILED\n" : "regulation_setup_unit ok\n");
  return fails ? 1 : 0;
}
