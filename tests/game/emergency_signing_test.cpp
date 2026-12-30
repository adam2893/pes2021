// The emergency signing (S1D-6; UserClub_EmergencySigning 0x140EF8E30). No capture shows a club that is short, so there are two parts: the original's own
// code in the emulator on a club made short (original_signing), and the port's rule on the career of probe 98, where a user club cut down to eleven own
// players sells one: who is chosen, the deal that runs at once, the notices.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#include "ml/messages.h"
#include "ml/player_actions.h"
#include "ml/user_commands.h"
#include "ml/user_offer.h"
#include "ml/user_precheck.h"
#include "ml/world_diff.h"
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
static std::optional<uint32_t> best_of(const World& w, const DevelopmentTables& t, int group, uint32_t state, std::optional<uint32_t> without = {}) {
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

// The original on the memory image of 30 June 2022 (private-reference/s1e/emu/emergency.py): all but ten players of the manager's club are marked as loans,
// then the routine runs for one who has left. Leavers of every position group, with the youth players, with them in talks, and with nobody free.
static void original_signing(const std::string& dir, const MlTables& t) {
  std::ifstream in(dir + "em_r1_g_a.tsv.bin", std::ios::binary);
  const std::vector<uint8_t> base{std::istreambuf_iterator<char>(in), {}};
  struct Case { uint32_t leaver = 0; std::string kind; Xorshift128 rng, end; std::vector<std::pair<size_t, uint32_t>> before, after; };
  std::vector<Case> cases;
  std::ifstream f(dir + "em_r1_g_a.tsv");
  for (std::string line; std::getline(f, line);) {
    std::istringstream row(line);
    std::string what;
    size_t at = 0;
    uint32_t v = 0;
    row >> what;
    if (what == "S") { Case& c = cases.emplace_back(); row >> at >> c.leaver >> c.kind; for (uint32_t& x : c.rng.s) row >> x; }
    else if (what == "E") { for (uint32_t& x : cases.back().end.s) row >> x; }
    else if (row >> at >> v) (what == "W" ? cases.back().before : cases.back().after).push_back({at, v});
  }
  CHECK(cases.size() == 10 && base.size() > 0);
  if (base.empty()) return;
  const auto put = [](std::vector<uint8_t>& e, const std::vector<std::pair<size_t, uint32_t>>& words) {
    for (const auto& [at, v] : words) for (size_t b = 0; b < 4; ++b) e[at + b] = uint8_t(v >> 8 * b);
  };
  int equal = 0, youth = 0, released = 0, nobody = 0;
  std::vector<bool> groups(4);
  for (const Case& c : cases) {
    std::vector<uint8_t> e = base;
    put(e, c.before);
    World w = platform::load_ml_world(e);
    put(e, c.after);
    const World ref = platform::load_ml_world(e);
    Xorshift128 rng = c.rng;
    std::vector<std::string> issues;
    const std::optional<uint32_t> signed_on = emergency_signing(w, t, c.leaver, rng, issues);
    WorldDiff d = compare_worlds(ref, w);
    const bool fields = std::all_of(d.fields.begin(), d.fields.end(), [](const FieldStat& f) { return f.same(); });
    const bool meter = std::equal(w.squad_meter.rows.begin(), w.squad_meter.rows.end(), ref.squad_meter.rows.begin(), [](const auto& a, const auto& b) { return a.player == b.player && a.value == b.value; });
    // The original leaves three words of its notice, and the unused half word after a player's index, as they were on the stack.
    const auto written = [](std::vector<World::Message> ms) {
      for (World::Message& m : ms) if (m.id == msg::kEmergencySigning) m.w28 = m.w2a = m.w30 = 0, m.a &= ~0xFFFF0000ull;
      return ms;
    };
    const bool messages = written(w.messages) == written(ref.messages);
    // Every joining of a player reports the parts of the screens that are not ported.
    std::erase_if(issues, [](const std::string& i) { return i.starts_with("user join (0x10C0015)"); });
    const bool same = fields && meter && issues.empty() && rng.s == c.end.s && messages;
    equal += same;
    if (signed_on) { (c.kind == "youth" ? youth : released) += 1; CHECK(in_club(ref, *signed_on) && !in_club(platform::load_ml_world(base), *signed_on)); }
    else ++nobody;
    groups[size_t(group_of(w, c.leaver))] = true;
    std::printf("original signing, leaver %u (group %d, %s): player %d, %s\n", c.leaver, group_of(w, c.leaver), c.kind.c_str(), signed_on ? int(*signed_on) : -1, same ? "equal" : "DIFFERENT");
    if (!same) {
      std::printf("   fields %d meter %d messages %d generator %d\n", fields, meter, messages, rng.s == c.end.s);
      for (const FieldStat& f : d.fields) if (!f.same()) { std::printf("   %s: %zu of %zu equal\n", f.field.c_str(), f.equal, f.compared); for (const auto& x : f.examples) std::printf("      %s\n", x.substr(0, 250).c_str()); }
      for (const std::string& i : issues) std::printf("   %s\n", i.c_str());
    }
  }
  std::printf("original signing: %d of %zu cases equal (%d from the youth, %d released players, %d without a signing)\n", equal, cases.size(), youth, released, nobody);
  CHECK(equal == int(cases.size()) && youth > 0 && released > 0 && nobody > 0);
  CHECK(groups[0] && groups[1] && groups[2] && groups[3]);
}

int main() {
  const char *data = std::getenv("PES_DATA"), *priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  std::ifstream in(std::string(priv) + "/probe98/edit98a_d1.bin", std::ios::binary);
  const std::vector<uint8_t> dump{std::istreambuf_iterator<char>(in), {}};
  if (dump.empty()) { std::printf("probe 98 dump missing: skipped\n"); return 77; }
  const MlTables t = platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  original_signing(std::string(priv) + "/s1e/emu/", t);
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
    contract_expires(start, *it, size_t(start.user_team() - start.teams.data()), t.development.rating);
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
  const std::optional<uint32_t> youth = best_of(start, t.development, group, 3), released = best_of(start, t.development, group, 2);
  CHECK(youth && released);
  if (!youth || !released) return 1;
  std::printf("group %d: youth %u (rating %d), released %u (rating %d)\n", group, *youth, offer_rating13(start, t.development, *youth), *released,
              offer_rating13(start, t.development, *released));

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
    CHECK(w.players[*youth].wage == offer_wage(start, t.development, *youth, w.manager_club));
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
    const std::optional<uint32_t> want = best_of(w, t.development, group_of(w, next), 3);
    sell(w, t, next, buyer, rng, issues);
    CHECK(want && in_club(w, *want) && count_messages(w, msg::kEmergencySigning) == 1);
  }
  {  // talks about the best one closed: the second best
    World w = start;
    Xorshift128 rng;
    World::Message m = player_message(w, msg::kTalksClosed, *youth);
    post_message(w, m);  // w28 0: tracker list 0
    CHECK(negotiation_alive(w, 0, *youth) && !negotiation_alive(w, 1, *youth));
    const std::optional<uint32_t> second = best_of(w, t.development, group, 3, youth);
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
  {  // the same signing chosen by the manager in the youth player's menu: the day after, without a notice of an emergency
    World w = start;
    Xorshift128 rng = seed;
    using view::NegotiationList, view::PlayerAction;
    const auto command = view::action_command(w, PlayerAction::sign_youth, NegotiationList::youth, *youth);
    CHECK(command && command->id == kCmdSignYouth);
    World full = w;
    full.deals.lists[0].resize(kMostPurchases);
    CHECK(check_command(full, t, *command).precheck.code == 18);
    const size_t headcount = w.user_team()->roster.size();
    const int32_t salaries = wage_headroom(w);
    const ValidatedCommand v = run_validated_command(w, t, *command, nullptr, &rng);
    CHECK(v.kind == ValidatedCommand::Kind::Validated && v.report.result == CommandResult::Done && !v.report.executed);
    CHECK(!in_club(w, *youth) && w.deals.queued.size() == 1 && wage_headroom(w) == salaries - offer_wage(start, t.development, *youth, w.manager_club));
    const auto actions = view::player_actions(w, t, NegotiationList::youth, *youth);
    CHECK(actions && actions->transfer.empty());
    CHECK(run_validated_command(w, t, *command, nullptr, &rng).kind == ValidatedCommand::Kind::Rejected && w.deals.queued.size() == 1);
    CHECK(v.report.activation == date_from_day_number(day_number(w.date) + 1));
    run_due_user_deals(w, t, v.report.activation, nullptr, &issues, &rng);
    CHECK(in_club(w, *youth) && w.user_team()->roster.size() == headcount + 1 && (w.players[*youth].w13c & 0xF) == 0);
    CHECK(count_messages(w, msg::kEmergencySigning) == 0);
  }
  std::printf(fails ? "emergency_signing_test: %d failed\n" : "emergency_signing_test: ok\n", fails);
  return fails ? 1 : 0;
}
