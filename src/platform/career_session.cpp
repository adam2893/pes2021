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

}  // namespace

CareerSession::CareerSession(const std::string& data_dir, const std::string& saves_dir, const std::string& language)
    : data(data_dir), exe(data_dir + "/../PES2021.exe"), files(saves_dir), vfs(mounted(data)), tables(read_ml_tables(exe)), names(vfs, language) {
  if (!tables.complete()) throw std::runtime_error("PES2021.exe beside the Data folder is missing or not version 1.01.00");
  tables.competitions.derbies = read_derbies(data);
  tables.competitions.grounds = read_grounds(data);
  tables.competitions.card_rules = read_card_rules(vfs);
  read_scout_countries(vfs, tables.transfers.scout);
  read_fixed_fields(vfs, tables.development);
  career.play_match = [this](const pes::match::Setup& s) { return pes::match::stand_in_match(s, tables.development.rating); };
  chance(std::random_device{}());
}

void CareerSession::chance(uint32_t number) {
  chance_number = number;
  lots.seed(number);
  for (uint32_t& s : career.rng.s) s = uint32_t(lots()) | 1u;
  career.alt = pes::competition::XorshiftAlt::from_seed(uint32_t(lots()));
}

std::vector<std::string> CareerSession::load(int number, pes::ml::SlotFile which, pes::ml::SaveInfo* info) {
  pes::ml::SaveInfo read;
  pes::ml::WorldSave s = pes::ml::load_slot(files, number, which, &read);
  if (open) pes::ml::keep_process_state(career.world, s.world);
  career.world = std::move(s.world);
  if (s.rng) career.rng.s = s.rng->s;  // a session snapshot brings its own
  if (s.alt) career.alt = *s.alt;
  std::vector<std::string> notes;
  if (read.world_version < 40) notes = pes::ml::complete_tactics(career.world, career_tactics(vfs, exe), teams_of_coaches(vfs), tables.development.rating);
  if (read.world_version < 45) pes::ml::complete_shirts(career.world);
  slot = number;
  manager = read.title;
  if (info) *info = std::move(read);
  opened();
  return notes;
}

void CareerSession::save(int number) {
  pes::ml::save_slot(files, number, career.world, manager, int64_t(std::time(nullptr)));
  slot = number;
  unsaved = false;
}

bool CareerSession::save_itself() {
  if (!pes::ml::saves_itself(career.world)) return false;
  save(slot);
  return true;
}

void CareerSession::begin(uint32_t club, const CareerSettings& settings, std::string manager_name, uint32_t seed, std::optional<uint32_t> second_seed) {
  auto c = construct_world(vfs, exe, club, seed, pes::ml::World{}, settings);
  if (!c.ok() || !c.s0) throw std::runtime_error("the career cannot be created: " + (c.issues.empty() ? std::string("unknown reason") : c.issues.front()));
  career.world = std::move(c.world);
  career.rng.s = c.rng.s;
  if (second_seed) career.alt = pes::competition::XorshiftAlt::from_seed(*second_seed);
  manager = std::move(manager_name);
  pes::ml::career_begins(career, tables);
  opened();
}

void CareerSession::opened() {
  open = true;
  unsaved = false;
  search = {};
  compared.reset();
  pes::ml::career_loaded(career.world, tables, pes::ml::played_options(career));  // before any command can change what the clubs' agents know of the players
}

}  // namespace pes::platform
