// The emergency signing (S1D-6; UserClub_EmergencySigning 0x140EF8E30) on the career of probe 98: a user club cut down to eleven own players sells one.
// The rule is static (no capture shows such a club); the test pins the reading: who is chosen, the deal that runs at once, the notices.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

#include "ml/messages.h"
#include "ml/user_commands.h"
#include "ml/user_offer.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

using namespace pes;
using namespace pes::ml;
using competition::Xorshift128;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static int group_of(const World& w, uint32_t p) {
  const int pos = w.dev[p].f[0];
  return pos == 0 ? 0 : pos <= 3 ? 1 : pos <= 8 ? 2 : 3;
}
// The rule written out again: the best rating of the group among the players of one state, the first of equals.
static std::optional<uint32_t> best_of(const World& w, const MlTables& t, int group, uint32_t state, std::optional<uint32_t> without = {}) {
  std::optional<uint32_t> best;
  for (uint32_t p = 0; p < w.players.size(); ++p)
    if (w.players[p].id30 && (w.players[p].w13c & 0x3F) == state && group_of(w, p) == group && p != without &&
        offer_rating13(w, t, p) > (best ? offer_rating13(w, t, *best) : 0)) best = p;
  return best;
}
static int count_messages(const World& w, uint32_t id) {
  return int(std::count_if(w.messages.begin(), w.messages.end(), [&](const World::Message& m) { return m.id == id; }));
}
static bool in_club(const World& w, uint32_t p) {
  const auto& r = w.user_team()->roster;
  return std::find(r.begin(), r.end(), p) != r.end();
}
// The user club's player `p` sold to `to`, agreed and due today.
static void sell(World& w, const MlTables& t, uint32_t p, uint32_t to, Xorshift128& rng, std::vector<std::string>& issues) {
  Contract tc, pc;
  tc.kind = kContractTeam; tc.buyer = to; tc.subject = w.manager_club; tc.player = p; tc.fee = tc.fee_first = 1000; tc.status_date = w.date;
  pc.kind = kContractPlayer; pc.buyer = to; pc.subject = p; pc.wage = 1000; pc.end = make_date(2025, 8, 31); pc.status_date = w.date;
  w.deals.queued.push_back({register_contract(w.deals.station, tc, 4), register_contract(w.deals.station, pc, 4)});
  run_due_user_deals(w, t, w.date, nullptr, &issues, &rng);
}

int main() {
  const char *data = std::getenv("PES_DATA"), *priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  std::ifstream in(std::string(priv) + "/probe98/edit98a_d1.bin", std::ios::binary);
  const std::vector<uint8_t> dump{std::istreambuf_iterator<char>(in), {}};
  if (dump.empty()) { std::printf("probe 98 dump missing: skipped\n"); return 77; }
  const MlTables t = platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  World start = platform::load_ml_world(dump);
  start.scene_active = true;
  for (World::Message& m : start.messages) message_clear(m);
  const uint32_t buyer = 0x1FC1E7;
  Xorshift128 seed;
  std::vector<std::string> issues;

  // Cut to twelve own players with the leave operation, which itself signs nobody (the day's callers do).
  while (true) {
    const auto& r = start.user_team()->roster;
    const auto own = std::count_if(r.begin(), r.end(), [&](uint32_t p) { return !on_loan(start.players[p]); });
    if (own <= 12) break;
    const auto it = std::find_if(r.begin(), r.end(), [&](uint32_t p) { return !on_loan(start.players[p]); });
    contract_expires(start, *it, size_t(start.user_team() - start.teams.data()), t.rating);
  }
  for (World::Message& m : start.messages) message_clear(m);
  const auto own_player = [&](const World& w) {
    const auto& r = w.user_team()->roster;
    return *std::find_if(r.begin(), r.end(), [&](uint32_t p) { return !on_loan(w.players[p]) && w.dev[p].f[0] != 0; });
  };

  {  // eleven left: nothing
    World w = start;
    Xorshift128 rng = seed;
    const uint32_t gone = own_player(w);
    sell(w, t, gone, buyer, rng, issues);
    CHECK(!in_club(w, gone) && w.players[gone].team0 == buyer);
    CHECK(count_messages(w, msg::kEmergencySigning) == 0 && count_messages(w, msg::kPlayerLeft) == 1);
    start = w;
    seed = rng;
    for (World::Message& m : start.messages) message_clear(m);
  }
  const uint32_t gone = own_player(start);
  const int group = group_of(start, gone);
  const std::optional<uint32_t> youth = best_of(start, t, group, 3), released = best_of(start, t, group, 2);
  CHECK(youth && released);
  if (!youth || !released) return 1;
  std::printf("group %d: youth %u (rating %d), released %u (rating %d)\n", group, *youth, offer_rating13(start, t, *youth), *released,
              offer_rating13(start, t, *released));

  World once;
  {  // ten left: the best youth player of the group signs today
    World w = start;
    Xorshift128 rng = seed;
    const uint32_t headcount = uint32_t(w.user_team()->roster.size());
    const int32_t budget = w.finance.transfer;
    issues.clear();
    sell(w, t, gone, buyer, rng, issues);
    CHECK(in_club(w, *youth) && w.user_team()->roster.size() == headcount);
    CHECK(w.players[*youth].team0 == w.manager_club && (w.players[*youth].w13c & 0xF) == 0 && w.players[*youth].contract_year > 2022);
    CHECK(w.players[*youth].wage == offer_wage(start, t, *youth, w.manager_club));
    CHECK(w.finance.transfer == budget);  // no fee (the sale's was taken when it was agreed)
    CHECK(count_messages(w, msg::kEmergencySigning) == 1 && count_messages(w, msg::kPlayerJoined) == 0 && count_messages(w, msg::kNewSigning) == 0);
    CHECK(count_messages(w, msg::kPlayerJoinedNote) == 1);
    CHECK(w.deals.offers[0].empty() && w.deals.queued.empty());
    for (const std::string& s : issues) CHECK(s.find("emergency") == std::string::npos);
    once = w;
    seed = rng;
  }
  {  // the next one leaves: another signing, no second notice
    World w = once;
    Xorshift128 rng = seed;
    const uint32_t next = own_player(w);
    const std::optional<uint32_t> want = best_of(w, t, group_of(w, next), 3);
    sell(w, t, next, buyer, rng, issues);
    CHECK(want && in_club(w, *want) && count_messages(w, msg::kEmergencySigning) == 1);
  }
  {  // talks about the best one closed: the second best
    World w = start;
    Xorshift128 rng;
    World::Message m = player_message(w, msg::kTalksClosed, *youth);
    post_message(w, m);  // w28 0: tracker list 0
    CHECK(negotiation_alive(w, 0, *youth) && !negotiation_alive(w, 1, *youth));
    const std::optional<uint32_t> second = best_of(w, t, group, 3, youth);
    CHECK(emergency_signing(w, t, gone, rng, issues) == std::nullopt);  // still eleven
    sell(w, t, gone, buyer, rng, issues);
    CHECK(second && in_club(w, *second) && !in_club(w, *youth));
  }
  {  // no youth player of the group: a released one, whose agent agrees at once
    World w = start;
    Xorshift128 rng = seed;
    for (uint32_t p = 0; p < w.players.size(); ++p)
      if ((w.players[p].w13c & 0xF) == 3 && group_of(w, p) == group) w.players[p].w13c |= 0x10;
    issues.clear();
    sell(w, t, gone, buyer, rng, issues);
    CHECK(in_club(w, *released));
    for (const std::string& s : issues) CHECK(s.find("emergency") == std::string::npos);
    // nobody at all: the notice alone
    World none = start;
    for (Player& p : none.players)
      if ((p.w13c & 0xF) == 3 || (p.w13c & 0xF) == 2) p.w13c |= 0x10;
    const size_t before = none.user_team()->roster.size();
    sell(none, t, gone, buyer, rng, issues);
    CHECK(none.user_team()->roster.size() == before - 1 && count_messages(none, msg::kEmergencySigning) == 1);
  }
  std::printf(fails ? "emergency_signing_test: %d failed\n" : "emergency_signing_test: ok\n", fails);
  return fails ? 1 : 0;
}
