// Constructor integration K5w (docs/ml-constructor-plan-2026-11-20.md section 17): assembles a Master League World from the constructor
// stages K1-K5b and, for what they do not build yet, from a base World loaded from a dump. The result is a hybrid World: every
// compare_worlds field carries its provenance, and nothing constructed is ever replaced by a dump value.
//
// Order (the game's initialization order): the pesdb load (players and teams from the files, the entry table, the load-time regulation table,
// the venue tables), then the setup steps the stages port (team records and club ranking, squads and loans, formations, the setup's
// regulation table and the national ranking), then the dump-sourced groups K6-K8 have not replaced (the season build's fixtures and
// calendar, drawn player state the stages leave as stand-ins, finance beyond the budgets).
//
// Phases are kept apart: the 214-record load-time regulation table is returned in ConstructedWorld::load_regulations and never written to
// World::regs / reg_words, which hold the setup's 199-record table (K5b) as it stands at the first BuildSeason entry. BuildSeason (K6, not
// ported) changes it further, so against a creation-boundary dump these fields differ by exactly K6's changes (probe 57 separates them).
#pragma once
#include "ml/general_settings.h"
#include "ml/creation_job.h"
#include "ml/national_squads.h"
#include "ml/season_creation.h"
#include "scout/club_pass.h"
#include "scout/search_layers.h"
#include <optional>
#include "competition/league_order.h"
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "ml/career_contracts.h"
#include "ml/career_formations.h"
#include "ml/career_squads.h"
#include "ml/ml_day.h"
#include "ml/regulation_table.h"
#include "ml/world_diff.h"
#include "vfs/vfs.h"

namespace pes::platform {

enum class Source {
  Files,    // constructed from the game files and the exe by a ported rule
  Derived,  // computed from constructed state (the user flag from the club argument, the budgets from constructed players)
  StandIn,  // set by a constructor stage as a declared placeholder (the stage's `provisional` set); kept, never replaced by the dump
  Dump,     // taken from the base World, pending a later stage
};
const char* source_name(Source s);

struct ConstructedWorld {
  pes::ml::World world;
  std::map<std::string, Source> provenance;  // every compare_worlds field name -> its source
  std::map<std::string, std::string> pending;  // dump-sourced field -> the stage that replaces it ("K5b", "K6", ...)
  std::vector<pes::ml::Regulation> load_regulations;  // the load-time table (214 records on vanilla), not part of the World
  std::vector<pes::ml::Regulation> setup_regulations;  // K5b: the table at the first BuildSeason entry (199 on vanilla); World::regs etc.
  pes::ml::SquadReport squads;               // K3/K7: the loan returns
  pes::ml::FormationReport formations;       // K4
  // the setup's generator after FUN_1412E2F50 (the contract remap, the growth words, the training draws)
  pes::competition::Xorshift128 rng_growth;
  std::vector<pes::ml::World::TrainingEntry> training_growth;  // the user training table at the same point (before the loan returns)
  // the generator after the constructor's last draw: with the coach given, after the creation BuildSeason (S1); without it, after
  // MLSetup_TransferSteps_Run's scouting pass
  pes::competition::Xorshift128 rng;
  pes::ml::NationalSquads national;           // K4: the national squad pick (squad numbers are kept here, not in the World)
  pes::ml::CreationJob creation_job;          // the job after MLSetup_Run (FUN_1412F2EA0): season figures and coach picks (not in the World)
  bool s0 = false;                            // rng_s0 is BuildSeason's S0 (every setup draw reproduced: needs the coach)
  pes::competition::Xorshift128 rng_s0;       // the generator at BuildSeason entry (after the creation job when the coach is given)
  pes::ml::CreationBuildReport build;         // K6: the creation BuildSeason, run when s0 holds
  // K9: the CPU agents' creation-day club pass (scout/club_pass.h) between the creation job and BuildSeason, run when s0 holds; the
  // World at BuildSeason entry (after it) is kept in world_s0
  pes::scout::ClubPassReport club_pass;
  std::optional<pes::ml::World> world_s0;
  std::vector<std::string> notes;            // declared fallbacks and anything not copied
  std::vector<std::string> issues;           // validation failures (empty = the World is consistent)
  bool ok() const { return issues.empty(); }
  // compare_worlds' provisional set: the stand-in fields (so a placeholder difference is not reported as unexplained)
  std::set<std::string> stand_ins() const;
};

// The career's creation settings beside the club and the seed word: values of the EditData settings block the creation menu fills
// (+0x1789400.., +0x17B54D4). No code the constructor ports writes them; every vanilla capture (probes 52, 57, 58, 60, 65b) has
// own_fake_slots 1 and the default budget level.
struct CareerSettings {
  // the career's coach (EditData +0x17B54D4's player id); 0 = not given: the creation job's coach pick is not run and `s0` stays false
  // (its draw count depends on the coach)
  uint32_t coach = 0;
  // the budget setting (byte +0x1789487; Finance_InitBudgets reads it); -1 = not given: taken from base (dump-sourced)
  int budget_level = -1;
  // byte +0x1789466 (every site in the exe only reads it, 12 sites: the team slots, the regulation skip, the extra-team list, the
  // calendar's events); 1 in every capture, its menu meaning not established
  bool own_fake_slots = true;
  // the start type (byte +0x17893F4, MenuModeStartType_ApplyChoice): 1 Club Team Lineup, 0 Master League Original Lineup (K9: the
  // user's squad from the region's special club, the division move-down, the loan drop, the user lineup, the 0x14/0x15/0x16 phases)
  bool club_team_lineup = true;
  // EditData +0x1789400, the user league regulation: the creation menu asks for it when the user club plays in no league (kinds 0x45,
  // 0x46, 0x49, 0x4B: probes 62h, 62i); -1 = derived from the club (ml::user_region), as for every other club
  int user_league = -1;
  // ML General Settings rows (screen 0x140B47580, commit 0x140B471E0; defaults from the mode-settings reset 0x1414D64D0, dword
  // 0x01020202 at +0x1789485: 2 / 2 / 2 / 1). COM transfer frequency (byte +0x1789485, 0 Low .. 4 High; World::agents.difficulty),
  // negotiation difficulty (byte +0x1789486, 0 Easy .. 4 Hard; World::renewal_setting), first-window transfers (byte +0x1789488,
  // 1 Enabled; World::contract_gate). Levels outside 0..4 are refused (a constructor issue).
  int transfer_frequency = 2;
  int negotiation = 2;
  bool first_window = true;
  // "Stops during transfer window" (dword +0x1789480, World::transfer_stops): menu choices 0, 31 (Never), 1 (Every day), 5 (Every 5
  // days); the reset's 0 is the default. Another value is refused (a constructor issue).
  uint32_t stops = 0;
  // the manager's nationality (word +0x1789464, the creation menu): his own national team may offer him the post; default: none chosen.
  // Last member: callers give coach, budget level and slots by position
  uint16_t nationality = pes::ml::kNoCountry;
  pes::ml::World::Preferences preferences;   // the rest of the two pages of settings
  void use(const pes::ml::GeneralSettings& s) {
    transfer_frequency = s.transfers, negotiation = s.negotiation, budget_level = s.budget, first_window = s.first_window, stops = s.stops, preferences = s.preferences;
  }
};

// The game's competitions as its files and its program give them (ml/regulation_table.h), before any mode has chosen among them.
std::vector<pes::ml::Regulation> load_regulations(const pes::vfs::Vfs& vfs, const std::string& exe);

// The game before a career: its clubs and players as the files give them, nobody's club, every line-up in the order of its squad. For the pages a career is
// begun with; no day of it can be played.
pes::ml::World world_before_career(const pes::vfs::Vfs& vfs, const std::string& exe);
// The same for matches outside a career, which also offer teams no career holds: the classic ones and some of the Asian champions' cup.
pes::ml::World world_of_matches(const pes::vfs::Vfs& vfs, const std::string& exe);

// club: Team.bin id of the user club. seed: the clock seed word the generator starts from at MLSetup_Run (ml::creation_generator; the
// first draw is the Original Lineup 0x16 pick, else the contract remap). base: the World
// the dump-sourced groups come from (the creation boundary of the same club and settings); with every setting given nothing is taken from
// it (creation_constructed_test builds over an empty World).
ConstructedWorld construct_world(const pes::vfs::Vfs& vfs, const std::string& exe, uint32_t club, uint64_t seed, const pes::ml::World& base,
                                 const CareerSettings& settings = {});

// Structural checks on a World: handles index their teams, rosters and slots point at existing players, matches at existing teams.
std::vector<std::string> validate_world(const pes::ml::World& w);

// Per field: source, and its comparison with a reference (compare_worlds); then the summary: fields by source, the share genuinely
// reconstructed (Files + Derived) and, separately, the share equal to the reference.
std::string provenance_report(const ConstructedWorld& c, const pes::ml::WorldDiff& d);

}  // namespace pes::platform
