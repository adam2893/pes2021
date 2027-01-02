#include "pc/construct_world.h"

#include <algorithm>
#include <cstdio>
#include <utility>

#include "formats/pesdb/pesdb.h"
#include "scout/club_plan.h"
#include "scout/scout_day.h"
#include "scout/squad_mix.h"
#include "ml/calendar_fill.h"
#include "ml/user_entries.h"
#include "ml/start_type.h"
#include "team/rating.h"
#include "ml/career_formations.h"
#include "ml/career_squads.h"
#include "ml/career_teams.h"
#include "ml/career_budgets.h"
#include "ml/career_contracts.h"
#include "ml/career_population.h"
#include "ml/career_growth.h"
#include "ml/career_view.h"
#include "ml/user_training.h"
#include "ml/dev_pass.h"
#include "ml/finance.h"
#include "ml/messages.h"
#include "ml/rating_course.h"
#include "ml/regulation_setup.h"
#include "ml/season_creation.h"
#include "ml/squad_meter.h"
#include "ml/venue_table.h"
#include "pc/career_budgets.h"
#include "ml/squad.h"
#include "ml/creation_entrants.h"
#include "pc/career_files.h"
#include "pc/exe_tables.h"

namespace pes::platform {

namespace view = pes::ml::view;

const char* source_name(Source s) {
  switch (s) {
    case Source::Files: return "files";
    case Source::Derived: return "derived";
    case Source::StandIn: return "stand-in";
    case Source::Dump: return "dump";
  }
  return "?";
}

std::set<std::string> ConstructedWorld::stand_ins() const {
  std::set<std::string> s;
  for (const auto& [f, src] : provenance)
    if (src == Source::StandIn) s.insert(f);
  return s;
}

namespace {

// The stage that replaces each dump-sourced field (plan section 17). A field not listed here and not constructed is reported as "unowned".
const std::map<std::string, std::string>& replaced_by() {
  static const std::map<std::string, std::string> m = {
      // The calendar's event slots: filled by 0x1412E8480 (from Competition_MLSetup_BuildRankings, then daily) with each date's events from
      // 0x141575A90, read 2026-11-22; the per-date rule is calendar construction (K8).
            {"calendar.day_matches", "K6"},
      {"match.reg", "K6"}, {"match.round", "K6"}, {"match.date", "K6"}, {"match.home", "K6"}, {"match.away", "K6"}, {"match.rules", "K6"},
      {"match.result", "K6"}, {"match.hour", "K6"}, {"match.minute", "K6"}, {"match.night", "K6"}, {"match.venue", "K6"}, {"match.lineup", "K6"},
      {"ranking.nation", "K4 national squads"},
  };
  return m;
}

}  // namespace

namespace {

// 1. pesdb load: the club ranking, the team and player files, the entry table (inside career_team_files), the load-time regulation
//    table and the venue tables
struct Load {
  std::map<uint32_t, pes::ml::CareerClub> clubs;
  CareerTeamFiles teams;
  decltype(stadium_list(std::declval<const pes::vfs::Vfs&>())) stadiums;
  std::vector<pes::ml::Regulation> regulations;
  pes::ml::UserRegion region;
  std::vector<pes::ml::PlayerFile> players;
  std::map<uint32_t, std::vector<uint32_t>> rosters() const {
    std::map<uint32_t, std::vector<uint32_t>> out;
    for (const auto& [id, club] : clubs) out[id] = club.roster;
    return out;
  }
};
}  // namespace

std::vector<pes::ml::Regulation> load_regulations(const pes::vfs::Vfs& vfs, const std::string& exe) {
  const auto rd = [&](const char* n) { return vfs.read(std::string("common/etc/pesdb/") + n); };
  const auto rb = rd("CompetitionRegulation.bin"), cb = rd("Competition.bin"), kb = rd("CompetitionKind.bin"), eb = rd("CompetitionEntry.bin");
  return pes::ml::build_regulation_table(pesdb::parse_regulations(rb.data(), rb.size()), pesdb::parse_competitions(cb.data(), cb.size()),
                                         pesdb::parse_kinds(kb.data(), kb.size()), pesdb::parse_entries(eb.data(), eb.size()),
                                         read_regulation_rules(exe, vfs));
}

namespace {
Load load_files(const pes::vfs::Vfs& vfs, const std::string& exe, uint32_t club, const CareerSettings& settings, pes::ml::World& w, bool for_matches = false) {
  auto clubs = career_clubs(vfs, exe, club);
  auto tf = career_team_files(vfs, exe, clubs, club, for_matches);
  w.entry_keys = tf.key_teams;
  auto stadiums = stadium_list(vfs);
  auto rd = [&](const char* n) { return vfs.read(std::string("common/etc/pesdb/") + n); };
  auto regulations = load_regulations(vfs, exe);
  const auto sb = rd("Stadium.bin"), wb = rd("StadiumWeight.bin");
  w.venue = pes::ml::build_venue_table(pesdb::unwrap(sb.data(), sb.size()), pesdb::unwrap(wb.data(), wb.size()), stadiums);
  // The user club's league regulation and region (ml::user_region, on the load-time table the user club is set against), then the
  // career's players with the region-dependent states.
  const auto ur = pes::ml::user_region(regulations, club, settings.user_league);
  CareerUser user;
  user.league_region = ur.league_region;
  user.newface_region = ur.newface_region;
  user.own_fake_slots = settings.own_fake_slots;
  auto files = career_player_files(vfs, exe, clubs, tf, user);
  return {std::move(clubs), std::move(tf), std::move(stadiums), std::move(regulations), ur, std::move(files)};
}

}  // namespace

namespace {
// What the files say of a team besides its squad: the coach's tactics, the captain, who takes the set pieces and the numbers; and a national team's squad,
// which a career names itself; and the squads of `matches_only`.
void file_teams(pes::ml::World& w, const pes::vfs::Vfs& vfs, const std::string& exe, const std::vector<uint32_t>& matches_only) {
  const auto tactics = career_tactics(vfs, exe);
  const auto squads = career_assignments(vfs);
  // A squad may name a second record of a player whom the population holds by another (ml/career_population.h "held": 299 rows, all with the same abilities).
  const auto himself = [](uint32_t id) { return id & 0x8FFBFFFFu; };
  std::map<uint32_t, uint32_t> record, held;
  for (size_t i = 0; i < w.players.size(); ++i) {
    record.emplace(w.players[i].id30, uint32_t(i));
    held.emplace(himself(w.players[i].id30), uint32_t(i));
  }
  for (pes::ml::Team& t : w.teams) {
    const uint32_t id = view::team_id(t.handle);
    if (const auto p = tactics.find(id); p != tactics.end()) t.tactics.blocks = p->second;
    const auto found = squads.find(id);
    if (found == squads.end()) continue;
    const FileSquad& file = found->second;
    const bool only_here = std::count(matches_only.begin(), matches_only.end(), id) != 0, by_file = t.national || only_here;
    if (by_file) t.roster.clear();
    std::vector<uint8_t> place(file.roster.size(), pes::ml::squad_detail::kEmpty);   // of a row of the file in the squad
    for (size_t k = 0; k < file.roster.size(); ++k) {
      auto r = record.find(file.roster[k]);
      if (r == record.end()) r = held.find(himself(file.roster[k]));
      if (r == record.end() || r == held.end()) continue;
      if (by_file) t.roster.push_back(r->second);
      pes::ml::Player& p = w.players[r->second];
      const bool his_club = only_here && p.team0 != pes::competition::kInvalidTeamHandle;   // his number is the one he has there
      if (only_here && !his_club) p.team0 = p.club164 = t.handle;
      const auto at = std::find(t.roster.begin(), t.roster.end(), r->second);
      if (at == t.roster.end()) continue;
      place[k] = uint8_t(at - t.roster.begin());
      if (!his_club) (t.national ? p.nation_shirt : p.shirt) = file.shirts[k];
    }
    const auto placed = [&](uint8_t row) { return row < place.size() ? place[row] : pes::ml::squad_detail::kEmpty; };
    t.captain = placed(file.captain);
    std::transform(file.takers.begin(), file.takers.end(), t.tactics.takers.begin(), placed);
  }
}
}  // namespace

namespace {
pes::ml::World world_of_files(const pes::vfs::Vfs& vfs, const std::string& exe, bool for_matches) {
  pes::ml::World w;
  const CareerSettings settings;
  Load load = load_files(vfs, exe, 0, settings, w, for_matches);
  const auto rosters = load.rosters();
  const auto bt = pes::ml::build_teams(load.teams.clubs, load.teams.others, load.teams.league_keys, 0, settings.own_fake_slots, load.stadiums ? &*load.stadiums : nullptr);
  w.teams = bt.teams;
  w.coaches = bt.coaches;
  w.club_ranking = bt.club_ranking;
  const auto bp = pes::ml::build_players(load.players, load.clubs);
  w.players = bp.players;
  w.dev = bp.dev;
  pes::ml::build_creation_squads(w.players, load.players, w.teams, rosters, 0);
  for (pes::ml::Team& t : w.teams) for (size_t k = 0; k < t.slots.size(); ++k) t.slots[k] = uint8_t(k);   // the load's line-up: every slot its own number
  std::map<uint32_t, uint32_t> handle;
  for (const auto& t : w.teams) handle.emplace(view::team_id(t.handle), t.handle);
  pes::ml::set_regulation_state(w, pes::ml::build_creation_regulations(load.regulations, read_kickoff_table(exe), load.teams.key_teams, handle, read_regulation_rules(exe, vfs)));
  file_teams(w, vfs, exe, load.teams.matches_only);
  return w;
}
}  // namespace

pes::ml::World world_before_career(const pes::vfs::Vfs& vfs, const std::string& exe) { return world_of_files(vfs, exe, false); }
pes::ml::World world_of_matches(const pes::vfs::Vfs& vfs, const std::string& exe) { return world_of_files(vfs, exe, true); }

ConstructedWorld construct_world(const pes::vfs::Vfs& vfs, const std::string& exe, uint32_t club, uint64_t seed, const pes::ml::World& base,
                                 const CareerSettings& settings) {
  const uint32_t coach = settings.coach;
  const int budget_level = settings.budget_level;
  ConstructedWorld c;
  pes::ml::World& w = c.world;

  Load load = load_files(vfs, exe, club, settings, w);
  auto& [clubs, tf, stadiums, load_regulations, ur, files] = load;
  c.load_regulations = std::move(load_regulations);
  const bool original_lineup = !settings.club_team_lineup;
  w.club_team_lineup = settings.club_team_lineup;
  c.notes.push_back("user league regulation " + std::to_string(ur.user_league) + ", league region " + std::to_string(ur.league_region) +
                    ", newface list " + std::to_string(ur.newface_region));

  // 2. setup steps ported in K2-K4: team records and club ranking, players, squads and loans, formations
  // EditData +0x1789466 (own fake slots), a creation setting (CareerSettings); the team slots and the calendar fill read it
  const bool own_fake_slots = settings.own_fake_slots;
  // Competition_RegulationTable_RebuildFromList's start-type step (ml::rebuild_user_squad): the state-10 records (the region's special
  // club) become the user's squad (Original Lineup) or free agents (Club Team Lineup), before the player records are built (SetFame and
  // the wage read the state and the club then).
  std::map<uint32_t, std::vector<uint32_t>> rosters = load.rosters();
  if (pes::ml::rebuild_user_squad(files, rosters, club, original_lineup) == 0 && original_lineup)
    c.issues.push_back("Original Lineup: no state-10 record (the region's special club is empty): the user squad is empty");
  // MLSetup_CapState3Players (0x14126B340): more than 40 state-3 records -> those past the 40th of its exchange sort become free agents
  if (const size_t moved = pes::ml::cap_state3_players(files))
    c.notes.push_back(std::to_string(moved) + " state-3 players freed by MLSetup_CapState3Players (more than 40)");
  // the club ranking over the squads as RebuildFromList leaves them (rank_career_clubs: the Original Lineup user club ranks by its new
  // squad), then the team records with it
  rank_career_clubs(clubs, vfs, exe, rosters, club);
  for (pes::ml::TeamFile& f : tf.clubs)
    if (const auto it = clubs.find(f.id); it != clubs.end()) { f.rank = it->second.rank; f.rank_byte = it->second.rank_byte; f.strength = it->second.strength; }
  const auto bt = pes::ml::build_teams(tf.clubs, tf.others, tf.league_keys, club, own_fake_slots, stadiums ? &*stadiums : nullptr);
  w.teams = bt.teams;
  w.club_ranking = bt.club_ranking;
  w.club_rank_points = bt.club_rank_points;
  w.club_rank_byte = bt.club_rank_byte;
  w.coaches = bt.coaches;
  w.last_results.emplace();  // no season of any competition is finished yet
  const auto bp = pes::ml::build_players(files, clubs);
  w.players = bp.players;
  w.dev = bp.dev;
  for (pes::ml::Team& t : w.teams) { t.user = view::team_id(t.handle) == club; if (t.user && w.manager_club == 0xFFFFFFFFu) w.manager_club = t.handle; }
  // FUN_141269EF0's Original Lineup branch on the user club's record (ml::reset_user_team_record), then MLSetup_LoadLoans: in Original
  // Lineup every loan the user club owns is dropped
  if (original_lineup)
    for (pes::ml::Team& t : w.teams) if (t.user) pes::ml::reset_user_team_record(t);
  pes::ml::build_creation_squads(w.players, files, w.teams, rosters, original_lineup ? club : 0);  // the loan loader

  // 3. K5b: the regulation table the setup leaves for the first season build (the contract remap reads it).
  {
    std::map<uint32_t, uint32_t> handle;
    for (const auto& t : w.teams) handle.emplace(view::team_id(t.handle), t.handle);
    c.setup_regulations = pes::ml::build_creation_regulations(c.load_regulations, read_kickoff_table(exe), tf.key_teams, handle,
                                                              read_regulation_rules(exe, vfs));
    // the end of RebuildFromList: Competition_MLSetup_SwapUserClubDivision (ml::swap_user_division; EditData +0x1789468 is 0x3FFFF in
    // Club Team Lineup), keyed by the team rating of the file squads at that point (Team_GetRatingValue type 6)
    {
      std::map<uint32_t, uint8_t> rating_of;
      for (const auto& f : files) rating_of[f.id] = uint8_t(f.rating);
      auto key = [&](uint32_t h) {
        std::vector<uint8_t> v;
        if (const auto r = rosters.find(view::team_id(h)); r != rosters.end())
          for (uint32_t pid : r->second) if (const auto x = rating_of.find(pid); x != rating_of.end()) v.push_back(x->second);
        return uint8_t(pes::team::team_rating(v));
      };
      uint32_t uh = pes::competition::kInvalidTeamHandle;
      for (const auto& t : w.teams) if (t.user) uh = t.handle;
      const auto sw = pes::ml::swap_user_division(c.setup_regulations, w.teams, uh, ur.user_league, original_lineup, key);
      if (sw.unported) c.issues.push_back("user club of kind 0x45/0x46/0x49/0x4B: SwapUserClubDivision's branch for it is not ported");
      if (sw.swapped != pes::competition::kInvalidTeamHandle)
        c.notes.push_back("Original Lineup: the user club moves down, club " + std::to_string(view::team_id(sw.swapped)) + " up (SwapUserClubDivision)");
    }
    pes::ml::set_regulation_state(w, c.setup_regulations);
    c.notes.push_back("regulation fields are the setup's state at the first BuildSeason entry (" + std::to_string(c.setup_regulations.size()) +
                      " records); BuildSeason (K6) then fills and changes lists, w300, w304 and the counts, so a creation-boundary reference "
                      "differs from them by K6's changes");
  }

  // 3b. K4: Competition_MLSetup_BuildRankings' first step, MLSetup_PickNationalSquads (ml/national_squads.h), on the players as loaded
  //     (before the calendar, SetFame, the phase pass and the remap), then Competition_Ranking_Build's national loop over the picked squads.
  const auto rating = read_rating_tables(exe);
  const auto tactics = career_tactics(vfs, exe);
  if (!tactics.empty() && read_tactic_options(exe).empty()) c.issues.push_back("the options of the coaches' tactics were not found in the executable");
  auto assign = career_assignments(vfs);
  {
    std::map<std::pair<uint32_t, uint32_t>, uint16_t> shirts;
    for (const auto& [team, squad] : assign)
      for (size_t k = 0; k < squad.roster.size(); ++k) shirts.emplace(std::pair{team, squad.roster[k]}, squad.shirts[k]);
    pes::ml::creation_shirts(w, shirts);
  }
  if (rating.complete()) {
    std::map<uint32_t, uint32_t> record;
    for (size_t i = 0; i < w.players.size(); ++i) record.emplace(w.players[i].id30, uint32_t(i));
    for (auto& [team, squad] : assign) {
      std::vector<uint32_t> rows;
      for (uint32_t id : squad.roster) { const auto r = record.find(id); rows.push_back(r != record.end() ? r->second : uint32_t(w.players.size())); }
      squad.takers[2] = pes::ml::load_third_taker(w, rows, squad.takers, rating);
    }
    // the load's captain (formation +0x251, Pesdb_LoadTeams): the flagged row's position in the team's PlayerAssignment rows in squad order,
    // counting every row (also rows whose player has no record in the career; probe 57: 102 of 102 captains with it, 86 when those are skipped)
    std::map<uint32_t, uint8_t> load_captains;
    for (pes::ml::Team& t : w.teams) {
      if (!t.national) continue;
      if (const auto p = tactics.find(view::team_id(t.handle)); p != tactics.end()) t.tactics.blocks = p->second;
      else c.issues.push_back("national team " + std::to_string(view::team_id(t.handle)) + " has no formation positions");
      if (const auto a = assign.find(view::team_id(t.handle)); a != assign.end()) load_captains[t.handle] = a->second.captain;
    }
    c.national = pes::ml::pick_national_squads(w, rating, load_captains);
    w.nation_ranking = pes::ml::build_nation_ranking(pes::ml::national_strengths(w, rating));
  } else {
    c.issues.push_back("rating tables incomplete: national squads not picked");
  }

  // 4. Competition_MLSetup_BuildRankings: the creation date and the calendar's events (K8; the user league's calendar type decides the
  //    August or January start), then (K7) the contract remap and loan-end normalisation, then the loan returns (the first pass of
  //    MLSetup_TransferSteps_Run).
  const auto tables = read_ml_tables(exe);
  uint32_t user_handle = pes::competition::kInvalidTeamHandle;
  for (const auto& t : w.teams) if (t.user) user_handle = t.handle;
  const auto august = pes::ml::august_start(pes::ml::user_calendar_type(w, tables.competitions, user_handle));
  if (august)
    pes::ml::fill_creation_calendar(w, tables.competitions, *august, pes::ml::user_calendar_class(w, tables.competitions, user_handle), own_fake_slots);
  else
    c.issues.push_back("the user league's calendar type has no established season start: calendar not built");
  const pes::ml::ContractSetup cs = pes::ml::creation_contract_setup(w, tables.competitions, user_handle, &c.issues);
  w.duty_from = cs.season_start;  // Competition_MLSetup_BuildRankings (0x1412697A0): +0x1789474 = +0x178946C
  w.august_start = august.value_or(false);  // +0x1795D25
  w.season_start = cs.season_start;         // +0x178946C (BuildRankings); ML_DayDriver clears the August-start flag on reaching it
  w.scene_active = false;                   // +0x178947C
  // Competition_MLSetup_BuildRankings' development-phase pass (after SetFame, before the remap), on the squads after the loan loader
  // with the team load's captains (both start types; the Original Lineup branches in ml::creation_dev_pass).
  std::map<uint32_t, uint32_t> file_captains;
  for (const auto& [id, cc] : clubs) if (cc.captain) file_captains[id] = cc.captain;
  for (pes::ml::Team& t : w.teams) if (pes::ml::is_club_team(t)) t.captain = pes::ml::load_captain(t, w.players, file_captains);
  // Original Lineup: the user club's load captain byte is the file squad's (Pesdb_LoadTeams, before RebuildFromList replaces the squad;
  // the strip and the refill leave +0x251 as it is), so it indexes the new squad (probe 62: index 10, the dump's captain)
  uint8_t file_captain_byte = pes::ml::squad_detail::kEmpty;
  if (const auto cl = clubs.find(club); cl != clubs.end() && cl->second.captain)
    for (size_t k = 0; k < cl->second.roster.size() && k < pes::ml::squad_detail::kEmpty; ++k)
      if (cl->second.roster[k] == cl->second.captain) { file_captain_byte = uint8_t(k); break; }
  const uint8_t user_captain_byte = original_lineup ? file_captain_byte : pes::ml::squad_detail::kEmpty;
  // The club's own coach, whom the manager replaces, keeps the line-up of the load: the file's positions, every slot its own number, the file's captain
  // (the free record of every captured career that has not changed the club).
  for (size_t i = 0; i < w.teams.size(); ++i)
    if (w.teams[i].user) {
      pes::ml::Coach& own = w.coaches[i];
      if (const auto p = tactics.find(club); p != tactics.end()) own.tactics.blocks = p->second;
      if (const auto a = assign.find(club); a != assign.end()) own.tactics.takers = a->second.takers;
      for (size_t k = 0; k < own.slots.size(); ++k) own.slots[k] = uint8_t(k);
      own.captain = file_captain_byte;
    }
  // Original Lineup: MLSetup_Run's Team_AutoSelectLineup on the user team ran before BuildRankings, so the pass sees its captain and map
  if (original_lineup)
    for (pes::ml::Team& t : w.teams)
      if (t.user) {
        t.captain = user_captain_byte;
        // the load's formation positions and map (without positions the lineup rebuild has no slot to fill)
        if (const auto p = tactics.find(view::team_id(t.handle)); p != tactics.end()) t.tactics.blocks = p->second;
        else { c.issues.push_back("no formation positions for the user club: Original Lineup lineup not built"); break; }
        for (size_t k = 0; k < t.slots.size(); ++k) t.slots[k] = uint8_t(k);
        pes::ml::rebuild_team_lineup(w, t, rating, 0x17);
      }
  const auto dev_tables = read_dev_tables(exe);
  // the generator from the clock seed word (nothing draws before the phase pass; in Original Lineup the pass's 0x16 pick draws first)
  auto rng = pes::ml::creation_generator(uint32_t(seed));
  if (dev_tables.complete()) pes::ml::creation_dev_pass(w, tables.development, dev_tables, rating, original_lineup, &rng);
  else c.issues.push_back("development tables incomplete: phase pass not run");
  // FUN_141321E30, the next step: every record's morale from its phase, team slot 0 and +0x14A bit 0 (ml::creation_morale)
  if (dev_tables.complete()) pes::ml::creation_morale(w);
  std::vector<uint32_t> record_168;  // record +0x168 per player, for the tracker setup pass below
  pes::ml::remap_contracts(w, files, tables.competitions, cs, rng, &record_168);
  for (size_t i = 0; i < w.players.size(); ++i) w.players[i].joined = record_168[i];
  // the remap's second loop: the user club's squad meter, on the squads as the remap sees them (before the returns)
  std::vector<bool> icon_phase(w.dev.size());  // the phase the pass left: 0x12 is the club-icon phase the meter reads
  for (size_t i = 0; i < w.dev.size(); ++i) icon_phase[i] = w.dev[i].phase == 0x12;
  const auto up = tactics.find(club);
  if (up != tactics.end()) w.squad_meter = pes::ml::creation_squad_meter(w, tables, icon_phase, up->second[0].positions());
  else c.issues.push_back("no formation positions for the user club: squad meter not built");
  pes::ml::normalize_loan_ends(w, cs);
  // FUN_1412E2F50 (the next step of Competition_MLSetup_BuildRankings): the growth word of every record, one draw each
  if (tables.development.growth.loaded && tables.development.regen.complete()) pes::ml::creation_growth(w, tables.development, rng);
  else c.issues.push_back("growth tables incomplete: growth words not built");
  std::string training_issue;
  if (const size_t ev = pes::ml::creation_training(w, tables.development.season_dev, tables.development.training, rng, &training_issue))
    c.notes.push_back(std::to_string(ev) + " training-table evictions (more than 82 players; the eviction is read, not checked by a capture)");
  c.rng_growth = rng;
  c.training_growth = w.training;
  std::vector<uint32_t> user_before;
  if (const pes::ml::Team* u = w.user_team()) user_before = u->roster;
  c.squads = pes::ml::return_expired_loans(w, rosters, cs.season_start);
  {  // each move's FUN_140F17A60: the moved player's phase after the move
    std::map<uint32_t, uint32_t> index;
    for (uint32_t i = 0; i < w.players.size(); ++i) index.emplace(w.players[i].id30, i);
    for (const auto& [pid, owner] : c.squads.returns)
      if (const auto x = index.find(pid); x != index.end()) pes::ml::phase_after_move(w.dev[x->second]);
  }
  // the user club's join and leave handlers for the moves of the returns (MLTransfer_Player_Move posts them, FUN_140F16FA0); delivered
  // after the moves, so a joiner's phase is the one after his move
  for (size_t i = 0; i < w.dev.size(); ++i) icon_phase[i] = w.dev[i].phase == 0x12;
  if (up != tactics.end()) pes::ml::update_meter_after_returns(w, tables, icon_phase, user_before, up->second[0].positions());
  // The same handlers' training-table steps: MLUser_OnPlayerLeaves removes a leaver's entry (ml::training_remove), MLUser_OnPlayerJoins
  // runs MLUser_Player_InitTraining(ref, 0) for a joiner (probe 65b: 66 entries before the returns, 63 at BuildSeason entry)
  if (const pes::ml::Team* u = w.user_team()) {
    const std::vector<uint32_t> after = u->roster;
    auto holds = [](const std::vector<uint32_t>& r, uint32_t i) { return std::find(r.begin(), r.end(), i) != r.end(); };
    for (uint32_t i : user_before)
      if (!holds(after, i)) pes::ml::training_remove(w, i);
    for (uint32_t i : after)
      if (!holds(user_before, i)) pes::ml::training_init(w, i, tables.development.season_dev, tables.development.training, rng, &training_issue);
  }
  if (!training_issue.empty()) c.notes.push_back(training_issue);

  pes::ml::FormationInput fin;
  fin.tactics = tactics;
  for (const auto& [id, squad] : assign)
    if (!original_lineup || id != club) fin.file_takers[id] = squad.takers;  // the drawn squad starts without takers
  fin.file_rosters = rosters;
  fin.file_captains = file_captains;
  if (original_lineup) fin.captain_bytes[club] = user_captain_byte;
  fin.user_league_august_start = august.value_or(false);  // +0x1795D25; with no established start the issue above is already reported
  fin.user_rebuild_at_load = original_lineup;  // MLSetup_Run's user lineup (Original Lineup)
  fin.returns = c.squads.returns;
  const auto kinds = read_lineup_rebuild_kinds(exe);
  fin.rebuild_kinds.insert(kinds.begin(), kinds.end());
  fin.rating = rating;
  c.formations = pes::ml::build_creation_formations(w, fin);
  if (c.formations.roster_mismatch)
    c.issues.push_back(std::to_string(c.formations.roster_mismatch) + " club rosters differ from the formation replay's");

  // The record fields the CPU agents' search and offers read (Team.bin's team fields as the setup leaves them, Player.bin's stored wage
  // and value); the creation-day club pass below and the daily passes read them from the World.
  {
    auto fields = career_team_pass_fields(vfs, w, original_lineup);
    for (size_t i = 0; i < w.teams.size(); ++i) w.teams[i].search = fields[i];
    for (size_t i = 0; i < w.players.size() && i < files.size(); ++i) {
      w.players[i].stored_wage = files[i].stored_wage;
      w.players[i].stored_value = files[i].stored_value;
    }
  }
  // MLSetup_TransferSteps_Run's second pass, the user club tracker's setup pass (0x140F0A230): the squad's entry contracts and the loan
  // TeamContracts, registered at the station (A7 I2a-0, ml/user_entries.h). Placed after the record fields above (Player.bin's stored
  // wage and value, which Finance_Player_OfferValue reads and the game holds from the load); the formation replay before them does not
  // touch the station. Probe 98's station (ids 0..4, 8, 9) holds exactly the offer values this placement gives.
  pes::ml::create_setup_entries(w, tables, record_168, &c.issues);
  w.scout = pes::scout::scout_creation_block(cs.season_start);  // its third pass, 0x140F1DEB0
  // MLSetup_TransferSteps_Run's last pass, FUN_140F31E50 (its first three passes draw nothing): the club plans' listing bits
  // (FUN_140F32470), the squad mixes (FUN_140F31EF0), then the player search's layer lists, each shuffled (FUN_140F31E80); its four
  // batches draw nothing and write no EditData.
  if (tables.transfers.search.loaded && tables.transfers.renew.loaded) {
    pes::scout::mark_listed_players(w, tables);
    pes::scout::build_squad_mixes(w);
    w.agents.layers = pes::scout::build_search_layers(w, tables.transfers.search, rng);
    w.agents.layers_built = true;
  } else {
    c.issues.push_back("player-search tables incomplete: the scouting pass not run");
  }
  // The creation job after Competition_MLSetup_Run returns (FUN_1412F2EA0, game kind 9): Finance_InitClub's Below(21), then the coach
  // picks (ml/creation_job.h). The picks are kept beside the World; the season figures, rank and fan count go into the finance group (step 6).
  int rank_pos = -1;  // the user club's club-ranking entry +4: its rank, the table being in rank order
  for (size_t i = 0; i < w.club_ranking.size(); ++i) if (w.club_ranking[i] == user_handle) rank_pos = int(i) + 1;
  // +0x1798B80, the club's fan count: Competition_MLSetup_BuildRankings writes Club_FanCount (ml::fan_counter) of the user club right after
  // FUN_1412E2F50, so over the squad before the loan returns (user_before). Finance_InitClub's season_b (Finance_SeasonValue) calls
  // Club_FanCount again, on the squad at the job (after the returns). The first day step recomputes the stored count (ML_DayStep_Outer).
  uint32_t fans = 0, fans_job = 0;
  bool has_rank = false;
  int rank_byte = 0;
  if (const pes::ml::Team* u = w.user_team()) {
    const auto rb = w.club_rank_byte.find(u->handle);
    has_rank = rb != w.club_rank_byte.end();
    rank_byte = has_rank ? rb->second : 0;
    auto count = [&](const std::vector<uint32_t>& squad) {
      std::vector<uint32_t> popularity;
      for (uint32_t i : squad) popularity.push_back(pes::ml::popularity(w.players[i]));
      return pes::ml::fan_counter(has_rank, rank_byte, std::move(popularity));
    };
    fans = count(user_before);
    fans_job = count(u->roster);
  }
  if (coach != 0) {
    c.creation_job = pes::ml::run_creation_job(career_coach_pool(vfs), coach, rank_pos, fans_job, rng);
    c.s0 = c.ok();
  } else {
    c.notes.push_back("no coach given: the creation job (FUN_1412F2EA0) is not run, so the generator is not BuildSeason's S0");
  }
  c.rng = rng;

  // provenance of the constructed groups. The stages' stand-in sets, minus what a later stage has built (K3 squads and loans, K4 formations).
  std::set<std::string> stand = bp.provisional;
  for (const char* f : {"player.team0", "player.loan_end", "player.loan_owner", "player.club164", "player.loan_bit", "player.wage",
                        "player.contract_year", "player.contract_month", "player.joined"})
    stand.erase(f);
  for (const auto& f : bt.provisional) stand.insert(f);
  for (const char* f : {"team.roster", "team.pos", "team.tactics", "team.takers", "team.slots", "team.captain"}) stand.erase(f);
  if (tables.development.growth.loaded && tables.development.regen.complete()) for (const char* f : {"player.growth", "player.age_adj"}) stand.erase(f);
  if (tables.transfers.search.loaded && tables.transfers.renew.loaded) for (const char* f : {"player.f14a", "player.f148"}) stand.erase(f);  // load bit 3, loan flag, listing bits
  if (dev_tables.complete())  // the development-phase pass (K8)
    for (const char* f : {"dev.phase", "dev.bucket", "dev.progress", "dev.pairs", "dev.phase_mark", "player.morale"}) stand.erase(f);
  const auto names = pes::ml::compare_worlds(base, base);  // the field list
  for (const auto& s : names.fields) {
    const std::string& f = s.field;
    Source src = Source::Dump;
    if (f.rfind("player.", 0) == 0 || f.rfind("dev.", 0) == 0 || f.rfind("team.", 0) == 0 || f.rfind("venue.", 0) == 0 ||
        f == "ranking.club" || f == "ranking.club_rank_byte" || f == "ranking.club_rank_points" || f == "competition.entry_keys" || f == "squad_meter" || f == "calendar.date" || f == "calendar.day" ||
        f == "calendar.year" || f == "calendar.slots" ||
        f == "competition.regs" || f == "competition.reg_words" || f == "competition.reg_teams" || f == "competition.reg2_teams" ||
        f == "competition.league_keys")
      src = stand.count(f) ? Source::StandIn : Source::Files;
    // team.user from the club argument; team.cpu_budget and cpu_club_budgets are our transfer model's options (unset at creation)
    if (f == "team.user" || f == "team.cpu_budget" || f == "cpu_club_budgets") src = Source::Derived;
    // Runtime state outside EditData, known at creation (read 2026-11-22): the renewal thresholds (0x1436FCCE0) are filled by the first
    // ComAgent_RenewContracts call, so unset; the next-season lists live in the season step object, empty until StoreEntrants
    // (Competition_SeasonStep_Init 0x1413514B0).
    if (f == "renewal.set" || f == "renewal.thresholds" || f == "competition.next_entrants") src = Source::Derived;
    if (f.rfind("manager.", 0) == 0) src = Source::Derived;  // followers, titles and job as the setup starts them
    c.provenance[f] = src;
  }

  // 5. dump-sourced groups. References into the player and team tables are copied only when both worlds share the record order (player
  //    id30 per index, team handle per index); otherwise the group is left empty and declared.
  bool same_refs = base.players.size() == w.players.size() && base.teams.size() == w.teams.size();
  for (size_t i = 0; same_refs && i < w.players.size(); ++i) same_refs = base.players[i].id30 == w.players[i].id30;
  for (size_t i = 0; same_refs && i < w.teams.size(); ++i) same_refs = base.teams[i].handle == w.teams[i].handle;
  w.renew_thr = {};
  w.renew_thr_set = false;
  w.finance = base.finance;
  if (same_refs) {
    w.matches = base.matches;
    w.day_matches = base.day_matches;
    if (!rating.complete()) w.nation_ranking = base.nation_ranking;
    c.notes.push_back("dump-sourced references copied as they are: player record order and team handles equal the base World");
  } else {
    c.notes.push_back("NOT copied (player or team order differs from the base World): matches, day table"
                      + std::string(rating.complete() ? "" : ", national ranking"));
  }
  if (rating.complete()) c.provenance["ranking.nation"] = Source::Files;
  c.notes.push_back("the load-time regulation table (" + std::to_string(c.load_regulations.size()) +
                    " records) is kept apart; World::regs holds the setup's table (" + std::to_string(w.regs.size()) + ")");

  // 6. derived: the creation job's finance block (Finance_ResetClubWithBudgets, ml::reset_club_finance) when the job ran, then the user
  //    club's starting budgets from the constructed inputs (files); the budget level is a creation setting (an input, else the base's)
  if (budget_level >= 0) {
    w.finance.level = budget_level;
    c.provenance["finance.level"] = Source::Derived;
  }
  // the ML General Settings rows the simulation reads (creation settings, CareerSettings)
  if (settings.transfer_frequency < 0 || settings.transfer_frequency > 4 || settings.negotiation < 0 || settings.negotiation > 4)
    c.issues.push_back("ML settings: transfer frequency / negotiation level outside 0..4");
  w.agents.difficulty = uint8_t(settings.transfer_frequency);
  w.renewal_setting = uint8_t(settings.negotiation);
  w.contract_gate = settings.first_window;
  if (settings.stops != 0 && settings.stops != 1 && settings.stops != 5 && settings.stops != 31)
    c.issues.push_back("ML settings: stops during the transfer window " + std::to_string(settings.stops) + " is not a menu value (0, 1, 5, 31)");
  w.transfer_stops = settings.stops;
  w.preferences = settings.preferences;
  for (const char* f : {"settings.transfer_frequency", "settings.negotiation", "settings.first_window", "settings.stops"}) c.provenance[f] = Source::Derived;
  if (c.s0) {
    pes::ml::reset_club_finance(w.finance, c.creation_job, w.date);
    for (const char* f : {"finance.loaded", "finance.transfer_snapshot", "finance.headroom", "finance.items", "finance.dest", "finance.expense",
                          "finance.entries", "finance.season_a", "finance.season_b", "finance.season_date", "finance.step", "finance.attendance"})
      c.provenance[f] = Source::Derived;
  }
  const pes::ml::Team* ut = nullptr;
  for (const auto& t : w.teams) if (t.user) ut = &t;
  const auto squad = ut ? pes::ml::budget_squad(w, ut->handle) : std::vector<uint32_t>{};
  // the budget inputs as the setup leaves them: the clubs ranked over the rebuilt squads, the players' file clubs after the start-type
  // step, and in Original Lineup the user record's reset (FUN_141269EF0: tier 0, and the qword at +0x644, the preset transfer figure, 0)
  auto budget_clubs = clubs;
  if (original_lineup)
    if (const auto u = budget_clubs.find(club); u != budget_clubs.end()) { u->second.tier = 0; u->second.preset = 0; }
  std::map<uint32_t, uint32_t> file_clubs;
  for (const auto& f : files) file_clubs[f.id] = f.file_club;
  if (const auto b = career_budgets_from_files(vfs, exe, club, squad, w.finance.level, &budget_clubs, &file_clubs)) {
    w.finance.loaded = true;
    w.finance.transfer = b->transfer;
    w.finance.wage = b->wage;
    c.provenance["finance.transfer"] = c.provenance["finance.wage"] = Source::Files;
    if (budget_level < 0)
      c.notes.push_back("finance.level " + std::to_string(base.finance.level) + " is a user setting taken from the base World (not given)");
  } else {
    if (c.s0) {
      w.finance.transfer = base.finance.transfer;
      w.finance.wage = base.finance.wage;
    }
    c.notes.push_back("budgets not computed (exe not pinned or a file missing): finance.transfer and finance.wage stay dump-sourced");
  }
  // the setup's owner-objective reset (FUN_14132E0D0, in BuildRankings; independent of the coach). Records 89..99 are not written by
  // it and keep the base's values (zero in the probe 52, 58 and 60 dumps; no consumer reads them).
  pes::ml::reset_owner_objectives(w.objectives);
  c.provenance["objectives.state"] = c.provenance["objectives.flag"] = Source::Derived;
  // The manager record's reset (Manager_Messages_Reset 0x140AFCE60) leaves 200 free records: all 40 creation dumps of probes 57, 58, 60, 62 to 62l
  // and 115 hold no message.
  w.messages.assign(200, pes::ml::new_message(0xFF));
  // outside the block: the fan count Competition_MLSetup_BuildRankings stored, and the user club's club-ranking entry
  w.finance.fans = fans;
  w.finance.has_rank = has_rank;
  w.finance.rank_byte = rank_byte;
  w.finance.rank_pos = rank_pos;
  pes::ml::followers_setup(w, tables);
  pes::ml::scenes_reset_season(w, tables.scenes);
  w.title_races.clear();
  w.group_races.clear();
  w.job = {};
  w.job.clubs[0].team = user_handle;
  w.job.clubs[0].from = w.season_start;
  w.job.country = settings.nationality;
  w.job.figure = settings.coach;
  c.provenance["finance.fans"] = c.provenance["finance.rank"] = Source::Files;
  // 6b. K9: the creation day's ML_DayStep_Outer before BuildSeason. It runs when the creation date is the season start (a January
  //     start: probes 62b and 62c show its club pass and item 1; probe 62, created 1 July for a 1 August start, shows neither, and its S0
  //     holds without the Below(21) pair Finance_AccrueStepIncome would draw on a day-3 event away from the season start) (probable: two
  //     careers; the scheduling of that first step is not read). Its parts with an effect at creation:
  //       - MLMode_DailyComponentsStep -> FUN_140F2EAF0: the CPU agents' club pass when the window status is 2 (scout/club_pass.h);
  //       - Finance_AccrueStepIncome (0x14133D5A0) and the popularity recompute: ml::accrue_step_income, ml::recount_fans (its event-1 date and its draws on a
  //         day-3 event other than the season start do not apply: the date is the creation job's, the day is the season start).
  //     The pass draws, so the step runs only from the creation job's generator (s0).
  if (w.date == cs.season_start) {
    w.job.season_club = user_handle;  // the first entry of his history is a part of that step too (captured careers with both starts)
    if (c.s0) {
      c.club_pass = pes::scout::run_creation_club_pass(w, tables, rng);
      for (const auto& s : c.club_pass.issues) c.issues.push_back("club pass: " + s);
      if (c.club_pass.ran)
        c.notes.push_back("club pass: " + std::to_string(c.club_pass.planned) + " planned, " + std::to_string(c.club_pass.deals.size()) + " deals");
      pes::ml::accrue_step_income(w);
      pes::ml::recount_fans(w);
    } else {
      c.issues.push_back("the creation day's first day step (club pass, item 1) runs before BuildSeason, but without the coach its draws "
                         "cannot be reproduced");
    }
  }
  // 7. K6: Competition_Season_BuildSeason at creation (ml::run_creation_build) from the constructor's own S0, on empty match and day
  //    tables (they are empty at the game's BuildSeason entry). Only when S0 holds: without the coach the generator is not S0.
  for (uint32_t i = 0; i < w.players.size(); ++i) pes::ml::start_ratings(w, tables.development, i);  // the last step of MLUser_Player_InitTraining; no draws
  c.rng_s0 = rng;
  if (c.s0) c.world_s0 = w;
  if (c.s0) {
    pes::ml::MlTables bt_tables = tables;
    const auto db = vfs.read("common/etc/pesdb/Derby.bin");
    bt_tables.competitions.derbies = pes::pesdb::parse_derbies(db.data(), db.size());
    w.matches.clear();
    w.day_matches.assign(366, {});  // the day table's 366 rows, every count 0
    for (int r : pes::ml::original_lineup_unported(w, bt_tables))
      c.issues.push_back("Original Lineup: the user club holds an entry place of regulation " + std::to_string(r) +
                         ", which the game refuses it and refills by an unread rule (not ported)");
    const auto keys = pes::ml::creation_event_keys(bt_tables.competitions, w.day, int(w.year));
    c.build = pes::ml::run_creation_build(w, bt_tables, rng, int(w.year), keys);
    for (const auto& s : c.build.issues) c.issues.push_back("creation build: " + s);
    c.rng = rng;
    for (auto& [f, src] : c.provenance)
      if (f.rfind("match.", 0) == 0 || f == "calendar.day_matches") src = Source::Derived;
    c.notes.push_back("BuildSeason run from the constructor's S0: match and day tables built (K6)");
  }
  for (const auto& [f, src] : c.provenance)
    if (src == Source::Dump) {
      const auto it = replaced_by().find(f);
      c.pending[f] = it != replaced_by().end() ? it->second : f.rfind("finance.", 0) == 0 ? "K8" : "unowned";
    }

  for (auto& s : validate_world(w)) c.issues.push_back(std::move(s));
  return c;
}

std::vector<std::string> validate_world(const pes::ml::World& w) {
  std::vector<std::string> out;
  auto bad = [&](const std::string& s) { if (out.size() < 20) out.push_back(s); };
  if (w.dev.size() != w.players.size()) bad("dev records " + std::to_string(w.dev.size()) + " for " + std::to_string(w.players.size()) + " players");
  for (size_t i = 0; i < w.teams.size(); ++i) {
    const auto& t = w.teams[i];
    if (w.team_of(t.handle) != &t) bad("team " + std::to_string(i) + ": its number leads to another record");
    for (uint32_t p : t.roster)
      if (p >= w.players.size()) bad("team " + std::to_string(view::team_id(t.handle)) + ": roster index " + std::to_string(p) + " out of range");
    const size_t n = std::min<size_t>(t.roster.size(), 11);
    for (size_t k = 0; k < n; ++k)
      if (t.slots[k] >= t.roster.size()) bad("team " + std::to_string(view::team_id(t.handle)) + ": slot " + std::to_string(k) + " outside the roster");
  }
  for (const auto& m : w.matches)
    for (uint32_t h : {m.home, m.away})
      if (h != pes::competition::kInvalidTeamHandle && !w.team_of(h)) bad("match " + std::to_string(m.record) + ": unknown team handle");
  for (const auto& r : w.squad_meter.rows)
    if (r.player != pes::ml::SquadMeter::Row{}.player && r.player >= w.players.size()) bad("squad meter: player index out of range");
  if (w.mode.kind == pes::ml::World::Mode::Kind::career && !w.user_team()) bad("no user team");
  for (uint32_t h : w.mode.people)   // League and Cup: a person may lead a national team, which is not a career's club
    if (const auto* t = w.team_of(h); !t || !t->user) bad("a participant's team is not marked as one");
  return out;
}

std::string provenance_report(const ConstructedWorld& c, const pes::ml::WorldDiff& d) {
  std::string r;
  char b[256];
  std::map<Source, std::pair<size_t, size_t>> by;  // source -> (fields, fields equal to the reference)
  size_t equal = 0;
  for (const auto& s : d.fields) {
    const auto it = c.provenance.find(s.field);
    const Source src = it == c.provenance.end() ? Source::Dump : it->second;
    const auto pe = c.pending.find(s.field);
    std::snprintf(b, sizeof b, "  %-28s %-8s %-6s %7zu of %7zu equal%s%s\n", s.field.c_str(), source_name(src), s.same() ? "same" : "DIFF", s.equal,
                  s.compared, pe != c.pending.end() ? "  pending " : "", pe != c.pending.end() ? pe->second.c_str() : "");
    r += b;
    ++by[src].first;
    by[src].second += s.same();
    equal += s.same();
  }
  const size_t n = d.fields.size();
  r += "hybrid World (constructor K1-K5b plus dump-sourced groups), " + std::to_string(n) + " fields:\n";
  for (const auto& [src, v] : by) {
    std::snprintf(b, sizeof b, "  %-8s %3zu fields, %3zu equal to the reference\n", source_name(src), v.first, v.second);
    r += b;
  }
  const size_t built = by[Source::Files].first + by[Source::Derived].first;
  std::snprintf(b, sizeof b, "reconstructed (files + derived): %zu of %zu fields (%.1f%%)\nequal to the reference: %zu of %zu fields (%.1f%%)\n", built, n,
                n ? 100.0 * double(built) / double(n) : 0.0, equal, n, n ? 100.0 * double(equal) / double(n) : 0.0);
  r += b;
  r += "the two shares are separate: a dump-sourced field equal to the reference is not reconstructed\n";
  for (const auto& s : c.notes) r += "note: " + s + "\n";
  for (const auto& s : c.issues) r += "INVALID: " + s + "\n";
  return r;
}

}  // namespace pes::platform
