// Career saves as files: numbered slots over a storage::Storage, each with a small header and the save before the last one.
//
// A slot is "career_0001.sav" and, from the second save on, "career_0001.old": the last save that was intact when it was replaced. Both are
// written whole or not at all (storage.h), the old one first, so at every moment at least one intact save of the slot exists. A damaged
// current save never replaces the old one. Loading the old one is a separate request: nothing falls back to it silently.
//
// File: "PESMLSLT", u32 file version, i64 saved_at, u32 world version, u8 kind, u32 club, u32 date, u32 length + title, u64 length of the
// world save (world_save.h), the world save packed with zlib, u64 FNV-1a of everything before it. Little-endian. The first 8 bytes, the
// file version after them and the checksum at the end stay so in every later version: a damaged file and a newer one are told apart.
#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "ml/world_save.h"
#include "storage/storage.h"

namespace pes::ml {

struct SaveInfo {
  std::string title;            // UTF-8, the host's text (the club's name)
  uint32_t club = 0xFFFFFFFFu;  // team handle of the manager's club; 0xFFFFFFFF without a post
  uint32_t date = 0;            // the career's date word
  int64_t saved_at = 0;         // seconds since 1970, from the host's clock
  uint32_t world_version = 0;
  SaveKind kind = SaveKind::Career;
  bool operator==(const SaveInfo&) const = default;
};

enum class SlotFile : uint8_t { Current, Previous };

struct SlotEntry {
  struct File {
    SlotFile which = SlotFile::Current;
    std::optional<SaveInfo> info;  // none: the file cannot be loaded, `fault` says why
    std::string fault;
  };
  int slot = 0;
  std::vector<File> files;  // current, then previous; one of them may be missing
};

// Without generators a career save, with them a session snapshot (world_save.h). Throws std::logic_error as those do and
// std::runtime_error when the storage fails; the slot then still holds what it held.
void save_slot(storage::Storage& s, int slot, const World& w, const std::string& title, int64_t saved_at,
               const pes::competition::Xorshift128* rng = nullptr, const pes::competition::XorshiftAlt* alt = nullptr);

// Throws std::runtime_error with the reason: empty slot, no save of this program, damaged or cut off, made by a newer program, too old.
WorldSave load_slot(storage::Storage& s, int slot, SlotFile which = SlotFile::Current, SaveInfo* info = nullptr);

std::vector<SlotEntry> list_slots(storage::Storage& s);  // by slot number; reads and checks every file
std::optional<int> newest_slot(storage::Storage& s);      // the one written last that can be read: what "Continue" goes on with

void remove_slot(storage::Storage& s, int slot);  // both files

// The slots of something else beside the careers in the same storage: their files have `prefix` before their names.
class SlotFiles : public storage::Storage {
 public:
  SlotFiles(storage::Storage& all, std::string prefix) : all_(all), prefix_(std::move(prefix)) {}
  std::vector<std::string> names() override;
  std::optional<std::vector<uint8_t>> read(const std::string& name) override { return all_.read(prefix_ + name); }
  void write(const std::string& name, const std::vector<uint8_t>& bytes) override { all_.write(prefix_ + name, bytes); }
  void remove(const std::string& name) override { all_.remove(prefix_ + name); }

 private:
  storage::Storage& all_;
  std::string prefix_;
};
inline constexpr const char *kTeamFiles = "team_", *kLeagueFiles = "league_", *kCupFiles = "cup_";

}  // namespace pes::ml
