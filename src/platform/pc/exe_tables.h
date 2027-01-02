// Tables read straight from the installed PES2021.exe on disk (host side only; exe addresses live here).
#pragma once
#include "audio/music.h"
#include "ml/entry_table.h"
#include "ml/regulation_table.h"
#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "competition/derby.h"
#include "ml/ml_day.h"
#include "ml/user_training.h"
#include "scout/scout_step.h"
#include "team/dev_sample.h"
#include "team/regen.h"
#include "team/rating.h"
#include "team/weekly_roll.h"

namespace pes::vfs { class Vfs; }

namespace pes::platform {

// DrawPots slot table for n entrants (n*4 bytes of i32); empty if n has no table or the read fails.
std::vector<int32_t> read_slot_table(const std::string& exe, unsigned n);

// Names of the 4,389 body clips by clip number (pointer table 0x14351E590); empty when one cannot be read. For anim::load_animation_data.
std::vector<std::string> read_clip_names(const std::string& exe);

// Rival pair table: 0x50 pairs of i32; empty on failure.
std::vector<pes::competition::RivalPair> read_rival_pairs(const std::string& exe);

// The career setup's player-collection tables (Competition_MLSetup_BuildTeams 0x14126C640 and its helpers).
struct CreationTables {
  std::vector<int> extra_keys;    // 0x1428BFAB0, 11 entry-table keys whose teams 0x1412659C0 lists (setup +0x7C == 0x12 branch)
  std::vector<int> newface_lists; // 0x1428BFB20, the 4 special-assignment lists 0x141265080 adds (0-based: file kind - 1)
  std::vector<int> team_keys;     // 0x1428BFAE0, the 16 keys of the setup +0x7C == 0x13 branch (every captured career): 11 club keys, nation keys 0-4
  std::vector<std::pair<uint32_t, uint32_t>> variant_rank;  // 0x1428BFB30, 7 {team variant, rank} pairs (0x1412659C0's dedupe, lower first)
  bool complete() const { return extra_keys.size() == 11 && newface_lists.size() == 4 && team_keys.size() == 16 && variant_rank.size() == 7; }
};
CreationTables read_creation_tables(const std::string& exe);

// The club slots (team +0x41C & 0x7F, ml::Team::kind) whose lineups the setup rebuilds when the user's league plays an August-May season
// (FUN_1413338C0, end of Competition_MLSetup_BuildRankings): kind - base < limit and bit (kind - base) of mask. Read from the code itself:
// `add eax, imm8` at 0x14133396E (base = -imm8), `cmp eax, imm8` at 0x141333971 (limit = imm8 + 1), `mov r12, imm64` at 0x14133392C.
// Empty when the instruction bytes are not the expected ones.
std::vector<int> read_lineup_rebuild_kinds(const std::string& exe);

// The entry-table builder's tables (Pesdb_BuildEntryTable 0x1414F6E20): category -> key (0x14297D090, 10 ints) and the aggregate keys
// 76-80 with their source keys (0x14297D0B8 2, 0x14297D0C0 2, 0x14297D0C8 5, 0x14297D0E0 0x57, 0x14297D240 3; the counts and destination
// keys are immediates of the builder's loops). category_key all zero and no aggregates on failure.
pes::ml::EntryRules read_entry_rules(const std::string& exe);
// The regulation loader's tables (0x14297D290, 0x14297D270, 0x14297D268, 0x142979AC0), and owner_word from the mounted BallCondition.bin and
// Ball.bin (ml::regulation_ball). Empty on a read failure.
pes::ml::RegulationRules read_regulation_rules(const std::string& exe, const pes::vfs::Vfs& vfs);

// Team rating tables (player value weights etc.); complete() is false on failure.
// Team.bin id -> the four option codes the load gives his coach's tactics (0x1414F89B0 builds its 459 rows of two dwords with stores of constants, so
// they are read from its instructions). Empty for an exe with other code there.
std::map<uint32_t, std::array<uint8_t, 4>> read_tactic_options(const std::string& exe);

pes::team::RatingTables read_rating_tables(const std::string& exe);

// Young-player weekly roll percent table (22 rows of {age byte, XI byte, pad, float} at 0x1428C3A80); empty on failure.
std::vector<pes::team::YoungRollRow> read_young_roll_table(const std::string& exe);

// PlayerEvent_Roll type rows (22 x 0x24 at 0x1427F5D00) and age-curve rows (13 x 0x6C at 0x142981FA0); complete() is false on failure.
pes::ml::PlayerEventTables read_player_event_tables(const std::string& exe);

// Development tables for the daily sample and record; complete() is false on failure.
pes::team::DevTables read_dev_tables(const std::string& exe);
// The user training tables (ml/user_training.h): 0x142982B50, 0x1429859D0, 0x142979080, 0x142598578. Incomplete when a read fails.
pes::team::TrainingTables read_training_tables(const std::string& exe);

// Season development tables: 25 ability ids (0x1429829F0) and their coefficient rows (25 x 0x6C at 0x142981510); incomplete on failure.
pes::team::SeasonDevTables read_season_dev_tables(const std::string& exe);

// Regen reset tables: the 11 age adjustments (0x142982828), the 8 class rows of weights (0x142982860, 12 ints each) and the 13 growth
// curve rows (0x142981FA0); incomplete on failure.
pes::team::RegenTables read_regen_tables(const std::string& exe);

// Condition-boost phase table (23 rows of 0x24 bytes at 0x142984F60: class byte at +1, five trait ids at +0x10).
pes::team::BoostPhaseTable read_boost_phase_table(const std::string& exe);

// Competition_KickoffConfig_Table (165 rows at 0x1434FDF00, built by the static initialiser at 0x1401E7130..0x1401F987D,
// replayed here) and the alias table at 0x14297D800; empty when the initialiser has a form the replayer does not know.
pes::competition::KickoffTable read_kickoff_table(const std::string& exe);

// The tips of the loading page: the texts of a headline and of what it says, in the program's order. Empty when they cannot be read.
std::vector<std::pair<uint32_t, uint32_t>> read_game_tips(const std::string& exe);

// The names the program has for its menus' sounds, by the number a page asks with, and for its kinds of music (0x1427B6660, 0x1434FB0C0). Empty when they
// cannot be read.
struct SoundTables { std::vector<std::string> cues; std::vector<pes::audio::MusicKind> music; };
SoundTables read_sound_tables(const std::string& exe);

pes::ml::WeatherTables read_weather_tables(const std::string& exe);   // without the grounds

std::map<int, int> read_card_rules(const pes::vfs::Vfs& vfs);   // CompetitionTables::card_rules
// Derby.bin records (needed for CompetitionTables::derbies). With a folder: the files of the installed game alone, without mods.
std::vector<pes::pesdb::Derby> read_derbies(const pes::vfs::Vfs& vfs);
std::vector<pes::pesdb::Derby> read_derbies(const std::string& data_dir);

// The seats of each ground from Stadium.bin (needed for CompetitionTables::grounds: gate receipts).
std::map<int, uint32_t> read_grounds(const pes::vfs::Vfs& vfs);
std::map<int, uint32_t> read_grounds(const std::string& data_dir);

// The scout step's filter rows (0x1427EA780, 25 rows of 4 words: key, league area, two regions) into t.filter_rows; false on a failed read.
bool read_scout_filter_rows(const std::string& exe, pes::scout::ScoutTables& t);

// True when exe is the pinned PES2021.exe (FINDINGS section 1: 458,739,200 bytes), checked by size and a 64-bit FNV-1a hash of the
// whole file. Every address in this file belongs to that build.
// shortcut: tables are read at the pinned build's addresses; other builds (Football Life's patched exe) need signature lookup (docs/ml-constructor-plan-2026-11-20.md section 12).
bool exe_is_pinned(const std::string& exe);

// Everything the Master League day driver reads from the exe (rating, development, roll, boost, rival pairs). Returns empty tables
// (complete() false) for any exe other than the pinned one.
pes::ml::MlTables read_ml_tables(const std::string& exe);

}  // namespace pes::platform
