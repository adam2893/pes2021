// A7 path U1, criterion U1-6: the probe 100 run A offers (2026-12-10, private-reference/probe100/out/run100a.log, dumps 1 to 5 after
// each UserClubTracker_SubmitDraft) against the port on the run A EditData dump taken at the first draft (edit100a_d1.bin, 29 August
// 2022). The five submitted offers, in game order, on one World:
//   1. transfer, Davies 0x36E7 from 0x1FC1E7 (the scouted player of probe 98: table flag 1)
//   2. transfer, record 0xB6 from 0x2C4006            3. loan command 0xC (builder kind 2), record 0xB8 from 0x2C4006
//   4. loan command 0xD (builder kind 1), record 0xC5  5. transfer, record 0x1BAD from 0x442C0F8 (a draft for 0x1BA6 was built
//      first and never submitted: a draft takes no station id, so it is not replayed)
// Captured per offer: the TeamContract fee (+0xC and +0x10), the PlayerContract end / wage / offer value (transfers), the station ids
// and the five-entry table {ref, cap, flag}. Loans: the buy-out option's PlayerContract and the TeamContract loan date are not in the
// dump (the macro prints payload +0..+0x10). Needs PES_DATA and PES_PRIVATE (skips with 77).
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "ml/career_values.h"
#include "ml/user_commands.h"
#include "ml/user_offer.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

using namespace pes;
using namespace pes::ml;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}

struct Want {
  int cmd;
  uint32_t player, seller;
  int32_t fee;
  std::vector<uint16_t> ids;  // the game's station ids in draft order (live station; the count is compared)
  int32_t wage, value;         // PlayerContract (transfers; 0 for loans: not captured)
  int32_t cap;
  uint8_t flag;
};

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  const auto dump = slurp(std::string(priv) + "/probe100/out/edit100a_d1.bin");
  if (dump.empty()) { std::printf("probe 100 dump missing: skipped\n"); return 77; }
  const MlTables t = platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  World w = platform::load_ml_world(dump);
  CHECK(w.date == make_date(2022, 8, 29));
  // The scout records are not in EditData; the table's flag says which player was scouted (Davies only).
  w.scout.emplace();
  w.scout->records[0].slots[0].ref = uint64_t(0x36E7) | uint64_t(w.players[0x36E7].id30) << 32;

  const std::vector<Want> want = {
      {kCmdOfferTransfer, 0x36E7, 0x1FC1E7, 338470, {0x20, 0x21}, 43817, 657599, 657599, 1},
      {kCmdOfferTransfer, 0xB6, 0x2C4006, 103602, {0x22, 0x25}, 5231, 115114, 115114, 0},
      {kCmdOfferLoan, 0xB8, 0x2C4006, 26322, {0x26}, 0, 0, 115818, 0},
      {kCmdOfferShortLoan, 0xC5, 0x2C4006, 2827, {0x2A}, 0, 0, 14986, 0},
      {kCmdOfferTransfer, 0x1BAD, 0x442C0F8, 5647, {0x2C, 0x2D}, 1055, 6211, 7905, 0},
  };
  for (size_t k = 0; k < want.size(); ++k) {
    const Want& x = want[k];
    UserCommand c;
    c.id = x.cmd;
    c.player = x.player;
    c.player_id = w.players[x.player].id30;
    c.buyer = w.manager_club;
    c.seller = x.seller;
    DealsReport r;
    const CommandReport rep = run_user_command(w, t, c, &r);
    for (const auto& s : rep.issues) std::printf("  offer %zu issue: %s\n", k + 1, s.c_str());
    const Contract* tc = nullptr;
    const Contract* pc = nullptr;
    for (uint16_t id : rep.contracts)
      if (const Contract* ct = find_contract(w.deals.station, id)) (ct->kind == kContractTeam ? tc : pc) = ct;
    std::printf("offer %zu player %x: ids", k + 1, x.player);
    for (uint16_t id : rep.contracts) std::printf(" %02x", id);
    std::printf(" | fee %d/%d want %d", tc ? tc->fee_first : -1, tc ? tc->fee : -1, x.fee);
    if (pc) std::printf(" | end %08x wage %d value %d want %d / %d", pc->end, pc->wage, pc->offer_value, x.wage, x.value);
    const OfferEntry& e = w.deals.offers[k];
    std::printf(" | table %llx cap %d flag %u want cap %d flag %u\n", (unsigned long long)e.ref, e.cap, e.scouted, x.cap, x.flag);
    CHECK(rep.result == CommandResult::Done);
    // The dump holds no station (ids restart from 0 here): the number of ids and the slot's negotiations are compared.
    CHECK(rep.contracts.size() == x.ids.size() && !w.deals.lists[0].empty() && w.deals.lists[0].back().negotiations.size() == x.ids.size());
    CHECK(tc && tc->fee == x.fee && tc->fee_first == x.fee);
    if (x.wage) CHECK(pc && pc->end == make_date(2023, 8, 31) && pc->wage == x.wage && pc->offer_value == x.value);
    CHECK(e.ref == (uint64_t(x.player) | uint64_t(w.players[x.player].id30) << 32) && e.cap == x.cap && e.scouted == x.flag);
  }
  // OfferValue components for every offered player (diagnostic: value = int(v * (1 + d / 100) * m)).
  {
    const World w0 = platform::load_ml_world(dump);
    for (const Want& x : want) {
      const int32_t v = record_value(w0, t.development.rating, x.player);
      const int db = offer_value_bonus(w0, t, x.player, w0.manager_club), ds = offer_value_bonus(w0, t, x.player, x.seller);
      const int32_t vb = offer_value(w0, t, x.player, w0.manager_club), vs = offer_value(w0, t, x.player, x.seller);
      std::printf("terms %x: w13c %08x morale %u age %d\n", x.player, w0.players[x.player].w13c, w0.players[x.player].w13c >> 18 & 0x7F,
                  w0.players[x.player].age);
      std::printf("components %x: v %d age %d d buyer %d seller %d -> value buyer %d seller %d; m buyer %.4f seller %.4f\n", x.player, v,
                  w0.players[x.player].age, db, ds, vb, vs, double(vb) / (v * (1 + db / 100.0)), double(vs) / (v * (1 + ds / 100.0)));
    }
  }
  std::printf(fails ?"user_offer_p100_test: FAILED (%d)\n" : "user_offer_p100_test: ok\n", fails);
  return fails ? 1 : 0;
}
