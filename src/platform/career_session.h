// An open career and what it takes to carry it on: the game's data, the names, the saves and what is left to chance. The typed commands (career_cli) and
// the original's screens (menu_cli) play through it; the order of things at a stop is ml/career.h's. Nothing is printed or shown here.
#pragma once
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <vector>

#include "file_storage.h"
#include "ml/career.h"
#include "ml/player_search.h"
#include "ml/save_slots.h"
#include "pc/career_names.h"
#include "pc/construct_world.h"
#include "vfs/mods.h"
#include "vfs/vfs.h"

namespace pes::platform {
class Pages;

struct CareerSession {
  // data_dir: the game's Data folder, with PES2021.exe beside it. language: folder of the game's texts. Throws std::runtime_error when they cannot be used.
  // mods_dir: the folder of the user's mods (vfs/mods.h); empty or not there: none.
  CareerSession(const std::string& data_dir, const std::string& saves_dir, const std::string& language, const std::string& mods_dir = "");
  CareerSession(const CareerSession&) = delete;
  CareerSession& operator=(const CareerSession&) = delete;

  std::string data, exe;           // the Data folder, the program file
  FileStorage files;
  pes::vfs::Vfs vfs;
  pes::vfs::ModSet mods;           // laid over the game's files in vfs
  pes::ml::MlTables tables;
  CareerNames names;
  pes::ml::Career career;          // his matches are played by the stand-in unless the owner sets another play_match
  // Who shows a match outside a career instead of the stand-in's result; empty: nobody, as the program starts. It is called with the match menu open and the
  // setup finished, opens its own page and brings no report (docs/integration.md on the branch of that name).
  std::function<void(Pages&, std::shared_ptr<const pes::match::Setup>, uint32_t now)> shown_match;
  std::string manager;             // his name
  pes::ml::view::SearchMemory search;   // of this career, never saved
  std::optional<uint32_t> compared;     // the player every list of players compares its own with; never saved
  std::optional<size_t> last_tip;       // of the loading page
  bool open = false, unsaved = false;
  int slot = 1;                    // of the last save or load

  // Everything of this session that is left to chance comes from one number: the start of the program's two generators (the game's start at the clock)
  // and the seed of a new career that names none. The constructor takes a random one.
  void chance(uint32_t number);
  uint32_t chance_number = 0;
  std::mt19937 lots;

  // The modes League and Cup are games of this session too (ml::World::mode), each with slots of its own.
  using Kind = pes::ml::World::Mode::Kind;
  pes::storage::Storage& slots(Kind kind) { return kind == Kind::league ? leagues_ : kind == Kind::cup ? static_cast<pes::storage::Storage&>(cups_) : files; }

  // Reads a slot and opens it. Returns what had to be completed in an older save. Throws std::runtime_error as load_slot; the open career then stands.
  std::vector<std::string> load(int slot, pes::ml::SlotFile which = pes::ml::SlotFile::Current, pes::ml::SaveInfo* info = nullptr, Kind kind = Kind::career);
  void save(int slot);
  bool save_itself();              // "Auto-save": into the place of the open career, when it does so today; false when not
  // A new career in place of the open one: "New" of the menus and of the typed commands. Throws std::runtime_error when it cannot be; the open one then
  // stands. second_seed: of the program's second generator, which otherwise goes on.
  void begin(uint32_t club, const CareerSettings& settings, std::string manager_name, uint32_t seed, std::optional<uint32_t> second_seed = std::nullopt);
  // The kind of music of a page about a competition, or about his next match (0x140E9FE70, 0x140E9FF20); 0, the songs, where the game names none.
  int music_of(int competition) const;
  int music_of_next_match() const;
  void opened();                   // the world has just been loaded or built

 private:
  pes::ml::SlotFiles leagues_{files, pes::ml::kLeagueFiles}, cups_{files, pes::ml::kCupFiles};
};

}  // namespace pes::platform
