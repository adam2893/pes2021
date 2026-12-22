// New-career money inputs (src/game/ml/career_values.h). Unit checks always; with PES_DATA and PES_PRIVATE, checks against the
// probe 52 run 1 creation dump (Arsenal, 1 July 2020; private-reference/probe52/run1_edit52_dd.bin), which serves only as the
// expected values: the inputs come from the game files except where a check says otherwise.
#include <algorithm>
#include <cstdio>
#include <functional>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

#include "competition/club_ranking.h"
#include "formats/pesdb/pesdb.h"
#include "ml/career_values.h"
#include "pc/exe_tables.h"
#include "pc/team_keys.h"
#include "team/rating.h"
#include "vfs/vfs.h"

using namespace pes;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static uint32_t rd32(const std::vector<uint8_t>& b, size_t o) { uint32_t v; std::memcpy(&v, &b[o], 4); return v; }

// Dump layout (EditData, PC): player records of 0x17C bytes from 0 (count at 0xD0BCE8, id at +0x30), the club-ranking table
// at 0x16705A8 (16-byte records: handle, rank, ...; byte +0xE; count at 0x1673488).
constexpr size_t kRec = 0x17C, kPlayerCount = 0xD0BCE8, kRanking = 0x16705A8, kRankingCount = 0x1673488;

static void unit() {
  CHECK(ml::club_rank_byte(0) == 0 && ml::club_rank_byte(1) == 9 && ml::club_rank_byte(10) == 9 && ml::club_rank_byte(11) == 8);
  CHECK(ml::club_rank_byte(30) == 8 && ml::club_rank_byte(31) == 7 && ml::club_rank_byte(60) == 7 && ml::club_rank_byte(61) == 6);
  CHECK(ml::club_rank_byte(100) == 6 && ml::club_rank_byte(101) == 5 && ml::club_rank_byte(160) == 5 && ml::club_rank_byte(161) == 4);
  CHECK(ml::club_rank_byte(340) == 2 && ml::club_rank_byte(341) == 1 && ml::club_rank_byte(400) == 1 && ml::club_rank_byte(401) == 0);
  CHECK(ml::fame_rank_term(0, true, 12) == 9 && ml::fame_rank_term(0, false, 8) == 0 && ml::fame_rank_term(1, false, 0) == 5);
  CHECK(ml::fame_rank_term(2, false, 0) == 2 && ml::fame_rank_term(6, true, 9) == 2 && ml::fame_rank_term(3, false, 0) == 0);
  CHECK(ml::creation_fame(86, 6, 8) == 1520);  // Arsenal, the first player record of probe 52
  CHECK(ml::creation_fame(40, 0, 0) == 0);      // negative clamps to 0
  CHECK(ml::creation_fame(99, 9, 9) == 50 * (9 + 2 * (7 - 12)) + 1980);  // class capped at 7
  // Player value: stored branch at creation (current = stored age and rating), its zero-byte early return, the formula branch.
  ml::ValueInput v;
  v.rating = 80; v.age = 25; v.stored_value = 560000; v.stored_age = 25; v.stored_rating = 80;
  CHECK(ml::finance_player_value(v) == 560000);
  v.stored_age = 0; v.stored_value = 50;  // a stored byte unset: returned as is, not clamped or replaced
  CHECK(ml::finance_player_value(v) == 50);
  v.stored_age = 25;  // stored 50 <= 100 falls through to the formula
  ml::ValueInput f = v; f.stored_value = 0;
  CHECK(ml::finance_player_value(v) == ml::finance_player_value(f));
  // Stored wage (probe 114, records 1969 and 1979: contract wages 6,904 and 15,072 on 7 March 2023).
  ml::WageInput wi; wi.rating = 70;
  CHECK(ml::finance_player_wage({35000, 17, 32, 78}, wi) == 6904);
  CHECK(ml::finance_player_wage({35000, 17, 0, 78}, wi) == 35000 && ml::finance_player_wage({35000, 17, 32, 0}, wi) == 35000);
  CHECK(ml::finance_player_wage({0, 17, 32, 78}, wi) == ml::player_value(wi));
  wi.rating = 82;
  CHECK(ml::finance_player_wage({12000, 22, 19, 76}, wi) == 15072);
  CHECK(ml::finance_player_wage({12000, 19, 19, 82}, wi) == ml::creation_wage(12000, wi));
  // formula: rating 64, age 20, CB, fame 580, class 1, a rank-8 tier-2 club -> 6559 (an Arsenal player of probe 52)
  ml::ValueInput a; a.rating = 64; a.age = 20; a.position = 1; a.fame = 580; a.cls = 1; a.team_valid = true; a.rank_byte = 8; a.tier = 2;
  CHECK(ml::finance_player_value(a) == 6559);
  a.age = 0;  // age 0 returns the base, 64 x 50
  CHECK(ml::finance_player_value(a) == 3200);
}

static void from_data(const std::string& data, const std::string& priv) {
  std::ifstream f(priv + "/probe52/run1_edit52_dd.bin", std::ios::binary);
  std::vector<uint8_t> e((std::istreambuf_iterator<char>(f)), {});
  if (e.size() < kRankingCount + 4) { std::printf("probe 52 dump missing: data check skipped\n"); return; }
  vfs::Vfs v;
  v.mount_game(data);
  const std::string exe = data + "/../PES2021.exe";

  // Club ranking from the files (club_ranking_test: exact), then the rank byte against all 555 dumped records.
  const auto recs = platform::ml_club_records(v, exe);
  const auto st = platform::compute_club_strengths(v, exe);
  std::vector<competition::ClubStrength> clubs;
  for (size_t i = 0; i < recs.size(); ++i) clubs.push_back({(recs[i] << 14) | uint32_t(i), st.count(recs[i]) ? st.at(recs[i]) : 0});
  const auto order = competition::rank_clubs(clubs);
  std::map<uint32_t, int> byte_of_team;  // team id -> rank byte, from the files
  for (size_t i = 0; i < order.size(); ++i) byte_of_team[order[i] >> 14] = ml::club_rank_byte(uint32_t(i + 1));
  const uint32_t n_rank = rd32(e, kRankingCount);
  int rank_ok = 0, rank_file_ok = 0;
  for (uint32_t i = 0; i < n_rank; ++i) {
    const size_t b = kRanking + size_t(i) * 16;
    rank_ok += ml::club_rank_byte(rd32(e, b + 4)) == e[b + 0xE];
    const auto it = byte_of_team.find(rd32(e, b) >> 14);
    rank_file_ok += it != byte_of_team.end() && it->second == e[b + 0xE];
  }
  std::printf("rank byte: %d of %u from the dumped ranks, %d of %u from the file-built ranking\n", rank_ok, n_rank, rank_file_ok, n_rank);
  CHECK(n_rank == 555 && rank_ok == 555 && rank_file_ok == 555);

  // Fame: rating, class and club from the files (the club a player is assigned to in PlayerAssignment.bin, before the setup's
  // loan and transfer steps); the state nibble from the dump (its source is not known; it is non-zero only for players
  // without a team).
  const auto rt = platform::read_rating_tables(exe);
  const auto pb = v.read("common/etc/pesdb/Player.bin");
  const auto ab = v.read("common/etc/pesdb/PlayerAssignment.bin");
  std::map<uint32_t, const pesdb::Player*> P;
  const auto players = pesdb::parse_players(pb.data(), pb.size());
  for (const auto& p : players) P[p.id] = &p;
  std::map<uint32_t, uint32_t> club_of;  // player id -> first assigned ML club
  for (const auto& r : pesdb::parse_assignments(ab.data(), ab.size()))
    if (byte_of_team.count(r.team_id) && !club_of.count(r.player_id)) club_of[r.player_id] = r.team_id;
  const uint32_t n = rd32(e, kPlayerCount);
  std::map<uint32_t, int> tier_of;  // team id -> Team.bin tier
  const auto tb = v.read("common/etc/pesdb/Team.bin");
  for (const auto& t : pesdb::parse_teams(tb.data(), tb.size())) tier_of[t.id] = int(t.tier);
  int checked = 0, ok = 0, over = 0, shown = 0, wage_ok = 0, wage_stored = 0, wshown = 0;
  for (uint32_t i = 0; i < n; ++i) {
    const size_t b = size_t(i) * kRec;
    const uint32_t id = rd32(e, b + 0x30);
    if (!id || !P.count(id)) continue;
    const auto& p = *P.at(id);
    const uint32_t w13c = rd32(e, b + 0x13C), state = w13c & 0xF;
    const int rating = uint8_t(team::player_rating(pesdb::player_getters(p), rt));
    const auto c = club_of.find(id);
    const int k = ml::fame_rank_term(state, c != club_of.end(), c != club_of.end() ? byte_of_team.at(c->second) : 0);
    const int fame = ml::creation_fame(rating, int(p.field_0x30), k);
    ++checked;
    if (fame > ml::kFameMax) { ++over; continue; }
    if (fame == int(w13c >> 6 & 0xFFF)) ++ok;
    else if (shown++ < 5) std::printf("  id %u rating %d class %u state %u k %d: fame %d, dump %u\n", id, rating, p.field_0x30, state, k, fame, w13c >> 6 & 0xFFF);
    // Wage (stage 3): the same club, its rank byte and tier.
    ml::WageInput in;
    in.rating = rating;
    in.f13c = uint32_t(fame);
    in.f30 = int(p.field_0x30);
    in.f149 = int(p.value_bonus);
    if (c != club_of.end()) { in.team_valid = true; in.rank_byte = byte_of_team.at(c->second); in.tier = tier_of[c->second]; }
    const int32_t wage = ml::creation_wage(p.stored_wage, in);
    wage_stored += int32_t(p.stored_wage) > 0;
    if (wage == int32_t(rd32(e, b + 0x15C))) ++wage_ok;
    else if (wshown++ < 5) std::printf("  id %u rating %d fame %d club %u: wage %d, dump %d\n", id, rating, fame, c != club_of.end() ? c->second : 0, wage, int32_t(rd32(e, b + 0x15C)));
  }
  std::printf("wage from files: %d of %d players (%d stored wages)\n", wage_ok, checked, wage_stored);
  CHECK(wage_ok == checked);
  std::printf("fame from files: %d of %d players (%d above %d, not stored)\n", ok, checked, over, ml::kFameMax);
  CHECK(checked == 17289 && ok + over == checked);

  // Player value (stage 4): the squads Finance_InitBudgets valued in probe 52 (membership from the dump: the roster without
  // +0x14A bit 0, plus the club's players loaned out, +0x160 = the club), every input from the files; expected = the logged
  // sorted values. At creation the stored age and rating bytes are the current age and rating.
  auto squad_values = [&](const char* dump, uint32_t team_id, std::vector<int32_t> logged) {
    std::ifstream g(priv + "/probe52/" + dump, std::ios::binary);
    std::vector<uint8_t> d((std::istreambuf_iterator<char>(g)), {});
    const uint32_t nt = rd32(d, 0xD0BCEC);
    size_t rec = 0;
    while (rec < nt && rd32(d, 0xADF4BC + rec * 0x690) >> 14 != team_id) ++rec;
    const size_t tb0 = 0xADF4BC + rec * 0x690;
    const uint32_t handle = rd32(d, tb0), count = rd32(d, tb0 + 0x424) >> 16 & 0x7F;
    std::vector<uint32_t> squad;  // record indices
    for (uint32_t k = 0; k < count; ++k) {
      const uint32_t i = rd32(d, tb0 + 0x14C + 8 * k) & 0xFFFF;
      if (!(d[size_t(i) * kRec + 0x14A] & 1)) squad.push_back(i);
    }
    for (uint32_t i = 0; i < rd32(d, kPlayerCount); ++i)
      if ((d[size_t(i) * kRec + 0x14A] & 1) && rd32(d, size_t(i) * kRec + 0x160) == handle) squad.push_back(i);
    std::vector<int32_t> got;
    int formula = 0;
    for (uint32_t i : squad) {
      const auto& p = *P.at(rd32(d, size_t(i) * kRec + 0x30));
      const int rating = uint8_t(team::player_rating(pesdb::player_getters(p), rt));
      const auto c = club_of.find(p.id);
      ml::ValueInput in;
      in.rating = rating;
      in.age = int(p.age);
      in.position = int(p.registered_position);
      in.cls = int(p.field_0x30);
      in.fame = uint32_t(ml::creation_fame(rating, in.cls, ml::fame_rank_term(0, c != club_of.end(), c != club_of.end() ? byte_of_team.at(c->second) : 0)));
      in.value_bonus = int(p.value_bonus);
      in.team_valid = true;
      in.rank_byte = byte_of_team.at(team_id);
      in.tier = tier_of[team_id];
      in.stored_value = int32_t(p.stored_value);
      in.stored_age = in.age;
      in.stored_rating = rating;
      formula += in.stored_value <= 0;
      got.push_back(ml::finance_player_value(in));
    }
    std::sort(got.begin(), got.end(), std::greater<>());
    std::printf("values of team %u: %zu computed, %d by the formula branch; equal to the logged values: %s\n", team_id, got.size(), formula,
                got == logged ? "all" : "NO");
    CHECK(got == logged);
  };
  squad_values("run1_edit52_dd.bin", 101,
               {560000, 520000, 480000, 405000, 360000, 320000, 280000, 250000, 240000, 225000, 200000, 200000, 200000, 175000, 160000, 160000,
                145000, 145000, 145000, 125000, 120000, 120000, 110000, 95000, 50000, 28000, 27000, 8881, 6559, 5742, 2500});
  squad_values("run3_edit52_menu.bin", 136,
               {45000, 26000, 18000, 17000, 13000, 13000, 10000, 8000, 7500, 7250, 6750, 6750, 6500, 6500, 5250,
                4819, 4750, 4750, 4750, 4749, 4000, 3500, 3250, 2500, 2500, 2500, 1000, 1000, 500, 500});
}

int main() {
  unit();
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: data checks skipped\n"); return fails ? 1 : 77; }
  from_data(data, priv);
  std::printf(fails ? "FAILED\n" : "career_values ok\n");
  return fails ? 1 : 0;
}
