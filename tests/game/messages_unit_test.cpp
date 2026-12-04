// S1d N3 (stop purge), acceptance AC1: ml::message_clear gives FUN_140AC6EA0's free image, and ml::messages_keep_only clears exactly the
// records whose id is not kept, in place, leaving kept records unchanged.
#include <cstdio>

#include "ml/messages.h"

using namespace pes;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static bool same(const ml::World::Message& x, const ml::World::Message& y) {
  return x.id == y.id && x.a == y.a && x.b == y.b && x.c == y.c && x.team == y.team && x.w20 == y.w20 && x.pad22 == y.pad22 &&
         x.w24 == y.w24 && x.w28 == y.w28 && x.w2a == y.w2a && x.w2c == y.w2c && x.w30 == y.w30 && x.pad32 == y.pad32 && x.date == y.date;
}

int main() {
  ml::World::Message f;
  ml::message_clear(f);
  // the 0x38 bytes of every free record in probes 42 and 74
  CHECK(f.id == 0xFF && f.a == 0xFFFF && f.b == 0xFFFF && f.c == 0xFFFF && f.team == 0xFFFFFFFFu && f.w20 == 0xFFFF);
  CHECK(f.pad22[0] == 0 && f.pad22[1] == 0 && f.w24 == 0xFFFFFFFFu && f.w28 == 0 && f.w2a == 0 && f.w2c == 0xFFFF && f.w30 == 0xFFFF);
  CHECK(f.pad32[0] == 0 && f.pad32[1] == 0 && f.date == 0xFFFF);

  ml::World w;
  const uint32_t ids[] = {0x1B, 0x33, 0xFF, 0x37, 0x2E, 0x6F, 3, 0x70, 0x71, 0x6D};
  for (uint32_t k = 0; k < 10; ++k) {
    ml::World::Message m;
    m.id = ids[k];
    m.a = 100 + k;
    m.team = 7u << 14 | k;
    m.date = 0x010107E7;
    m.pad22 = {1, 2};
    w.messages.push_back(m);
  }
  const auto before = w.messages;
  ml::messages_keep_only(w, ml::kStopPurgeKeep);
  CHECK(w.messages.size() == before.size());
  for (size_t k = 0; k < 10; ++k) {
    const bool kept = ids[k] == 0x1B || ids[k] == 0x37 || ids[k] == 0x6F || ids[k] == 3 || ids[k] == 0x70;
    CHECK(kept ? same(w.messages[k], before[k]) : same(w.messages[k], f));
  }
  // an empty keep list clears every record
  ml::messages_keep_only(w, {});
  for (const auto& m : w.messages) CHECK(same(m, f));
  std::printf(fails ? "messages_unit: %d failures\n" : "messages_unit: ok\n", fails);
  return fails ? 1 : 0;
}
