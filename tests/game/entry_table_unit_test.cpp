// K5a: unit checks of ml::build_entry_table on made-up teams and entries, including data a mod could hold that vanilla does not.
#include <cstdio>

#include "ml/entry_table.h"

using namespace pes;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

int main() {
  ml::EntryRules r;
  r.category_key = {ml::kNoKey, 5, 69, 70, 71, 72, 73, 75, ml::kNoKey, 74};
  r.aggregates = {{76, {2, 3}}, {78, {0, 1, 2, 3, 4}}, {79, {7, 9, 7}}};
  std::vector<ml::EntryTeam> t = {
      {10, "ZETA", 2, false, 2},  // category 2 -> 69
      {11, "ALPHA", 2, false, 2}, // sorts first in 69
      {12, "NATION E", 0, true, 2},  // national, no category key, UEFA -> 0
      {13, "NATION O", 0, true, 7},  // OFC -> 4
      {14, "NATION A", 0, true, 3},  // AFC -> 4, before NATION O by name
      {15, "NATION X", 0, true, 9},  // unknown confederation: no key
      {16, "CAF CLUB", 0, false, 5}, // non-national of a confederation-5 country -> 75
      {17, "PLAIN", 0, false, 2},    // no key
      {18, "MOD9", 9, false, 2},     // category 9 (unused in vanilla) -> 74
      {19, "MOD8", 8, false, 5},     // category 8 has no key; not national, confederation 5 -> 75
      {20, "NATION C", 0, true, 4},  // CONMEBOL -> 3
  };
  std::vector<ml::EntryRow> e = {
      {101, 30, 2}, {102, 30, 1}, {103, 30, 3},  // comp 30 -> key 7, in slot order 102, 101, 103
      {201, 31, 1}, {202, 31, 2},                // comp 31 -> key 7 too: key already claimed, skipped
      {301, 32, 1}, {101, 32, 2},                // comp 32 -> key 9; 101 in two competitions
      {401, 30, 0},                              // slot 0: key 0xFFFF sorts last; comp 30 already claimed key 7, so dropped
      {501, 33, 1},                              // comp 33 has no key
  };
  const std::map<int, int> ck = {{30, 7}, {31, 7}, {32, 9}};
  const auto m = ml::build_entry_table(t, e, ck, r);
  auto at = [&](int k) { const auto it = m.find(k); return it == m.end() ? std::vector<uint32_t>{} : it->second; };
  CHECK((at(69) == std::vector<uint32_t>{11, 10}));
  CHECK((at(0) == std::vector<uint32_t>{12}));
  CHECK((at(4) == std::vector<uint32_t>{14, 13}));
  CHECK((at(3) == std::vector<uint32_t>{20}));
  CHECK((at(75) == std::vector<uint32_t>{16, 19}));  // CAF CLUB, MOD8 by name
  CHECK((at(74) == std::vector<uint32_t>{18}));
  CHECK((at(7) == std::vector<uint32_t>{102, 101, 103}));
  CHECK((at(9) == std::vector<uint32_t>{301, 101}));
  CHECK((at(78) == std::vector<uint32_t>{12, 13, 14, 20}));  // sorted union of 0..4
  CHECK((at(79) == std::vector<uint32_t>{101, 102, 103, 301}));  // 7 and 9 (7 twice), no duplicates
  CHECK((at(76) == std::vector<uint32_t>{20}));  // keys 2 (empty) and 3
  bool nobody = true;
  for (const auto& [k, v] : m)
    for (uint32_t x : v) nobody = nobody && x != 15 && x != 17 && x != 201 && x != 202 && x != 401 && x != 501;
  CHECK(nobody);
  std::printf(fails ? "FAILED\n" : "entry_table_unit ok\n");
  return fails ? 1 : 0;
}
