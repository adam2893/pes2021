// A7 path I stage I2a-0 (docs/a7-path-i-criteria-2026-12-12.md 7.1a): the user club tracker's held contracts. Part A (no data): weak
// references, the station's apply step, the move handlers, save / load. Part B (PES_DATA / PES_PRIVATE): the setup pass on constructed
// careers (probe 64's club; probe 98's club against probe 98's station dump, ids 0..10 = the first squad entries). Exit 77 skips part B
// only when the data is missing (part A always runs).
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

#include "ml/user_entries.h"
#include "ml/user_offer.h"
#include "ml/user_tracker.h"
#include "ml/world_save.h"
#include "pc/construct_world.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"
#include "vfs/vfs.h"

using namespace pes;
using namespace pes::ml;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

namespace {

constexpr uint32_t kUser = 5u | 100u << 14, kOther = 7u | 200u << 14, kThird = 9u | 300u << 14;
const uint32_t kToday = make_date(2021, 3, 10);
uint32_t add_days(uint32_t d, int n) { return date_from_day_number(day_number(d) + n); }

Contract pc_of(uint32_t player, uint32_t end, int32_t value = 0, uint32_t status_date = make_date(2020, 7, 1)) {
  Contract c;
  c.kind = kContractPlayer;
  c.subject = player;
  c.buyer = kUser;
  c.end = end;
  c.offer_value = value;
  c.status_date = status_date;
  return c;
}
Contract tc_of(uint32_t player, uint32_t buyer, uint32_t seller, uint32_t loan_date) {
  Contract c;
  c.kind = kContractTeam;
  c.subject = seller;
  c.buyer = buyer;
  c.player = player;
  c.loan_date = loan_date;
  c.status_date = make_date(2020, 7, 1);
  return c;
}
ContractRef reg(UserDeals& d, Contract c, uint8_t status) { return reference(*find_contract(d.station, register_contract(d.station, std::move(c), status))); }
bool registered(const UserDeals& d, uint16_t id) { return find_contract(d.station, id) != nullptr; }

std::optional<uint32_t> fixed_window(const void* ctx, uint32_t) { return *static_cast<const uint32_t*>(ctx); }

void part_a() {
  {  // weak references: dead at once when unregistered, also after the id is reused
    UserDeals d;
    const ContractRef a = reg(d, pc_of(1, make_date(2023, 8, 31)), 5);
    CHECK(live(d.station, a) != nullptr);
    unregister_contract(d.station, a.id);
    CHECK(live(d.station, a) == nullptr);
    const ContractRef b = reg(d, pc_of(2, make_date(2023, 8, 31)), 5);
    CHECK(b.id == a.id && b.serial != a.serial);  // the free list hands the id out again
    CHECK(live(d.station, a) == nullptr && live(d.station, b) != nullptr);
    d.entries = {a, b};
    CHECK(find_entry(d, 1) == nullptr && find_entry(d, 2) == live(d.station, b));
  }
  {  // apply step, PlayerContracts (0x140F56C20)
    UserDeals d;
    d.entries_known = true;
    const ContractRef keep = reg(d, pc_of(1, kToday), 5);                     // entry end == today: kept
    const ContractRef past = reg(d, pc_of(2, add_days(kToday, -1)), 5);       // entry end before today: unregistered
    const ContractRef none = reg(d, pc_of(3, make_date(2024, 8, 31)), 5);     // no entry: unregistered
    const ContractRef later = reg(d, pc_of(4, make_date(2020, 1, 31), 0, add_days(kToday, 1)), 5);  // status date after today: kept
    const ContractRef ended = reg(d, pc_of(5, make_date(2024, 8, 31)), 7);    // status 7: unregistered
    d.entries = {keep, past, later, ended};
    station_daily_step(d, kToday);
    CHECK(live(d.station, keep) && !live(d.station, past) && !live(d.station, none) && live(d.station, later) && !live(d.station, ended));
    // the scan's unregistrations come after it, in scan order: the free list holds past, none, ended in that order
    CHECK(d.station.free_ids == (std::vector<uint16_t>{past.id, none.id, ended.id}));
  }
  {  // status 4 -> 5 on its date, then the apply step at once; entries unknown -> the apply step is skipped
    UserDeals d;
    d.entries_known = true;
    Contract c = pc_of(1, make_date(2024, 8, 31), 0, kToday);
    const ContractRef r4 = reg(d, c, 4);
    station_daily_step(d, add_days(kToday, -1));
    CHECK(live(d.station, r4)->status == 4);
    DealsReport rep;
    station_daily_step(d, kToday, nullptr, nullptr, &rep);
    CHECK(!live(d.station, r4) && rep.apply_requests.size() == 1);  // activated, no entry: unregistered by the apply step
    UserDeals u;  // entries unknown
    const ContractRef r5 = reg(u, pc_of(1, make_date(2020, 1, 31)), 5);
    station_daily_step(u, kToday);
    CHECK(live(u.station, r5) != nullptr);
  }
  {  // apply step, TeamContracts (0x140F56F30)
    UserDeals d;
    d.entries_known = true;
    const ContractRef transfer = reg(d, tc_of(1, kUser, kOther, kDateInvalid), 5);    // no loan date: unregistered
    const ContractRef held = reg(d, tc_of(2, kUser, kOther, kToday), 5);              // loaned in, loan date == today: kept
    const ContractRef out = reg(d, tc_of(3, kOther, kUser, add_days(kToday, -1)), 5); // loaned out, loan date passed: unregistered
    const ContractRef loose = reg(d, tc_of(4, kUser, kOther, make_date(2022, 6, 30)), 5);  // not held: unregistered
    Contract rs = tc_of(5, kUser, kOther, kDateInvalid);
    rs.resell = Contract::Resell{};
    const ContractRef resell = reg(d, rs, 5);  // a ResellOption: kept up to the window end after status date + 3 years
    d.loaned_in = {held};
    d.loaned_out = {out};
    uint32_t window = kToday;
    station_daily_step(d, kToday, fixed_window, &window);
    CHECK(!live(d.station, transfer) && live(d.station, held) && !live(d.station, out) && !live(d.station, loose) && live(d.station, resell));
    window = add_days(kToday, -1);
    station_daily_step(d, kToday, fixed_window, &window);
    CHECK(!live(d.station, resell));  // window passed, then no loan date: unregistered
    UserDeals e;  // no window answer: kept, the first unsupported boundary recorded
    e.entries_known = true;
    const ContractRef r = reg(e, rs, 5);
    station_daily_step(e, kToday);
    CHECK(live(e.station, r) && e.first_unsupported.set());
  }
  {  // 0x10C0016: the renewal replaces the entry (old status 7, unregistered the next day); a new player's deal is appended
    UserDeals d;
    d.entries_known = true;
    const ContractRef old = reg(d, pc_of(1, make_date(2021, 8, 31)), 5);
    const ContractRef other = reg(d, pc_of(2, make_date(2022, 8, 31)), 5);
    d.entries = {old, other};
    const ContractRef renewal = reg(d, pc_of(1, make_date(2024, 8, 31)), 4);
    on_deal_executed(d, renewal.id);
    CHECK(d.entries == (std::vector<ContractRef>{renewal, other}) && live(d.station, old)->status == 7);
    station_daily_step(d, kToday);
    CHECK(!live(d.station, old) && live(d.station, renewal));
    const ContractRef bought = reg(d, pc_of(3, make_date(2025, 8, 31)), 4);
    on_deal_executed(d, bought.id);
    CHECK(d.entries.size() == 3 && d.entries.back() == bought);
  }
  {  // 0x10C0015: sale (status 7, erased), departure (erased, unregistered), join (appended / replacing), loans out / in, returns
    UserDeals d;
    d.entries_known = true;
    const ContractRef e1 = reg(d, pc_of(1, make_date(2023, 8, 31)), 5), e2 = reg(d, pc_of(2, make_date(2023, 8, 31)), 5);
    d.entries = {e1, e2};
    const ContractRef sale = reg(d, pc_of(1, make_date(2024, 8, 31)), 4);
    on_user_move(d, kUser, {0, 1, kUser, kOther, sale.id});
    CHECK(d.entries == (std::vector<ContractRef>{e2}) && live(d.station, e1)->status == 7);
    on_user_move(d, kUser, {5, 2, kUser, 0xFFFFFFFFu});
    CHECK(d.entries.empty() && !registered(d, e2.id));
    const ContractRef join = reg(d, pc_of(3, make_date(2024, 8, 31)), 4);
    on_user_move(d, kUser, {0, 3, kOther, kUser, join.id});
    CHECK(d.entries == (std::vector<ContractRef>{join}));
    const ContractRef rejoin = reg(d, pc_of(3, make_date(2025, 8, 31)), 4);
    on_user_move(d, kUser, {0, 3, kOther, kUser, rejoin.id});
    CHECK(d.entries == (std::vector<ContractRef>{rejoin}) && live(d.station, join)->status == 7);
    // loans: the station's loan TeamContract with status 4 first, else 5 (buyer = to, seller = from)
    const ContractRef lo5 = reg(d, tc_of(4, kOther, kUser, make_date(2021, 6, 30)), 5);
    const ContractRef lo4 = reg(d, tc_of(4, kOther, kUser, make_date(2021, 6, 30)), 4);
    on_user_move(d, kUser, {1, 4, kUser, kOther});
    CHECK(d.loaned_out == (std::vector<ContractRef>{lo4}) && live(d.station, lo5));
    const ContractRef li = reg(d, tc_of(5, kUser, kThird, make_date(2021, 6, 30)), 5);
    on_user_move(d, kUser, {1, 5, kThird, kUser});
    CHECK(d.loaned_in == (std::vector<ContractRef>{li}));
    on_user_move(d, kUser, {2, 5, kUser, kThird});  // the loan-in returns to his owner: seller == to
    CHECK(d.loaned_in.empty());
    on_user_move(d, kUser, {2, 4, kOther, kUser});  // the loaned-out player back: his TeamContract's seller is the user club
    CHECK(d.loaned_out.empty());
  }
  {  // 0x10C0017: the buy-out to the user club and from it
    UserDeals d;
    d.entries_known = true;
    const ContractRef li = reg(d, tc_of(1, kUser, kOther, make_date(2021, 6, 30)), 5);
    d.loaned_in = {li};
    const ContractRef pc = reg(d, pc_of(1, make_date(2024, 8, 31)), 4);
    on_buyout_move(d, kUser, {3, 1, kOther, kUser, pc.id});
    CHECK(d.loaned_in.empty() && live(d.station, li)->status == 7 && d.entries == (std::vector<ContractRef>{pc}));
    const ContractRef lo = reg(d, tc_of(2, kOther, kUser, make_date(2021, 6, 30)), 5);
    const ContractRef e2 = reg(d, pc_of(2, make_date(2023, 8, 31)), 5);
    d.loaned_out = {lo};
    d.entries.push_back(e2);
    on_buyout_move(d, kUser, {3, 2, kUser, kOther});
    CHECK(d.loaned_out.empty() && live(d.station, lo)->status == 7 && live(d.station, e2)->status == 7 && d.entries.size() == 1);
  }
  {  // the setup pass's loan branches (no real career has a user loan at creation): squad order, loaned-in TC, loaned-out TC + PC
    World w;
    w.teams.resize(2);
    w.teams[0].handle = kUser;
    w.teams[0].user = true;
    w.teams[0].kind = 1;
    w.teams[1].handle = kOther;
    w.teams[1].kind = 1;
    w.players.resize(4);
    for (auto& p : w.players) { p.contract_year = 2023; p.contract_month = 8; p.wage = 50; }
    w.players[0].team0 = kUser;
    w.players[1].team0 = kUser;  // loaned in from kOther
    w.players[1].f14a = 1;
    w.players[1].loan_owner = kOther;
    w.players[1].loan_end = make_date(2021, 6, 30);
    w.players[2].team0 = kOther;  // loaned out to kOther
    w.players[2].f14a = 1;
    w.players[2].loan_owner = kUser;
    w.players[2].loan_end = make_date(2021, 6, 30);
    w.players[3].team0 = kUser;
    w.teams[0].roster = {3, 1, 0};
    const std::vector<uint32_t> r168 = {make_date(2020, 7, 1), make_date(2020, 7, 1), make_date(2020, 1, 1), make_date(2020, 7, 1)};
    std::vector<std::string> issues;
    create_setup_entries(w, MlTables{}, r168, &issues);
    CHECK(issues.empty() && w.deals.entries_known);
    const auto& d = w.deals;
    // post order: entry 3, TC (1), entry 0, then TC (2), entry 2 -> ids 0..4
    CHECK(d.station.contracts.size() == 5 && d.entries.size() == 3 && d.loaned_in.size() == 1 && d.loaned_out.size() == 1);
    if (d.station.contracts.size() == 5) {
      CHECK(live(d.station, d.entries[0])->subject == 3 && d.entries[0].id == 0);
      const Contract* li = live(d.station, d.loaned_in[0]);
      CHECK(li && li->id == 1 && li->buyer == kUser && li->subject == kOther && li->player == 1 && li->loan_date == make_date(2021, 6, 30));
      CHECK(live(d.station, d.entries[1])->subject == 0 && d.entries[1].id == 2);
      const Contract* lo = live(d.station, d.loaned_out[0]);
      CHECK(lo && lo->id == 3 && lo->buyer == kOther && lo->subject == kUser && lo->player == 2 && lo->status_date == make_date(2020, 1, 1));
      const Contract* e2 = live(d.station, d.entries[2]);
      CHECK(e2 && e2->id == 4 && e2->subject == 2 && e2->end == make_date(2023, 8, 31) && e2->status == 5 && e2->offer_value == 0);
    }
  }
  {  // save / load (v25) keeps the references, the serials and entries_known
    World w;
    w.deals.entries_known = true;
    const ContractRef a = reg(w.deals, pc_of(1, make_date(2023, 8, 31), 1234), 5);
    const ContractRef t = reg(w.deals, tc_of(2, kUser, kOther, make_date(2021, 6, 30)), 5);
    w.deals.entries = {a};
    w.deals.loaned_in = {t};
    const World x = load_world(save_career(w)).world;
    CHECK(x.deals.entries_known && x.deals.entries == w.deals.entries && x.deals.loaned_in == w.deals.loaned_in);
    CHECK(x.deals.station.next_serial == w.deals.station.next_serial && find_entry(x.deals, 1) && find_entry(x.deals, 1)->offer_value == 1234);
  }
}

std::vector<uint8_t> read(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}

// Criterion 1 on one constructed career: entries = the user squad not on loan in roster order, then the loaned-out players' entries
// after their TeamContracts; ids in post order from 0; status 5; offer value = OfferValue when bit 30 is set, else 0.
void check_setup(const World& w, const MlTables& t, const char* name) {
  const Team* u = w.user_team();
  CHECK(u && w.deals.entries_known);
  if (!u) return;
  std::vector<uint32_t> want_entries, want_in;
  for (uint32_t i : u->roster) (on_loan(w.players[i]) ? want_in : want_entries).push_back(i);
  std::vector<uint32_t> want_out;
  for (uint32_t i = 0; i < w.players.size(); ++i) {
    const Player& p = w.players[i];
    if (on_loan(p) && p.team0 != u->handle && p.loan_owner == u->handle) { want_out.push_back(i); want_entries.push_back(i); }
  }
  std::vector<uint32_t> got;
  size_t values = 0, ids_ok = 0;
  for (ContractRef r : w.deals.entries) {
    const Contract* c = live(w.deals.station, r);
    CHECK(c && c->status == 5 && c->buyer == u->handle);
    if (!c) continue;
    got.push_back(uint32_t(c->subject));
    const Player& p = w.players[uint32_t(c->subject)];
    values += c->offer_value == (has_offer_value_flag(p) ? offer_value(w, t, uint32_t(c->subject), u->handle) : 0);
  }
  CHECK(got == want_entries && values == got.size());
  CHECK(w.deals.loaned_in.size() == want_in.size() && w.deals.loaned_out.size() == want_out.size());
  for (size_t k = 0; k < w.deals.station.contracts.size(); ++k) ids_ok += w.deals.station.contracts[k].id == k;
  CHECK(ids_ok == w.deals.station.contracts.size());
  std::printf("%s: %zu entries (%zu loaned out), %zu loaned in, %zu contracts, offer values %zu / %zu\n", name, w.deals.entries.size(),
              want_out.size(), w.deals.loaned_in.size(), w.deals.station.contracts.size(), values, got.size());
}

int part_b() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: part B skipped\n"); return 77; }
  const auto e64 = read(std::string(priv) + "/probe64/edit64_a.bin"), e98 = read(std::string(priv) + "/probe98/edit98a_d1.bin");
  if (e64.empty() || e98.empty()) { std::printf("probe 64 / 98 dumps missing: part B skipped\n"); return 77; }
  vfs::Vfs v;
  v.mount_game(data);
  const std::string exe = std::string(data) + "/../PES2021.exe";
  const MlTables t = platform::read_ml_tables(exe);
  {
    const World a = platform::load_ml_world(e64);
    const auto c = platform::construct_world(v, exe, a.user_team()->handle >> 14, 0x13A31A65u, a);
    check_setup(c.world, t, "probe 64 club");
  }
  {  // probe 98's club (2022 dump; its station's ids 0..10 are status-5 entries for these players, private-reference/t7/a7/s122_p98_station.txt)
    const World a = platform::load_ml_world(e98);
    const auto c = platform::construct_world(v, exe, a.user_team()->handle >> 14, 0x13A31A65u, a);
    check_setup(c.world, t, "probe 98 club");
    // probe 98's station on 29/8/2022 (run98a.log, B98 SC/SCP; private-reference/t7/a7/s122_p98_station.txt): the status-5 PlayerContracts
    // with ids 0..4, 8, 9 still carry the creation contract (end 2024 = the remap's, no renewal): player, end, wage and offer value of
    // each must equal the setup pass's entry with the same id. Ids 5, 6, 7, 10 were renewed (ends 2026 / 2027, other values) and are
    // not compared. Runtime evidence for the roster order, the post order of the ids and the offer value's inputs.
    struct P98 { uint16_t id; uint32_t player, end; int32_t wage, value; };
    const P98 p98[] = {{0, 0x126, 0x1F0807E8, 0x2E48E, 0xC31E0}, {1, 0x127, 0x1F0807E8, 0x96F6, 0x5B9A0}, {2, 0x128, 0x1F0807E7, 0x34658, 0x103C40},
                       {3, 0x129, 0x1F0807E8, 0x17E7E, 0x13F0AF}, {4, 0x12A, 0x1F0807E8, 0xBDB6, 0xB0900}, {8, 0x12E, 0x1F0807E7, 0x25C68, 0x145320},
                       {9, 0x12F, 0x1F0807E7, 0x2E01A, 0x145320}};
    size_t same = 0;
    for (const P98& x : p98) {
      const Contract* k = find_contract(c.world.deals.station, x.id);
      const bool eq = k && k->kind == kContractPlayer && uint32_t(k->subject) == x.player && k->end == x.end && k->wage == x.wage && k->offer_value == x.value;
      if (!eq && k) std::printf("  id %u: player %#x end %#x wage %#x value %#x (dump %#x %#x %#x %#x)\n", x.id, unsigned(k->subject), k->end, unsigned(k->wage),
                                unsigned(k->offer_value), x.player, x.end, unsigned(x.wage), unsigned(x.value));
      same += eq;
    }
    CHECK(same == std::size(p98));
    std::printf("probe 98 club: %zu of %zu unchanged dump contracts equal the setup pass's (id, player, end, wage, offer value)\n", same, std::size(p98));
  }
  return 0;
}

}  // namespace

int main() {
  part_a();
  const int b = part_b();
  if (fails) { std::printf("user_entries_test: FAILED (%d)\n", fails); return 1; }
  std::printf("user_entries_test: ok%s\n", b == 77 ? " (part B skipped)" : "");
  return 0;
}
