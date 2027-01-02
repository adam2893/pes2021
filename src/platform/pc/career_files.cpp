#include "pc/career_files.h"

#include <algorithm>
#include <array>
#include <set>

#include "competition/club_ranking.h"
#include "menu/match_lists.h"
#include "ml/career_formations.h"
#include "ml/career_population.h"
#include "formats/pesdb/pesdb.h"
#include "ml/career_values.h"
#include "ml/career_view.h"
#include "ml/player_search.h"
#include "pc/exe_tables.h"
#include "pc/team_keys.h"
#include "team/rating.h"

namespace pes::platform {

namespace view = pes::ml::view;

namespace {
void set_ranks(std::map<uint32_t, pes::ml::CareerClub>& clubs, const std::vector<uint32_t>& recs, const std::map<uint32_t, uint32_t>& strength) {
  std::vector<pes::competition::ClubStrength> cs;
  for (size_t i = 0; i < recs.size(); ++i) cs.push_back({(recs[i] << 14) | uint32_t(i), strength.count(recs[i]) ? strength.at(recs[i]) : 0});
  const auto order = pes::competition::rank_clubs(cs);
  for (size_t i = 0; i < order.size(); ++i) {
    auto& c = clubs[view::team_id(order[i])];
    c.rank = uint32_t(i + 1);
    c.rank_byte = pes::ml::club_rank_byte(c.rank);
    c.strength = strength.count(view::team_id(order[i])) ? strength.at(view::team_id(order[i])) : 0;
  }
}
}  // namespace

void rank_career_clubs(std::map<uint32_t, pes::ml::CareerClub>& clubs, const pes::vfs::Vfs& vfs, const std::string& exe,
                       const std::map<uint32_t, std::vector<uint32_t>>& rosters, uint32_t user) {
  set_ranks(clubs, ml_club_records(vfs, exe, user), compute_club_strengths(vfs, exe, rosters));
}

std::map<uint32_t, pes::ml::CareerClub> career_clubs(const pes::vfs::Vfs& vfs, const std::string& exe, uint32_t user) {
  std::map<uint32_t, pes::ml::CareerClub> clubs;
  set_ranks(clubs, ml_club_records(vfs, exe, user), compute_club_strengths(vfs, exe));
  const auto tb = vfs.read("common/etc/pesdb/Team.bin");
  for (const auto& t : pesdb::parse_teams(tb.data(), tb.size()))
    if (const auto it = clubs.find(t.id); it != clubs.end()) { it->second.tier = int(t.tier); it->second.preset = t.preset_transfer; }
  const auto ab = vfs.read("common/etc/pesdb/PlayerAssignment.bin");
  auto rows = pesdb::parse_assignments(ab.data(), ab.size());
  std::stable_sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) { return a.order < b.order; });  // squad order within a team
  for (const auto& r : rows)
    if (const auto c = clubs.find(r.team_id); c != clubs.end()) {
      c->second.roster.push_back(r.player_id);
      if (r.captain && c->second.captain == 0) c->second.captain = r.player_id;
    }
  return clubs;
}

std::map<uint32_t, FileSquad> career_assignments(const pes::vfs::Vfs& vfs) {
  const auto ab = vfs.read("common/etc/pesdb/PlayerAssignment.bin");
  auto rows = pesdb::parse_assignments(ab.data(), ab.size());
  std::stable_sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) { return a.order < b.order; });  // squad order within a team
  std::map<uint32_t, FileSquad> out;
  for (const auto& r : rows) {
    FileSquad& t = out[r.team_id];
    const uint8_t index = uint8_t(std::min<size_t>(t.roster.size(), 0xFF));
    t.roster.push_back(r.player_id);
    t.shirts.push_back(uint16_t(r.shirt + 1));   // the file counts from 0
    if (r.captain && t.captain == 0xFF) t.captain = index;
    for (size_t role = 0; role < t.takers.size(); ++role)
      if ((r.takes >> role & 1) != 0 && t.takers[role] == 0xFF) t.takers[role] = index;
  }
  return out;
}

std::map<uint32_t, uint32_t> teams_of_coaches(const pes::vfs::Vfs& vfs) {
  const auto tb = vfs.read("common/etc/pesdb/Team.bin");
  std::map<uint32_t, uint32_t> out;
  for (const auto& t : pesdb::parse_teams(tb.data(), tb.size()))
    if (t.coach != 0) out.emplace(t.coach, t.id);
  return out;
}

std::map<uint32_t, pes::team::TacticBlocks> career_tactics(const pes::vfs::Vfs& vfs, const std::string& exe) {
  const char* kTactics = "common/etc/pesdb/Tactics.bin";
  const char* kSlots = "common/etc/pesdb/TacticsFormation.bin";
  if (!vfs.exists(kTactics) || !vfs.exists(kSlots)) return {};
  const auto tb = vfs.read(kTactics), sb = vfs.read(kSlots);
  return pes::ml::load_tactics(pesdb::parse_tactics(tb.data(), tb.size()), pesdb::parse_tactic_slots(sb.data(), sb.size()), read_tactic_options(exe));
}

std::vector<pes::ml::PlayerFile> career_player_files(const pes::vfs::Vfs& vfs, const std::string& exe, const std::map<uint32_t, pes::ml::CareerClub>& clubs,
                                                     const CareerTeamFiles& teams, const CareerUser& user) {
  const auto rt = read_rating_tables(exe);
  const auto ct = read_creation_tables(exe);
  if (!rt.complete() || !ct.complete()) return {};
  const auto pb = vfs.read("common/etc/pesdb/Player.bin");
  const auto players = pesdb::parse_players(pb.data(), pb.size());
  std::map<uint32_t, const pesdb::Player*> by_id;
  for (const auto& p : players) by_id.emplace(p.id, &p);
  const auto ab = vfs.read("common/etc/pesdb/PlayerAssignment.bin");
  auto rows = pesdb::parse_assignments(ab.data(), ab.size());
  std::stable_sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) { return a.order < b.order; });  // squad order within a team

  pes::ml::PopulationInput in;
  for (const auto& r : rows) in.rosters[r.team_id].push_back(r.player_id);
  for (uint32_t t : teams.record_order) {
    const auto c = teams.team_class.find(t);
    const auto r = in.rosters.find(t);
    in.teams.push_back({t, c == teams.team_class.end() ? 0 : c->second, r == in.rosters.end() ? std::vector<uint32_t>{} : r->second});
  }
  // 0x1412659C0 on the Master League branch (setup +0x7C 0x13; ml::extra_team_list): the 16 keys of 0x1428BFAE0 over the entry table
  // (key_teams is its order: K5a entry table, 123 of 123 lists)
  in.extra_teams = pes::ml::extra_team_list(teams.key_teams, ct.team_keys, user.skip_team, user.own_fake_slots, ct.variant_rank);
  in.extra_teams.insert(in.extra_teams.end(), teams.matches_only.begin(), teams.matches_only.end());
  // Competition_MLSetup_CollectSpecialClubs (0x141264F70): the clubs of entry list 0x48 (key 72) that are 0x8C, 0x9A5 or 0xA88 fill setup
  // +0xC8, +0xE0, +0xF8, the three slots 0x141267790 reads (0x588 fills +0x110, not read by it); a slot whose club is not listed stays
  // empty (id 0: no roster)
  {
    const auto k72 = teams.key_teams.find(72);
    auto listed = [&](uint32_t id) {
      return k72 != teams.key_teams.end() && std::find(k72->second.begin(), k72->second.end(), id) != k72->second.end() ? id : 0u;
    };
    in.special_clubs = {listed(0x8C), listed(0x9A5), listed(0xA88)};
  }
  in.special_state = pes::ml::special_club_states(user.league_region);
  in.newface_region = user.newface_region;
  if (vfs.exists("common/etc/pesdb/SpecialPlayerAssignment.bin")) {
    const auto sb = vfs.read("common/etc/pesdb/SpecialPlayerAssignment.bin");
    for (const auto& r : pesdb::parse_special_assignments(sb.data(), sb.size())) {
      for (size_t k = 0; k < ct.newface_lists.size(); ++k)
        if (int(r.kind) == ct.newface_lists[k] + 1) in.newface[k].push_back(r.player_id);
      // 0x14126C640: kinds 5 EXTRA, 6 MONTAGE_PRESET, 8 ML_COACH and 9 ML_COACH_LEGEND are never free agents
      if (r.kind == 5 || r.kind == 6 || r.kind == 8 || r.kind == 9) in.excluded.insert(r.player_id);
    }
    for (auto& l : in.newface) std::sort(l.begin(), l.end());  // the game's lists are sorted by id
  }
  // shortcut: the deleted set of 0x1414D9A60 is PlayerDeleteList.bin minus the system data's seen-player list (owner +0x50 +0x153E4,
  // appended by 0x1414E2DD0 over the install's life). On a fresh system save that list is every player not deleted plus every roster
  // member, and no vanilla deleted id is on a roster, so PlayerDeleteList.bin alone is the same set. Read the system save when edited
  // data or an older save matters (FINDINGS 2026-11-24).
  if (vfs.exists("common/etc/pesdb/PlayerDeleteList.bin")) {
    const auto db = vfs.read("common/etc/pesdb/PlayerDeleteList.bin");
    const auto d = pesdb::unwrap(db.data(), db.size());
    for (size_t o = 0; o + 4 <= d.size(); o += 4) in.excluded.insert(uint32_t(d[o]) | uint32_t(d[o + 1]) << 8 | uint32_t(d[o + 2]) << 16 | uint32_t(d[o + 3]) << 24);
  }
  for (const auto& p : players) { in.players.push_back(p.id); in.nationality.emplace(p.id, int(p.nationality)); }

  std::map<uint32_t, uint32_t> file_club;  // first ranked club in record order whose roster lists the player
  for (uint32_t c : teams.record_order)
    if (const auto it = clubs.find(c); it != clubs.end())
      for (uint32_t id : it->second.roster) file_club.emplace(id, c);
  std::vector<pes::ml::PlayerFile> out;
  for (const auto& m : pes::ml::creation_population(in)) {
    const pesdb::Player& p = *by_id.at(m.id);
    pes::ml::PlayerFile f;
    f.id = p.id;
    f.getters = pesdb::player_getters(p);
    f.rating = uint8_t(pes::team::player_rating(f.getters, rt));  // truncated to a byte as the exe does
    f.age = int(p.age);
    f.cls = int(p.field_0x30);
    f.injury_res = int(p.injury_res);
    f.field_2c = int(p.field_0x2c);
    f.style = int(p.playing_style);
    f.skills = p.skills;
    // Player_GetField 0x3C..0x3F: Player.bin bits 489, 531, 526, 510 (each the only bit equal to the probe 52 creation dump for 17,289 of
    // 17,289 players; private-reference/b10/tools/scan_field3c.cpp, 2026-12-04). probable (data, Pesdb_LoadPlayerRecord not read for them).
    for (size_t k = 0; k < 4; ++k) f.flags_3c[k] = int(pesdb::bit_field(p.raw.data(), pesdb::kPlayerSize, std::array<size_t, 4>{489, 531, 526, 510}[k], 1));
    f.nationality = int(p.nationality);
    f.value_bonus = int(p.value_bonus);
    f.stored_wage = p.stored_wage;
    f.stored_value = p.stored_value;
    f.contract_end = p.contract_end;
    f.home_club = p.home_club;
    f.phase_19 = p.phase_19;
    f.youth_excluded = (uint32_t(p.raw[0x3F]) >> 4 & 1) != 0;  // dword +0x3C bit 28 (Pesdb_LoadPlayerRecord: +0x148 bit 19)
    f.state = m.state;
    f.source = m.source;
    f.loan_owner = p.loan_owner;
    f.loan_end = p.loan_end;
    const auto c = file_club.find(p.id);
    f.file_club = c == file_club.end() ? 0 : c->second;
    out.push_back(f);
  }
  return out;
}

pes::ml::CoachPool career_coach_pool(const pes::vfs::Vfs& vfs) {
  pes::ml::CoachPool pool;
  if (!vfs.exists("common/etc/pesdb/SpecialPlayerAssignment.bin")) return pool;
  const auto sb = vfs.read("common/etc/pesdb/SpecialPlayerAssignment.bin");
  std::vector<uint32_t> coaches, legends;  // kinds 8 (ML_COACH, SpecialPlayerList 7) and 9 (ML_COACH_LEGEND, list 8)
  for (const auto& r : pesdb::parse_special_assignments(sb.data(), sb.size())) {
    if (r.kind == 8) coaches.push_back(r.player_id);
    if (r.kind == 9) legends.push_back(r.player_id);
  }
  std::sort(coaches.begin(), coaches.end());  // the special lists are id-sorted
  std::sort(legends.begin(), legends.end());
  const auto pb = vfs.read("common/etc/pesdb/Player.bin");
  std::map<uint32_t, pes::ml::CoachFile> files;
  for (const auto& p : pesdb::parse_players(pb.data(), pb.size())) files.emplace(p.id, pes::ml::CoachFile{p.id, int(p.age), int(p.field_0x30), int(p.nationality)});
  // shortcut: the component's order (list 8 then list 7) is observed in probe 65b's minidump, its writer is not read; the pick's sort
  // depends on it only between coaches of equal age.
  for (const auto* l : {&legends, &coaches})
    for (uint32_t id : *l)
      if (const auto it = files.find(id); it != files.end()) pool.records.push_back(it->second);
  pool.legends.insert(legends.begin(), legends.end());
  return pool;
}

void read_scout_countries(const pes::vfs::Vfs& vfs, pes::scout::ScoutTables& out) {
  const auto cb = vfs.read("common/etc/pesdb/Country.bin");
  out.country_region.clear();
  for (const auto& c : pesdb::parse_countries(cb.data(), cb.size())) out.country_region.emplace(c.id, c.region);
  if (!out.country_region.empty()) out.first_country_region = out.country_region.begin()->second;  // EditData's table is in id order
}

void read_fixed_fields(const pes::vfs::Vfs& vfs, pes::ml::DevelopmentTables& out) {
  // First bit, width and lowest value of each of kFixedFields in a record. Each is the only place equal to the captured records of the probe 52 creation,
  // for 17,289 of 17,289 players (2026-12-28); Pesdb_LoadPlayerRecord was not read for them.
  struct Place { size_t bit; unsigned width; uint8_t lowest; };
  static constexpr std::array<Place, pes::ml::DevelopmentTables::kFixedFields.size()> kPlaces{{
      {514, 1, 0}, {509, 1, 0}, {216, 7, 100}, {256, 7, 30}, {382, 2, 0}, {480, 2, 0}, {441, 3, 0}, {426, 4, 0}, {448, 3, 0}, {430, 4, 0}, {123, 5, 0}, {444, 3, 0}, {422, 4, 0}, {242, 8, 0}}};
  const auto pb = vfs.read("common/etc/pesdb/Player.bin");
  out.fixed_fields.clear();
  for (const auto& p : pesdb::parse_players(pb.data(), pb.size())) {
    auto& fields = out.fixed_fields[p.id];
    for (size_t k = 0; k < kPlaces.size(); ++k) fields[k] = uint8_t(pesdb::bit_field(p.raw.data(), pesdb::kPlayerSize, kPlaces[k].bit, kPlaces[k].width) + kPlaces[k].lowest);
  }
}

std::vector<pes::ml::Regulation> career_load_regulations(const pes::vfs::Vfs& vfs, const std::string& exe) {
  auto rd = [&](const char* n) { return vfs.read(std::string("common/etc/pesdb/") + n); };
  const auto rb = rd("CompetitionRegulation.bin"), cb = rd("Competition.bin"), kb = rd("CompetitionKind.bin"), eb = rd("CompetitionEntry.bin");
  return pes::ml::build_regulation_table(pesdb::parse_regulations(rb.data(), rb.size()), pesdb::parse_competitions(cb.data(), cb.size()),
                                         pesdb::parse_kinds(kb.data(), kb.size()), pesdb::parse_entries(eb.data(), eb.size()),
                                         read_regulation_rules(exe, vfs));
}

CareerTeamFiles career_entry_table(const pes::vfs::Vfs& vfs, const std::string& exe) {
  CareerTeamFiles out;
  const auto kickoff = read_kickoff_table(exe);
  if (kickoff.rows.empty()) return out;
  const auto tb = vfs.read("common/etc/pesdb/Team.bin");
  const auto teams = pesdb::parse_teams(tb.data(), tb.size());
  const auto rb = vfs.read("common/etc/pesdb/CompetitionRegulation.bin");
  std::map<int, const pesdb::CompetitionRegulation*> reg;  // first record of each id
  const auto regs = pesdb::parse_regulations(rb.data(), rb.size());
  for (const auto& r : regs) reg.emplace(r.id, &r);
  const auto eb = vfs.read("common/etc/pesdb/CompetitionEntry.bin");
  const auto cb = vfs.read("common/etc/pesdb/Country.bin");
  const auto entries = pesdb::parse_entries(eb.data(), eb.size());
  // The live regulation table (ml::build_regulation_table; probe 54: 214 of 214 records). Competition_Regulation_IsLeagueType
  // (0x1414CF750): type (+0x308 >> 23 & 0x3F) below 16 with its bit set in 0xF9C2.
  std::set<int> league_regs;
  for (const auto& g : career_load_regulations(vfs, exe)) {
    const uint32_t type = uint32_t(period_of(g));
    if (type < 16 && (0xF9C2u >> type & 1)) league_regs.insert(g.id);
  }

  // The entry table as the loader builds it (ml::build_entry_table, Pesdb_BuildEntryTable 0x1414F6E20; probe 54: 123 of 123 keys).
  std::map<int, int> comp_key;  // competition -> entry key: the first kick-off table row whose regulation belongs to it
  for (const auto& row : kickoff.rows) {
    const auto r = reg.find(row.id);
    if (r == reg.end()) continue;
    if (league_regs.count(row.id)) out.league_keys.insert(row.key);
    // shortcut: the loader maps a competition to its key with 0x1414CB030 (not read); this kick-off table mapping gives the same 123
    // lists on vanilla (probe 54) (docs/ml-constructor-plan-2026-11-20.md section 12)
    comp_key.emplace(int(r->second->comp_id), row.key);
  }
  std::vector<pes::ml::EntryTeam> eteams;
  std::map<uint32_t, int> conf;  // country id -> Country.bin byte 5
  int first_conf = -1;
  for (const auto& c : pesdb::parse_countries(cb.data(), cb.size())) {
    conf.emplace(c.id, c.confederation);
    if (first_conf < 0) first_conf = c.confederation;
  }
  for (const auto& t : teams) {
    const auto c = conf.find(t.country);
    eteams.push_back({t.id, t.name, int(t.category), t.national, c == conf.end() ? first_conf : c->second});
    out.team_class[t.id] = t.national ? 1 : t.selection ? 2 : 0;
  }
  std::vector<pes::ml::EntryRow> erows;
  for (const auto& e : entries) erows.push_back({e.team_id, int(e.comp_id), int(e.slot & 0xFF)});
  out.key_teams = pes::ml::build_entry_table(eteams, erows, comp_key, read_entry_rules(exe));
  return out;
}

CareerTeamFiles career_team_files(const pes::vfs::Vfs& vfs, const std::string& exe, const std::map<uint32_t, pes::ml::CareerClub>& clubs,
                                   uint32_t user, bool for_matches) {
  CareerTeamFiles out = career_entry_table(vfs, exe);
  if (out.key_teams.empty()) return out;
  const auto tb = vfs.read("common/etc/pesdb/Team.bin");
  const auto teams = pesdb::parse_teams(tb.data(), tb.size());
  std::map<uint32_t, std::set<int>> keys;  // team -> the keys 0..0x7A whose list holds it
  for (const auto& [k, v] : out.key_teams)
    for (uint32_t t : v) keys[t].insert(k);
  auto file = [&](const pesdb::Team& t) {
    pes::ml::TeamFile f;
    f.id = t.id;
    f.name = t.name;
    f.national = t.national;
    f.cls = t.national ? 1 : t.selection ? 2 : 0;
    f.pool_first = t.pool_first;
    f.country = int(t.country);
    f.tier = int(t.tier);
    f.stadium = t.stadium;
    f.coach = t.coach;
    f.favoured_coach = t.favoured_coach;
    if (const auto k = keys.find(t.id); k != keys.end()) f.keys.assign(k->second.begin(), k->second.end());
    if (const auto c = clubs.find(t.id); c != clubs.end()) { f.rank = c->second.rank; f.rank_byte = c->second.rank_byte; f.strength = c->second.strength; }
    return f;
  };
  std::map<uint32_t, const pesdb::Team*> by_id;
  for (const auto& t : teams) by_id[t.id] = &t;
  const auto recs = ml_club_records(vfs, exe, user);
  const std::set<uint32_t> club_ids(recs.begin(), recs.end());
  for (uint32_t id : recs) out.clubs.push_back(file(*by_id.at(id)));
  const auto all = ml_team_records(vfs, exe, user);
  const std::set<uint32_t> ml(all.begin(), all.end());
  for (const auto& t : teams)
    if (ml.count(t.id) && !club_ids.count(t.id)) out.others.push_back(file(t));
  for (const auto& t : pes::ml::build_teams(out.clubs, out.others, out.league_keys, 0).teams) out.record_order.push_back(view::team_id(t.handle));
  if (for_matches)
    for (const auto& t : teams)
      if (const auto k = keys.find(t.id); !ml.count(t.id) && k != keys.end() && std::any_of(k->second.begin(), k->second.end(), view::in_match_groups)) {
        out.others.push_back(file(t));
        out.matches_only.push_back(t.id);
      }
  return out;
}

std::optional<std::set<uint16_t>> stadium_list(const pes::vfs::Vfs& vfs) {
  constexpr const char* kPath = "common/etc/data_st_list.bin";
  if (!vfs.exists(kPath)) return std::nullopt;
  const auto b = vfs.read(kPath);
  std::set<uint16_t> ids;
  for (size_t o = 0; o + 4 <= b.size(); o += 4) ids.insert(uint16_t(b[o] | b[o + 1] << 8));
  return ids;
}

namespace {
std::vector<uint8_t> rows_of(const pes::vfs::Vfs& vfs, const char* name) {
  const std::string path = std::string("common/etc/pesdb/") + name + ".bin";
  if (!vfs.exists(path)) return {};
  const auto b = vfs.read(path);
  return pesdb::unwrap(b.data(), b.size());
}
}  // namespace

namespace {
std::vector<uint8_t> ground_list(const pes::vfs::Vfs& vfs) {
  constexpr const char* kList = "common/etc/data_st_list.bin";
  return vfs.exists(kList) ? vfs.read(kList) : std::vector<uint8_t>{};
}
}  // namespace

std::vector<pes::menu::Ground> all_grounds(const pes::vfs::Vfs& vfs) { return pes::menu::all_grounds(rows_of(vfs, "Stadium"), ground_list(vfs)); }

void read_ground_weather(const pes::vfs::Vfs& vfs, pes::ml::WeatherTables& t) {
  for (const pes::menu::Ground& g : all_grounds(vfs)) {
    if (g.roofed) t.roofed.insert(g.id);
    if (g.snow) t.snow.insert(g.id);
  }
}

std::vector<pes::menu::Ground> friendly_grounds(const pes::vfs::Vfs& vfs, bool european) {
  const std::vector<uint8_t> list = ground_list(vfs);
  return european ? pes::menu::european_grounds(rows_of(vfs, "Stadium"), list) : pes::menu::friendly_grounds(rows_of(vfs, "Stadium"), rows_of(vfs, "StadiumOrder"), list);
}

std::vector<pes::menu::Ball> friendly_balls(const pes::vfs::Vfs& vfs, bool european) {
  return pes::menu::friendly_balls(rows_of(vfs, "Ball"), rows_of(vfs, "BallCondition"), european ? pes::menu::kEuropeanBall : pes::menu::kNoCompetition);
}

std::map<uint32_t, std::vector<pes::menu::Strip>> team_strips(const pes::vfs::Vfs& vfs) {
  constexpr const char* kFile = "common/character0/model/character/uniform/team/UniColor.bin";
  if (!vfs.exists(kFile)) return {};
  const auto b = vfs.read(kFile);
  return pes::menu::team_strips(pesdb::unwrap(b.data(), b.size()));
}

std::vector<pes::ml::TeamSearchFields> career_team_pass_fields(const pes::vfs::Vfs& vfs, const pes::ml::World& w, bool original_lineup) {
  std::vector<pes::ml::TeamSearchFields> out(w.teams.size());
  const auto tb = vfs.read("common/etc/pesdb/Team.bin");
  std::map<uint32_t, std::vector<uint8_t>> raw;
  for (auto& t : pesdb::parse_teams(tb.data(), tb.size())) raw.emplace(t.id, std::move(t.raw));
  std::map<uint32_t, uint32_t> handle;  // Team.bin id -> the career's handle
  for (const auto& t : w.teams) handle.emplace(view::team_id(t.handle), t.handle);
  constexpr uint32_t kNone = 0xFFFFFFFFu;
  for (size_t i = 0; i < w.teams.size(); ++i) {
    auto& f = out[i];
    const auto r = raw.find(view::team_id(w.teams[i].handle));
    if (r == raw.end()) continue;
    const auto& b = r->second;
    auto bit = [&](size_t n) { return uint32_t(b[n / 8] >> (n % 8) & 1); };
    auto bits = [&](size_t n, size_t width) { uint32_t v = 0; for (size_t k = 0; k < width; ++k) v |= bit(n + k) << k; return v; };
    auto dword = [&](size_t o) { return uint32_t(b[o]) | uint32_t(b[o + 1]) << 8 | uint32_t(b[o + 2]) << 16 | uint32_t(b[o + 3]) << 24; };
    auto resolve = [&](uint32_t id) { const auto h = handle.find(id); return id == 0 || h == handle.end() ? kNone : h->second; };
    f.set_policy(bits(571, 4), bits(640, 5), bits(646, 5), bits(659, 2), bits(667, 2), bits(661, 2));
    f.w648 = int32_t(dword(0x38) & 0x7FFFFF);
    f.preset_transfer = int32_t(dword(0x34) & 0xFFFFFF);
    f.w598 = -1;
    for (size_t k = 0; k < 3; ++k) {
      const uint32_t reg = bits(std::array<size_t, 3>{544, 530, 553}[k], 9);
      f.region3[k] = reg == 0 ? 0xFFFF : uint16_t(reg);
    }
    f.link_a = {resolve(dword(0x2C)), resolve(dword(0x24)), kNone};
    f.league_slot = f.link_a;
    f.link_b = {kNone, kNone, kNone};
    f.related = {resolve(dword(0x1C)), resolve(dword(0x30)), resolve(dword(0x28))};
    if (original_lineup && w.teams[i].user) {
      f.clear_policy();
      f.w648 = f.preset_transfer = 0;
      f.region3 = {0xFFFF, 0xFFFF, 0xFFFF};
      f.link_a = f.league_slot = f.related = {kNone, kNone, kNone};
    }
  }
  return out;
}

}  // namespace pes::platform
