// Session 132: the CPU player search and the user club's outstanding deals (FINDINGS "Session 132"; private-reference/ia2b/ro132/notes.md).
// The game's search does not hand out a player of the user's offer table (PlayerSearch_Index_Refresh -> FUN_140F993A0 -> MarkUsed) or of a
// deal in TransferManager's mode-0 queue (PlayerSearch_Index_Rebuild -> FUN_140F97E80 -> Include). Checked here:
//   pure: ml::queued_deal_players / ml::offer_table_players on hand-made deals;
//   model: transfer::Player::search_excluded is skipped exactly like on_loan (same deals, same draws);
//   on the probe 98 dump (29 August 2022, preseason day 240), with targets the CPU model moves on that day when nothing is reserved:
//     1. CPU permanent transfer during an outstanding user purchase (offer submitted, unanswered);
//     2. CPU loan during an outstanding user loan offer;
//     3. an agreed user deal waiting in the mode-0 queue (state as SdComponent_PostDeal_B leaves it: status 4, entry cleared);
//     4. positive control: an outstanding offer for a player the CPU does not pick leaves the CPU day unchanged (deals and draws).
//   Each scenario checks squad membership, ownership fields, the user contracts and negotiation, the user finances and RNG consumption;
//   the agents' search (scout::search_pool) checks the same exclusions on the index.
// Needs PES_DATA and PES_PRIVATE for the dump part (skips with 77 after the pure part).
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "ml/ml_day_internal.h"
#include "ml/user_commands.h"
#include "ml/user_offer.h"
#include "ml/user_tracker.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"
#include "scout/player_search.h"
#include "transfer/transfer_model.h"

using namespace pes;
using namespace pes::ml;
using pes::competition::Xorshift128;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}
static Xorshift128 seeded() {
  Xorshift128 r;
  r.s = {123456789u, 362436069u, 521288629u, 88675123u};
  return r;
}
static std::vector<int> holders(const World& w, uint32_t p) {  // club teams whose roster holds p
  std::vector<int> out;
  for (size_t k = 0; k < w.teams.size(); ++k)
    if (is_club_team(w.teams[k]))
      for (uint32_t i : w.teams[k].roster) if (i == p) out.push_back(int(k));
  return out;
}
struct Owner { std::vector<int> clubs; uint32_t team0, loan_owner, loan_end, f14a; int cy, cm; };
static Owner owner(const World& w, uint32_t p) {
  const Player& q = w.players[p];
  return {holders(w, p), q.team0, q.loan_owner, q.loan_end, q.f14a, q.contract_year, q.contract_month};
}
static bool same(const Owner& a, const Owner& b) {
  return a.clubs == b.clubs && a.team0 == b.team0 && a.loan_owner == b.loan_owner && a.loan_end == b.loan_end && a.cy == b.cy && a.cm == b.cm &&
         (a.f14a & 1) == (b.f14a & 1);
}
struct UserState { std::vector<std::pair<uint16_t, uint8_t>> status; size_t list0 = 0, queued = 0; std::vector<uint32_t> offers; int32_t transfer, wage_commit, last_fee; };
static UserState user_state(const World& w) {
  UserState s;
  for (const Contract& c : w.deals.station.contracts) s.status.push_back({c.id, c.status});
  for (const TrackerSlot& sl : w.deals.lists[0]) s.list0 += sl.negotiations.size();
  s.queued = w.deals.queued.size();
  s.offers = offer_table_players(w.deals);
  s.transfer = w.finance.transfer;
  s.wage_commit = w.finance.wage_commit;
  s.last_fee = w.finance.last_fee;
  return s;
}
static bool same(const UserState& a, const UserState& b) {
  return a.status == b.status && a.list0 == b.list0 && a.queued == b.queued && a.offers == b.offers && a.transfer == b.transfer &&
         a.wage_commit == b.wage_commit && a.last_fee == b.last_fee;
}

int main() {
  // ---- pure: the two lists ----
  {
    UserDeals d;
    Contract pc1; pc1.kind = kContractPlayer; pc1.subject = 5;
    Contract pc2; pc2.kind = kContractPlayer; pc2.subject = 6;
    Contract tc; tc.kind = kContractTeam; tc.player = 7; tc.members = {9, 11};
    Contract pc3; pc3.kind = kContractPlayer; pc3.subject = 3;
    Contract pc4; pc4.kind = kContractPlayer; pc4.subject = 4;
    const uint16_t a = register_contract(d.station, pc1, 4), b = register_contract(d.station, tc, 4), c = register_contract(d.station, pc2, 4);
    const uint16_t e = register_contract(d.station, pc3, 4), f = register_contract(d.station, pc4, 4);
    d.queued = {{a, b, c}, {e, f}, {0x7777}};  // the first TeamContract wins; else the last PlayerContract; a dead id is skipped
    CHECK((queued_deal_players(d) == std::vector<uint32_t>{7, 9, 11, 4}));
    // queued_deal_of (sub_140F16C50 / 0x140F114A0): the first deal with a live contract of the player: a PlayerContract's subject or a
    // TeamContract's player, not its exchange members; none -> nullptr.
    CHECK(queued_deal_of(d, 6) == &d.queued[0] && queued_deal_of(d, 7) == &d.queued[0] && queued_deal_of(d, 3) == &d.queued[1]);
    CHECK(queued_deal_of(d, 9) == nullptr && queued_deal_of(d, 8) == nullptr);
    d.queued.clear();
    CHECK(queued_deal_players(d).empty());
    d.offers[1] = OfferEntry{uint64_t(42) | uint64_t(0x1234) << 32, 100, 0};
    d.offers[3] = OfferEntry{uint64_t(17) | uint64_t(0x99) << 32, 0, 1};
    CHECK((offer_table_players(d) == std::vector<uint32_t>{42, 17}));
  }

  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: pure checks only, %d failures; skipped\n", fails); return fails ? 1 : 77; }
  const auto d98 = slurp(std::string(priv) + "/probe98/edit98a_d1.bin");
  if (d98.empty()) { std::printf("probe 98 dump missing: skipped\n"); return fails ? 1 : 77; }
  const MlTables t = platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  if (!t.complete()) { std::printf("tables missing: skipped\n"); return fails ? 1 : 77; }
  const World base = [&] {
    World w = platform::load_ml_world(d98);
    w.scout.emplace();  // empty scout records (UserOffer_IsScoutedPlayer reads them), as user_answer_test does
    return w;
  }();
  CHECK(base.date == make_date(2022, 8, 29) && base.manager_club != 0xFFFFFFFFu);
  const int kDay = 240;  // 29 August (1 July = 181)

  // ---- the control day: who the CPU model moves when nothing is reserved ----
  World w0 = base;
  Xorshift128 r0 = seeded();
  run_preseason_day(w0, t.development, kDay, r0);
  std::vector<uint32_t> perms, loans;
  for (uint32_t p = 0; p < base.players.size(); ++p) {
    const std::vector<int> before = holders(base, p), after = holders(w0, p);
    if (before.size() != 1 || after.size() != 1 || before == after || base.players[p].loan_end) continue;
    (w0.players[p].loan_end ? loans : perms).push_back(p);
  }
  std::printf("control day: %zu permanent moves and %zu loans of club players\n", perms.size(), loans.size());
  CHECK(!perms.empty() && !loans.empty());

  // ---- model: search_excluded is skipped exactly like on_loan ----
  if (!perms.empty()) {
    transfer::World tw = detail::transfer_world(base.development, t.development), ta = tw, tb = tw;
    for (auto& c : ta.clubs) for (auto& q : c.squad) if (q.id == perms[0]) q.search_excluded = true;
    for (auto& c : tb.clubs) for (auto& q : c.squad) if (q.id == perms[0]) q.on_loan = true;
    Xorshift128 ga = seeded(), gb = seeded();
    const auto da = transfer::run_preseason_day(ta, kDay, ga), db = transfer::run_preseason_day(tb, kDay, gb);
    CHECK(da.size() == db.size() && ga.s == gb.s);
    for (size_t i = 0; i < std::min(da.size(), db.size()); ++i) CHECK(da[i].player == db[i].player && da[i].to == db[i].to && da[i].kind == db[i].kind);
    for (const auto& d : da) CHECK(d.player != perms[0]);
  }

  // Submits a user offer (0xB transfer or 0xC loan) for p from his club; returns false (and leaves w as it was) when the command is refused.
  auto offer = [&](World& w, uint32_t p, int cmd_id) {
    UserCommand cmd;
    cmd.id = cmd_id;
    cmd.player = p;
    cmd.player_id = w.players[p].id30;
    cmd.buyer = w.manager_club;
    cmd.seller = w.players[p].team0;
    Xorshift128 r = seeded();
    World keep = w;
    const CommandReport rep = run_user_command(w, t, cmd, nullptr, &r);
    if (rep.result != CommandResult::Done) {
      std::printf("  offer %#x refused:", p);
      for (const auto& is : rep.issues) std::printf(" [%s]", is.c_str());
      std::printf("\n");
      w = std::move(keep);
      return false;
    }
    return true;
  };
  // The CPU day on w with the control seed; checks the target keeps his club and the user state, and the agents' search skips him.
  auto reserved_day = [&](World& w, uint32_t p, const char* what) {
    const Owner o = owner(w, p);
    const UserState u = user_state(w);
    Xorshift128 r = seeded();
    run_preseason_day(w, t.development, kDay, r);
    CHECK(same(owner(w, p), o));
    CHECK(holders(w, p).size() == 1);
    CHECK(same(user_state(w), u));
    // the agents' search: the target is in the control pool of some non-drawing kind, and never in the reserved world's
    std::array<int8_t, 13> lo, hi;
    lo.fill(40);
    hi.fill(110);
    bool seen = false;
    for (uint32_t kind = 1; kind < 8; ++kind) {
      Xorshift128 a = seeded(), b = seeded();
      const auto pc = scout::search_pool(base, t, a, base.manager_club, kind, lo, hi);
      const auto pr = scout::search_pool(w, t, b, base.manager_club, kind, lo, hi);
      seen = seen || std::find(pc.begin(), pc.end(), p) != pc.end();
      CHECK(std::find(pr.begin(), pr.end(), p) == pr.end());
      CHECK(a.s == b.s);  // kinds 1..7 draw nothing
    }
    std::printf("%s: player %#x kept at club %d; in a control search pool: %s\n", what, p, o.clubs.empty() ? -1 : o.clubs[0], seen ? "yes" : "no");
  };

  // ---- 1. CPU permanent transfer during an outstanding user purchase ----
  bool done1 = false;
  for (uint32_t p : perms) {
    World w = base;
    if (!offer(w, p, kCmdOfferTransfer)) continue;
    CHECK((offer_table_players(w.deals) == std::vector<uint32_t>{p}));
    reserved_day(w, p, "1. outstanding purchase");
    done1 = true;
    break;
  }
  CHECK(done1);

  // ---- 2. CPU loan during an outstanding user loan offer ----
  bool done2 = false;
  for (uint32_t p : loans) {
    World w = base;
    if (!offer(w, p, kCmdOfferLoan)) continue;
    CHECK((offer_table_players(w.deals) == std::vector<uint32_t>{p}));
    reserved_day(w, p, "2. outstanding loan");
    done2 = true;
    break;
  }
  CHECK(done2);

  // ---- 3. an agreed deal not yet executed: status 4 with a later activation date, in the mode-0 queue, offer entry cleared ----
  bool done3 = false;
  for (uint32_t p : perms) {
    World w = base;
    if (!offer(w, p, kCmdOfferTransfer)) continue;
    std::vector<uint16_t> deal;
    for (const TrackerSlot& sl : w.deals.lists[0])
      for (const Negotiation& n : sl.negotiations)
        for (Contract& c : w.deals.station.contracts)
          if (!n.rounds.empty() && c.id == n.rounds.back().contract) { c.status = 4; c.status_date = make_date(2022, 8, 31); deal.push_back(c.id); }
    clear_offer_entry(w.deals, p);
    w.deals.queued.push_back(deal);
    CHECK(offer_table_players(w.deals).empty() && (queued_deal_players(w.deals) == std::vector<uint32_t>{p}));
    reserved_day(w, p, "3. agreed, queued");
    done3 = true;
    break;
  }
  CHECK(done3);

  // ---- 4. positive control, unchanged ownership: the reserved CPU day leaves the target at his club, then the agreed deal executes on its
  //         activation date (TransferManager_RunDueDeals): the player is in the user squad only, owned by it, the queue empty ----
  bool done4 = false;
  for (uint32_t p : perms) {
    World w = base;
    if (!offer(w, p, kCmdOfferTransfer)) continue;
    const uint32_t seller = w.players[p].team0;
    const uint32_t act = make_date(2022, 8, 30);
    std::vector<uint16_t> deal;
    int32_t fee = 0;
    for (const TrackerSlot& sl : w.deals.lists[0])
      for (const Negotiation& n : sl.negotiations)
        for (Contract& c : w.deals.station.contracts)
          if (!n.rounds.empty() && c.id == n.rounds.back().contract) {
            c.status = 4; c.status_date = act; deal.push_back(c.id);
            if (c.kind == kContractTeam) fee = c.fee;
          }
    clear_offer_entry(w.deals, p);
    w.deals.queued.push_back(deal);
    Xorshift128 r = seeded();
    run_preseason_day(w, t.development, kDay, r);
    CHECK(holders(w, p) == holders(base, p));
    const int32_t money0 = w.finance.transfer;
    std::vector<std::string> issues;
    Xorshift128 rx = seeded();
    run_due_user_deals(w, t, act, nullptr, &issues, &rx);
    for (const auto& s : issues) std::printf("  execution issue: %s\n", s.c_str());
    const Team* user = w.team_of(w.manager_club);
    CHECK(user && (holders(w, p) == std::vector<int>{int(user - w.teams.data())}));
    CHECK(w.players[p].team0 == w.manager_club && w.players[p].loan_owner == seller && w.players[p].loan_end == 0);
    CHECK(w.deals.queued.empty());
    std::printf("4. control: %#x from club %u executed into the user squad; fee %d, transfer budget %d -> %d\n", p, seller >> 14, fee, money0,
                w.finance.transfer);
    done4 = true;
    break;
  }
  CHECK(done4);

  std::printf("%d failures\n", fails);
  return fails ? 1 : 0;
}
