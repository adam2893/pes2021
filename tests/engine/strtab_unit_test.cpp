// The reader of the game's text files on a file built here.
#include <cstdio>
#include <string>
#include <vector>

#include "formats/strtab/strtab.h"

namespace {
int fails = 0;
void check(bool ok, const char* what) { if (!ok) { ++fails; std::printf("FAIL %s\n", what); } }
void u16(std::vector<uint8_t>& b, uint32_t v) { b.push_back(uint8_t(v)); b.push_back(uint8_t(v >> 8)); }
void u32(std::vector<uint8_t>& b, uint32_t v) { u16(b, v & 0xFFFF); u16(b, v >> 16); }

std::vector<uint8_t> file(uint32_t group, const std::vector<std::pair<uint32_t, std::string>>& texts) {
  std::vector<uint8_t> b, pool;
  u32(b, 1); u32(b, 0);
  size_t size = 8 + 12 * texts.size();
  for (const auto& t : texts) size += t.second.size() + 1;
  u32(b, 20); u32(b, uint32_t(size)); u32(b, 0);
  u32(b, uint32_t(texts.size())); u32(b, group);
  for (const auto& [index, text] : texts) {
    u32(b, index); u16(b, uint32_t(text.size() + 1)); u16(b, uint32_t(text.size())); u32(b, uint32_t(8 + 12 * texts.size() + pool.size()));
    pool.insert(pool.end(), text.begin(), text.end()); pool.push_back(0);
  }
  b.insert(b.end(), pool.begin(), pool.end());
  return b;
}
}  // namespace

int main() {
  pes::strtab::TextTable t;
  const auto a = file(0xE2, {{3, "one"}, {7, "two %s"}}), b = file(0xE2, {{7, "zwei %s"}});
  t.add(a.data(), a.size());
  check(t.size() == 2 && t.find(0xE20003) == "one" && t.find(0xE20007) == "two %s", "texts by number");
  check(!t.find(0xE20004) && !t.find(3), "an unknown number has no text");
  t.add(b.data(), b.size());
  check(t.size() == 2 && t.find(0xE20007) == "zwei %s" && t.find(0xE20003) == "one", "a later file overrides");
  const auto c = file(1, {{0, "end \x11re.\n\x11rm, \x11rz, \x11r"}});
  t.add(c.data(), c.size());
  check(t.find(1 << 16) == "end PES 2021.\nmyPES, \x11rz, \x11r", "the names of the games");
  for (const size_t cut : {size_t(2), size_t(19), size_t(30), a.size() - 1}) {
    bool threw = false;
    try { t.add(a.data(), cut); } catch (const pes::strtab::Error&) { threw = true; }
    check(threw && t.find(0xE20007) == "zwei %s", "a cut file is refused and changes nothing");
  }
  std::printf(fails ? "strtab: %d failed\n" : "strtab: ok\n", fails);
  return fails != 0;
}
