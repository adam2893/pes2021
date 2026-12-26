// src/game/ml/save_slots.h over a storage in memory. No game data. Acceptance criteria, written first:
//  1. A career save and a session snapshot come back equal (byte-identical when saved again), with the header the host gave and the
//     career's club, date, version and kind. Titles hold any bytes.
//  2. Every single flipped bit and every shorter length of the file is refused with a reason, in load_slot and in list_slots. The file of
//     another program, an empty file and an empty slot too.
//  3. A newer file format, a newer world version and a too old one are refused, each with its own reason (their checksums are right).
//  4. The second save keeps the first as the previous one; a damaged current save does not replace the previous one; an intact save of a
//     newer program does.
//  5. A write that fails at any point leaves the slot loadable, with the old or the new save, and the previous one untouched or replaced
//     by the current one.
//  6. A wrong length of the world save does not allocate it. Slot numbers outside 1 to 9999 are refused. remove_slot removes both files.
//  7. A story scene that waits stops the save before anything is written.
#include <cstdio>
#include <map>
#include <stdexcept>
#include <string>

#include "ml/save_slots.h"

using namespace pes::ml;
using Bytes = std::vector<uint8_t>;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

struct Memory final : pes::storage::Storage {
  std::map<std::string, Bytes> files;
  int writes_left = 1 << 30;  // the write after these fails
  std::vector<std::string> names() override {
    std::vector<std::string> v;
    for (const auto& [n, b] : files) v.push_back(n);
    return v;
  }
  std::optional<Bytes> read(const std::string& n) override {
    const auto it = files.find(n);
    return it == files.end() ? std::nullopt : std::optional(it->second);
  }
  void write(const std::string& n, const Bytes& b) override {
    if (writes_left-- <= 0) throw std::runtime_error("disk full");
    files[n] = b;
  }
  void remove(const std::string& n) override { files.erase(n); }
};

static std::string reason(pes::storage::Storage& s, int slot, SlotFile which = SlotFile::Current) {
  try { (void)load_slot(s, slot, which); } catch (const std::runtime_error& e) { return e.what(); }
  return "";
}
static bool has(const std::string& s, const char* part) { return s.find(part) != std::string::npos; }

static uint64_t fnv(const Bytes& b, size_t n) {
  uint64_t h = 1469598103934665603ull;
  for (size_t i = 0; i < n; ++i) { h ^= b[i]; h *= 1099511628211ull; }
  return h;
}
static Bytes resealed(Bytes b) {  // the checksum of the changed content
  const uint64_t h = fnv(b, b.size() - 8);
  for (size_t i = 0; i < 8; ++i) b[b.size() - 8 + i] = uint8_t(h >> (8 * i));
  return b;
}

int main() {
  World w;
  w.players.resize(3);
  w.players[1].age = 31;
  w.teams.resize(1);
  w.teams[0].handle = 0x4001;
  w.manager_club = 0x4001; w.date = 0x0F070816; w.day = 45; w.objective_latch[88] = 1;
  pes::competition::Xorshift128 rng;
  rng.s = {1, 2, 3, 4};
  const auto alt = pes::competition::XorshiftAlt::from_seed(5);
  const std::string cur = "career_0003.sav", old = "career_0003.old";

  // 1.
  {
    Memory s;
    save_slot(s, 3, w, "K\xC3\xB6ln\n\0x", 1798300000);
    save_slot(s, 12, w, "", -1, &rng, &alt);
    SaveInfo i;
    const WorldSave c = load_slot(s, 3, SlotFile::Current, &i);
    CHECK(i == (SaveInfo{"K\xC3\xB6ln\n\0x", 0x4001, 0x0F070816, 1798300000, kWorldSaveVersion, SaveKind::Career}));
    CHECK(c.kind == SaveKind::Career && !c.rng && save_career(c.world) == save_career(w));
    const WorldSave d = load_slot(s, 12, SlotFile::Current, &i);
    CHECK(i.kind == SaveKind::SessionSnapshot && i.saved_at == -1 && d.rng && d.alt && save_session(d.world, *d.rng, &*d.alt) == save_session(w, rng, &alt));
    const auto l = list_slots(s);
    CHECK(l.size() == 2 && l[0].slot == 3 && l[1].slot == 12 && l[0].files.size() == 1 && l[0].files[0].info && l[0].files[0].info->date == w.date && l[0].files[0].fault.empty());
  }
  // 2.
  {
    Memory s;
    save_slot(s, 3, w, "A", 1);
    const Bytes good = s.files[cur];
    size_t accepted = 0;
    const auto refused = [&](Bytes b) {
      s.files[cur] = std::move(b);
      const auto l = list_slots(s);
      if (reason(s, 3).empty() || l.size() != 1 || l[0].files[0].info || l[0].files[0].fault.empty()) ++accepted;
    };
    for (size_t bit = 0; bit < good.size() * 8; ++bit) { Bytes b = good; b[bit / 8] ^= uint8_t(1 << bit % 8); refused(std::move(b)); }
    for (size_t n = 0; n < good.size(); ++n) refused(Bytes(good.begin(), good.begin() + long(n)));
    refused(Bytes(good.size(), 0));
    CHECK(accepted == 0);
    std::printf("damage: %zu flipped bits and %zu shorter lengths of a %zu byte file, %zu accepted\n", good.size() * 8, good.size(), good.size(), accepted);
    CHECK(has(reason(s, 3), "not a save"));
    s.files[cur] = Bytes(good.begin(), good.end() - 5);
    CHECK(has(reason(s, 3), "damaged or cut off"));
    CHECK(has(reason(s, 4), "empty") && has(reason(s, 3, SlotFile::Previous), "no earlier save"));
  }
  // 3. (file version at 8, world version at 20)
  {
    Memory s;
    save_slot(s, 3, w, "A", 1);
    const Bytes good = s.files[cur];
    const auto with = [&](size_t at, uint32_t v) {
      Bytes b = good;
      for (size_t i = 0; i < 4; ++i) b[at + i] = uint8_t(v >> (8 * i));
      s.files[cur] = resealed(b);
      return reason(s, 3);
    };
    CHECK(has(with(8, 2), "newer version") && has(with(20, kWorldSaveVersion + 1), "newer version") && has(with(20, kOldestWorldSave - 1), "no longer be loaded"));
    CHECK(with(20, kWorldSaveVersion).empty());
  }
  // 4.
  {
    Memory s;
    World a = w, b = w, c = w;
    b.day = 46; c.day = 47;
    const auto day = [&](SlotFile f) { return load_slot(s, 3, f).world.day; };
    save_slot(s, 3, a, "A", 1);
    CHECK(!s.files.count(old));
    save_slot(s, 3, b, "A", 2);
    CHECK(day(SlotFile::Current) == 46 && day(SlotFile::Previous) == 45);
    s.files[cur][30] ^= 1;
    CHECK(list_slots(s)[0].files.size() == 2 && !list_slots(s)[0].files[0].info && list_slots(s)[0].files[1].info);
    save_slot(s, 3, c, "A", 3);
    CHECK(day(SlotFile::Current) == 47 && day(SlotFile::Previous) == 45);
    s.files[cur][8] = 2;
    s.files[cur] = resealed(s.files[cur]);
    const Bytes newer = s.files[cur];
    save_slot(s, 3, a, "A", 4);
    CHECK(day(SlotFile::Current) == 45 && s.files[old] == newer);
    // 5.
    save_slot(s, 3, a, "A", 5);
    save_slot(s, 3, b, "A", 6);  // current 46, previous 45
    for (int ok = 0; ok < 3; ++ok) {
      Memory t = s;
      t.writes_left = ok;
      bool threw = false;
      try { save_slot(t, 3, c, "A", 7); } catch (const std::runtime_error&) { threw = true; }
      CHECK(threw == (ok < 2));
      CHECK(load_slot(t, 3).world.day == (ok < 2 ? 46 : 47) && load_slot(t, 3, SlotFile::Previous).world.day == (ok < 1 ? 45 : 46));
    }
    // 6.
    save_slot(s, 4, a, "B", 8);
    remove_slot(s, 3);
    CHECK(s.files.size() == 1 && s.files.count("career_0004.sav"));
  }
  {
    Memory s;
    save_slot(s, 3, w, "", 1);
    Bytes b = s.files[cur];
    for (size_t i = 0; i < 8; ++i) b[37 + i] = i == 6 ? 1 : 0;  // the length of the world save, after 37 bytes of header without a title
    s.files[cur] = resealed(b);
    CHECK(has(reason(s, 3), "damaged"));
    for (const int slot : {0, -1, 10000}) {
      bool threw = false;
      try { save_slot(s, slot, w, "", 1); } catch (const std::runtime_error&) { threw = true; }
      CHECK(threw);
    }
    s.files["career_12.sav"] = s.files["notes.txt"] = s.files["career_0005.sav.bak"] = {1, 2};
    CHECK(list_slots(s).size() == 1);
  }
  // 7.
  {
    Memory s;
    World open = w;
    open.scene_wait.open.push_back(7);
    bool threw = false;
    try { save_slot(s, 3, open, "", 1); } catch (const std::logic_error&) { threw = true; }
    CHECK(threw && s.files.empty());
  }
  std::printf(fails ? "FAILED: %d\n" : "ok\n", fails);
  return fails != 0;
}
