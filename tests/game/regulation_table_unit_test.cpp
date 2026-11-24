// K5a: unit checks of ml::build_regulation_table on made-up rows, including data a mod could hold that vanilla does not: an unknown
// competition or kind, a type from 0x35, more than 48 entrants, a duplicated competition id, a child whose main is missing.
#include <cstdio>

#include "ml/regulation_table.h"

using namespace pes;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static void put32(std::vector<uint8_t>& r, size_t o, uint32_t v) { for (int i = 0; i < 4; ++i) r[o + i] = uint8_t(v >> 8 * i); }

static pesdb::CompetitionRegulation reg(int id, int parent, int comp, int kind, uint32_t type, uint32_t stage, int below = 0, int link = 0) {
  pesdb::CompetitionRegulation r;
  r.raw.assign(pesdb::kRegulationSize, 0);
  r.raw[0] = uint8_t(below); r.raw[1] = uint8_t(below >> 8);
  r.raw[2] = uint8_t(id); r.raw[3] = uint8_t(id >> 8);
  r.raw[4] = uint8_t(link); r.raw[5] = uint8_t(link >> 8);
  r.raw[6] = uint8_t(parent); r.raw[7] = uint8_t(parent >> 8);
  r.raw[8] = uint8_t(comp);
  r.raw[9] = uint8_t(kind);
  put32(r.raw, 0xC, type << 12);
  put32(r.raw, 0x10, stage << 18);
  return r;
}
static pesdb::Competition comp(int id, uint32_t dword4) {
  pesdb::Competition c;
  c.id = uint8_t(id);
  for (int i = 0; i < 4; ++i) c.raw[4 + i] = uint8_t(dword4 >> 8 * i);
  c.raw[5] = uint8_t(id);  // byte 5 is inside dword +4: the id wins over dword4's byte 1
  return c;
}

int main() {
  ml::RegulationRules rules;
  rules.pot_key = {0, 1, 0, 0};
  rules.child_type = {{3, 9}, {4, 0}};
  std::vector<pesdb::CompetitionKind> kinds(1);
  kinds[0].id = 2;
  kinds[0].unknown[0] = uint8_t(3 << 3 | 1);  // main 3 -> kind 1, child 1 -> kind 2
  std::vector<pesdb::Competition> comps = {comp(10, 0), comp(11, 0), comp(11, 1u << 19)};  // comp 11 twice: the second row wins
  std::vector<pesdb::CompetitionEntry> ents;
  for (uint32_t i = 0; i < 50; ++i) ents.push_back({100 + i, 0, 10, i + 1});  // 50 entrants: 48 kept
  ents.push_back({0x40000, 0, 11, 1});  // an id from 0x40000 becomes handle -1
  std::vector<pesdb::CompetitionRegulation> regs = {
      reg(5, 0, 10, 2, 3, 0, 40, 41),  // main, kind 1: below and link from the file
      reg(6, 0, 10, 9, 0x35, 1),       // main of the same comp: copies reg 5's teams; type 0x35 -> 0; unknown kind -> 0
      reg(7, 0, 11, 2, 1, 0),          // main of comp 11 (pot key from the second comp 11 row)
      reg(1030, 5, 10, 0, 3, 0),       // child of 5: type 3 -> 9, kind from the parent's kind row (child bits), parent's +0x230
      reg(1031, 7, 11, 0, 4, 0),       // child of 7: type 4 maps to 0, so it is kept
      reg(1032, 99, 12, 0, 1, 0),      // child of a missing main: skipped
      reg(8, 0, 13, 2, 1, 2),          // unknown competition
  };
  const auto t = ml::build_regulation_table(regs, comps, kinds, ents, rules);
  CHECK(t.size() == 6);
  auto at = [&](int id) -> const ml::Regulation& { for (const auto& g : t) if (g.id == id) return g; static ml::Regulation none; return none; };
  for (size_t i = 1; i < t.size(); ++i) CHECK(t[i - 1].id < t[i].id);
  CHECK(at(5).teams.size() == 48 && at(5).teams[0] == 100u << 14 && at(5).teams[47] == 147u << 14);
  CHECK((at(5).w308 >> 16 & 0x7F) == 48);
  CHECK(at(5).kind == 1 && at(5).below == 40 && at(5).link == 41);
  CHECK(at(6).teams == at(5).teams);
  CHECK((at(6).w308 >> 23 & 0x3F) == 0 && at(6).kind == 0 && at(6).below == -1);
  CHECK(at(7).teams.size() == 1 && at(7).teams[0] == 0xFFFFFFFFu);
  CHECK(at(7).w230 == 1);
  CHECK(at(1030).parent == 5 && at(1030).teams.empty() && (at(1030).w308 >> 23 & 0x3F) == 9 && at(1030).kind == 2);
  CHECK(at(1030).w230 == at(5).w230);
  CHECK(at(1031).parent == 7 && (at(1031).w308 >> 23 & 0x3F) == 4 && at(1031).w230 == 1);
  CHECK(at(8).id == 8 && at(8).teams.empty());
  // chain: mains sorted by stage << 16 | comp << 20 | id: 5 (stage 0), 6 (stage 1), 7 (stage 0), 8 (stage 2)
  CHECK(at(5).next == 6 && at(5).prev == -1);
  CHECK(at(6).prev == 5 && at(6).next == -1);
  CHECK(at(8).prev == 7);
  CHECK(at(1030).next == 6 && at(1030).prev == -1);  // a child takes its parent's links
  // regulation_ball: the last condition-0x1A row (kind byte masked to 6 bits) wins; with none, the first ball record's id
  std::vector<uint8_t> cond = {7, 0, 1, 0, 0x1A, 0, 0, 0,  9, 0, 2, 0, 0x01, 0, 0, 0,  0x34, 0x12, 3, 0, 0x5A, 0, 0, 0};
  std::vector<uint8_t> ball(0x8C * 2, 0);
  ball[0] = 5; ball[0x8C] = 6;
  CHECK(ml::regulation_ball(cond, ball) == 0x1234);
  cond.resize(16);
  CHECK(ml::regulation_ball(cond, ball) == 7);
  cond[4] = 0x1B;
  CHECK(ml::regulation_ball(cond, ball) == 5);
  CHECK(ml::regulation_ball({}, {}) == 0);
  std::printf(fails ? "FAILED\n" : "regulation_table_unit ok\n");
  return fails ? 1 : 0;
}
