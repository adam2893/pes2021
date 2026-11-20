// New-career money inputs (src/game/ml/career_values.h). Unit checks always; with PES_DATA and PES_PRIVATE, checks against the
// probe 52 run 1 creation dump (Arsenal, 1 July 2020; private-reference/probe52/run1_edit52_dd.bin), which serves only as the
// expected values: the inputs come from the game files except where a check says otherwise.
#include <cstdio>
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
}

static void from_data(const std::string& data, const std::string& priv) {
  std::ifstream f(priv + "/probe52/run1_edit52_dd.bin", std::ios::binary);
  std::vector<uint8_t> e((std::istreambuf_iterator<char>(f)), {});
  if (e.size() < kRankingCount + 4) { std::printf("probe 52 dump missing: data check skipped\n"); return; }
  vfs::Vfs v;
  v.mount_game(data);
  const std::string exe = data + "/../PES2021.exe";

  // Club ranking from the files (club_ranking_test: exact), then the rank byte against all 555 dumped records.
  const auto recs = platform::ml_club_records(v);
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
