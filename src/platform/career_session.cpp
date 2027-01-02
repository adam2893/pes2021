#include "career_session.h"

#include <ctime>
#include <stdexcept>

#include "match/stand_in.h"
#include "ml/general_settings.h"
#include "ml/shirt_numbers.h"
#include "ml/world_save.h"
#include "pc/career_files.h"
#include "pc/construct_world.h"
#include "pc/exe_tables.h"

namespace pes::platform {
namespace {

pes::vfs::Vfs mounted(const std::string& data) {
  pes::vfs::Vfs v;
  v.mount_game(data);
  return v;
}

// The career's tables from the game's files. A mod whose database cannot be read is named: nobody finds it from the reader's words alone.
template <class Read>
auto of_database(const pes::vfs::Vfs& files, const pes::vfs::ModSet& mods, Read read) -> decltype(read()) {
  try {
    return read();
  } catch (const std::exception& e) {
    std::string from;
    for (const std::string& path : files.paths("common/etc/pesdb/"))
      if (const pes::vfs::Mod* m = mods.owner(files, path); m && from.find(m->folder) == std::string::npos) from += (from.empty() ? "" : ", ") + m->folder;
    if (from.empty()) throw;
    throw std::runtime_error(std::string(e.what()) + "; the database comes from the mods: " + from);
  }
}

}  // namespace

CareerSession::CareerSession(const std::string& data_dir, const std::string& saves_dir, const std::string& language, const std::string& mods_dir)
    : data(data_dir), exe(data_dir + "/../PES2021.exe"), files(saves_dir), vfs(mounted(data)), mods(pes::vfs::mount_mods(vfs, mods_dir)),
      tables(read_ml_tables(exe)), names(of_database(vfs, mods, [&] { return CareerNames(vfs, language); })) {
  if (!tables.complete()) throw std::runtime_error("PES2021.exe beside the Data folder is missing or not version 1.01.00");
  of_database(vfs, mods, [&] {
    tables.competitions.derbies = read_derbies(vfs);
    tables.competitions.grounds = read_grounds(vfs);
    read_ground_weather(vfs, tables.competitions.weather);
    tables.competitions.card_rules = read_card_rules(vfs);
    read_scout_countries(vfs, tables.transfers.scout);
    read_fixed_fields(vfs, tables.development);
  });
  career.play_match = [this](const pes::match::Setup& s) { return pes::match::stand_in_match(s, tables.development.rating); };
  chance(std::random_device{}());
}

void CareerSession::chance(uint32_t number) {
  chance_number = number;
  lots.seed(number);
  for (uint32_t& s : career.rng.s) s = uint32_t(lots()) | 1u;
  career.alt = pes::competition::XorshiftAlt::from_seed(uint32_t(lots()));
}

std::vector<std::string> CareerSession::load(int number, pes::ml::SlotFile which, pes::ml::SaveInfo* info, Kind kind) {
  pes::ml::SaveInfo read;
  pes::ml::WorldSave s = pes::ml::load_slot(slots(kind), number, which, &read);
  if (s.world.mode.kind != kind) throw std::runtime_error("slot " + std::to_string(number) + " holds a game of another mode");
  if (open) pes::ml::keep_process_state(career.world, s.world);
  career.world = std::move(s.world);
  career.reports.reset();
  if (s.rng) career.rng.s = s.rng->s;  // a session snapshot brings its own
  if (s.alt) career.alt = *s.alt;
  std::vector<std::string> notes;
  if (read.world_version < 40) notes = pes::ml::complete_tactics(career.world, career_tactics(vfs, exe), teams_of_coaches(vfs), tables.development.rating);
  if (read.world_version < 45) pes::ml::complete_shirts(career.world);
  if (read.world_version < 50) pes::ml::complete_nation_shirts(career.world);
  // Players and teams are kept by their numbers, so a career goes with the database it was begun with (docs/ui7-plan.md section 4).
  size_t strangers = 0;
  for (const auto& p : career.world.players) strangers += p.id30 != 0 && !names.knows_player(p.id30);
  if (strangers) notes.push_back(std::to_string(strangers) + " players of this career are not in the database of today: it was begun with other mods, and they have no names");
  slot = number;
  manager = read.title;
  if (info) *info = std::move(read);
  opened();
  return notes;
}

void CareerSession::save(int number) {
  pes::ml::save_slot(slots(career.world.mode.kind), number, career.world, manager, int64_t(std::time(nullptr)));
  slot = number;
  unsaved = false;
}

bool CareerSession::save_itself() {
  const bool mode = career.world.mode.kind != Kind::career;   // it stops only where its menu comes back
  if (!(mode ? career.world.auto_save : pes::ml::saves_itself(career.world))) return false;
  save(slot);
  return true;
}

void CareerSession::begin(uint32_t club, const CareerSettings& settings, std::string manager_name, uint32_t seed, std::optional<uint32_t> second_seed) {
  auto c = of_database(vfs, mods, [&] { return construct_world(vfs, exe, club, seed, pes::ml::World{}, settings); });
  if (!c.ok() || !c.s0) throw std::runtime_error("the career cannot be created: " + (c.issues.empty() ? std::string("unknown reason") : c.issues.front()));
  career.world = std::move(c.world);
  career.rng.s = c.rng.s;
  if (second_seed) career.alt = pes::competition::XorshiftAlt::from_seed(*second_seed);
  manager = std::move(manager_name);
  pes::ml::career_begins(career, tables);
  opened();
}

int CareerSession::music_of(int competition) const {
  const auto* row = tables.competitions.kickoff.find(competition);
  return row ? row->music : 0;
}

int CareerSession::music_of_next_match() const {
  const auto ahead = ml::view::manager_matches(career.world, false);
  return ahead.empty() ? 0 : music_of(int(ahead.front().competition));
}

void CareerSession::opened() {
  open = true;
  unsaved = false;
  search = {};
  compared.reset();
  pes::ml::career_loaded(career.world, tables, pes::ml::played_options(career));  // before any command can change what the clubs' agents know of the players
}

}  // namespace pes::platform
