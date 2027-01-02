#include "ml/save_slots.h"

#include <zlib.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <map>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace pes::ml {
namespace {

using Bytes = std::vector<uint8_t>;

constexpr char kMagic[8] = {'P', 'E', 'S', 'M', 'L', 'S', 'L', 'T'};
constexpr uint32_t kFileVersion = 1;
constexpr const char* kExtension[2] = {".sav", ".old"};  // by SlotFile

[[noreturn]] void fail(const std::string& why) { throw std::runtime_error("save file: " + why); }

template <class T> void put(Bytes& b, T v) {
  for (size_t i = 0; i < sizeof(T); ++i) b.push_back(uint8_t(std::make_unsigned_t<T>(v) >> (8 * i)));
}
template <class T> T get(const uint8_t*& p, const uint8_t* end) {
  if (size_t(end - p) < sizeof(T)) fail("damaged or cut off");
  std::make_unsigned_t<T> v = 0;
  for (size_t i = 0; i < sizeof(T); ++i) v = std::make_unsigned_t<T>(v | std::make_unsigned_t<T>(p[i]) << (8 * i));
  p += sizeof(T);
  return T(v);
}

uint64_t fnv(const uint8_t* p, size_t n) {
  uint64_t h = 1469598103934665603ull;
  for (size_t i = 0; i < n; ++i) { h ^= p[i]; h *= 1099511628211ull; }
  return h;
}

std::string file_name(int slot, SlotFile which) {
  if (slot < 1 || slot > 9999) fail("slot numbers go from 1 to 9999");
  char n[24];
  std::snprintf(n, sizeof n, "career_%04d%s", slot, kExtension[size_t(which)]);
  return n;
}

// Magic and checksum: the file is one of ours and complete, whatever its version.
void check_intact(const Bytes& b) {
  if (b.size() < sizeof kMagic || std::memcmp(b.data(), kMagic, sizeof kMagic) != 0) fail("not a save of this program");
  if (b.size() < sizeof kMagic + 4 + 8) fail("damaged or cut off");
  const uint8_t* tail = b.data() + b.size() - 8;
  if (get<uint64_t>(tail, b.data() + b.size()) != fnv(b.data(), b.size() - 8)) fail("damaged or cut off");
}
bool intact(const Bytes& b) {
  try { check_intact(b); } catch (const std::runtime_error&) { return false; }
  return true;
}

// Checks the file and reads its header; `packed` is left at the length of the world save.
SaveInfo read_info(const Bytes& b, const uint8_t** packed = nullptr) {
  check_intact(b);
  const uint8_t *p = b.data() + sizeof kMagic, *end = b.data() + b.size() - 8;
  if (get<uint32_t>(p, end) != kFileVersion) fail("made by a newer version of this program");
  SaveInfo i;
  i.saved_at = get<int64_t>(p, end);
  i.world_version = get<uint32_t>(p, end);
  i.kind = SaveKind(get<uint8_t>(p, end));
  i.club = get<uint32_t>(p, end);
  i.date = get<uint32_t>(p, end);
  const uint32_t n = get<uint32_t>(p, end);
  if (n > size_t(end - p)) fail("damaged or cut off");
  i.title.assign(reinterpret_cast<const char*>(p), n);
  p += n;
  if (i.world_version > kWorldSaveVersion) fail("made by a newer version of this program");
  if (i.world_version < kOldestWorldSave) fail("made by a version of this program whose careers can no longer be loaded");
  if (packed) *packed = p;
  return i;
}

Bytes pack(const SaveInfo& i, const Bytes& world) {
  Bytes b(kMagic, kMagic + sizeof kMagic);
  put(b, kFileVersion);
  put(b, i.saved_at);
  put(b, i.world_version);
  put(b, uint8_t(i.kind));
  put(b, i.club);
  put(b, i.date);
  put(b, uint32_t(i.title.size()));
  b.insert(b.end(), i.title.begin(), i.title.end());
  put(b, uint64_t(world.size()));
  const size_t head = b.size();
  uLongf n = compressBound(uLong(world.size()));
  b.resize(head + n);
  if (compress2(b.data() + head, &n, world.data(), uLong(world.size()), Z_BEST_SPEED) != Z_OK) fail("packing failed");
  b.resize(head + n);
  put(b, fnv(b.data(), b.size()));
  return b;
}

Bytes unpack(const Bytes& b, const uint8_t* p) {
  const uint8_t* end = b.data() + b.size() - 8;
  const uint64_t size = get<uint64_t>(p, end);
  const uint64_t packed = uint64_t(end - p);
  if (size / 1100 > packed) fail("damaged or cut off");  // zlib packs at most about 1:1032: no huge allocation for a wrong length
  Bytes world(size);
  uLongf n = uLongf(size);
  if (uncompress(world.data(), &n, p, uLong(packed)) != Z_OK || n != size) fail("damaged or cut off");
  return world;
}

}  // namespace

void save_slot(storage::Storage& s, int slot, const World& w, const std::string& title, int64_t saved_at,
               const pes::competition::Xorshift128* rng, const pes::competition::XorshiftAlt* alt) {
  const std::string name = file_name(slot, SlotFile::Current);
  const SaveInfo info{title, w.manager_club, w.date, saved_at, kWorldSaveVersion, rng ? SaveKind::SessionSnapshot : SaveKind::Career};
  const Bytes file = pack(info, rng ? save_session(w, *rng, alt) : save_career(w));
  if (const auto now = s.read(name); now && intact(*now)) s.write(file_name(slot, SlotFile::Previous), *now);
  s.write(name, file);
}

WorldSave load_slot(storage::Storage& s, int slot, SlotFile which, SaveInfo* info) {
  const auto b = s.read(file_name(slot, which));
  if (!b) fail(which == SlotFile::Current ? "the slot is empty" : "the slot has no earlier save");
  const uint8_t* p = nullptr;
  const SaveInfo i = read_info(*b, &p);
  WorldSave w = load_world(unpack(*b, p));
  if (info) *info = i;
  return w;
}

std::vector<SlotEntry> list_slots(storage::Storage& s) {
  std::map<int, SlotEntry> slots;
  for (const std::string& n : s.names()) {
    int slot = 0;
    if (std::sscanf(n.c_str(), "career_%d", &slot) != 1 || slot < 1 || slot > 9999) continue;
    for (const SlotFile which : {SlotFile::Current, SlotFile::Previous}) {
      if (n != file_name(slot, which)) continue;
      SlotEntry::File f{which, {}, {}};
      try {
        const auto b = s.read(n);
        if (!b) continue;  // removed since names()
        f.info = read_info(*b);
      } catch (const std::runtime_error& e) { f.fault = e.what(); }
      slots[slot].slot = slot;
      slots[slot].files.push_back(std::move(f));
    }
  }
  std::vector<SlotEntry> v;
  for (auto& [slot, e] : slots) {
    std::sort(e.files.begin(), e.files.end(), [](const auto& a, const auto& b) { return a.which < b.which; });
    v.push_back(std::move(e));
  }
  return v;
}

std::optional<int> newest_slot(storage::Storage& s) {
  std::optional<int> slot;
  int64_t newest = 0;
  for (const SlotEntry& e : list_slots(s))
    for (const auto& f : e.files)
      if (f.which == SlotFile::Current && f.info && (!slot || f.info->saved_at > newest)) { slot = e.slot; newest = f.info->saved_at; }
  return slot;
}

std::vector<std::string> SlotFiles::names() {
  std::vector<std::string> out;
  for (const std::string& n : all_.names()) if (n.starts_with(prefix_)) out.push_back(n.substr(prefix_.size()));
  return out;
}

void remove_slot(storage::Storage& s, int slot) {
  s.remove(file_name(slot, SlotFile::Previous));
  s.remove(file_name(slot, SlotFile::Current));
}

}  // namespace pes::ml
