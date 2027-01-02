// The sports director's comments (ml/director_comments.h): which of them a page shows, and what the original wrote in one career: the page of each of the
// manager's 37 players on 21 August 2023, that of the renewal of 35 and that of an offer for 22 others (read off the lab copy of the game, 1 January 2027; 22 players
// had a bid of another club).
// The capture has no list of talks, so the bids and the release fees of the contracts are put in as the pages show them.
// The part with the capture skips (77) without PES_DATA / PES_PRIVATE.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

#include "ml/director_comments.h"
#include "ml/general_settings.h"
#include "ml/offer_sheet.h"
#include "ml/played_match.h"
#include "ml/user_commands.h"
#include "ml/user_entries.h"
#include "ml/user_incoming.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

using namespace pes::ml;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

namespace {

constexpr uint32_t kBid = 17891510, kLeeway = 17891475, kPromising = 17891472, kEnds = 17891463, kRenewSoon = 17891547;
constexpr uint32_t kSatisfied = 17891780, kExpects = 17891781, kBetterClub = 17891785, kYourTerms = 17891804;
constexpr uint32_t kNobody = 0xFFFFFFFFu;

struct Seen { uint32_t player; int32_t release; uint32_t buyer; int32_t fee; uint32_t says, renewal; };
constexpr Seen kSeen[] = {   // release fee and fee in hundreds of euros; what follows the bid, or the only line; 0: not looked at
  {2172, 102213, 0x0020c1a5, 59587, kLeeway, 0},          {336, 498807, 0x0418800e, 277591, kLeeway, kSatisfied},
  {1491, 609052, 0x0019c00a, 429392, kLeeway, kSatisfied},  {343, 2544640, 0x001c804a, 1484228, kLeeway, kSatisfied},
  {1304, 29872, 0x005b802f, 13407, kLeeway, kExpects},      {346, 172106, 0x00354040, 72507, kLeeway, kSatisfied},
  {337, 457146, 0x001e401f, 297419, kLeeway, kSatisfied},   {335, 91575, 0x0138007c, 45967, kLeeway, kSatisfied},
  {341, 0, 0x00408029, 58152, kLeeway, kSatisfied},         {7712, 4775, 0x0222c10e, 2300, kLeeway, kExpects},
  {358, 167155, 0x026cc0ba, 70392, kLeeway, kExpects},      {338, 322258, 0x00424035, 140211, kLeeway, kSatisfied},
  {359, 87429, 0x028c80f7, 35518, kLeeway, kExpects},       {1673, 83714, 0x01304156, 49605, kPromising, kExpects},
  {1341, 78768, 0x001b8037, 49530, kLeeway, kExpects},      {697, 117395, 0x002c8007, 56726, kLeeway, kExpects},
  {549, 182289, 0x03f9c0f1, 134561, kLeeway, kExpects},     {9568, 34061, 0x006140fc, 26538, kLeeway, kExpects},
  {2403, 16502, 0x003c8052, 6685, kLeeway, kExpects},       {342, 621839, 0x0051c020, 322044, kLeeway, kSatisfied},
  {1580, 139934, 0x001e801d, 107852, kLeeway, kExpects},    {3926, 257335, 0x00364046, 178883, kLeeway, kExpects},
  {347, 1012241, kNobody, 0, kEnds, kSatisfied},            {349, 0, kNobody, 0, kRenewSoon, kSatisfied},
  {350, 349372, kNobody, 0, kRenewSoon, kSatisfied},        {339, 864794, kNobody, 0, kRenewSoon, kSatisfied},
  {340, 3696000, kNobody, 0, kEnds, kBetterClub},           {354, 1632799, kNobody, 0, kEnds, kSatisfied},
  {344, 1122643, kNobody, 0, kEnds, kSatisfied},            {355, 1301064, kNobody, 0, kEnds, kBetterClub},
  {356, 1018503, kNobody, 0, kEnds, kExpects},              {3614, 163824, kNobody, 0, kEnds, kExpects},
  {348, 71102, kNobody, 0, kEnds, kSatisfied},              {9627, 32880, kNobody, 0, kEnds, kExpects},
  {10754, 259770, kNobody, 0, kEnds, kExpects},             {381, 191873, kNobody, 0, kEnds, kExpects},
  {353, 172003, kNobody, 0, kEnds, kExpects},
};

// Offers for players of other clubs: what is said of the club and of the player, of 22 of them.
// The clubs' plans for two of them differ: the original keeps a club's plan until its squad changes (ml club_plan.h), a capture does not hold it, and it is made here from
// the day's squads (probable; their fees and salaries are equal).
struct Wanted { uint32_t player, club_says, player_says; };
constexpr uint32_t kOpenToSell = 17891789, kNotCritical = 17891790, kKeyPlayer = 17891797, kGoodImpression = 17891793, kBiggerRole = 17891794, kDoubtsRole = 17891800, kNotImpressed = 17891801;
constexpr uint32_t kLeno = 0, kSaka = 8, kMartinez = 11;
constexpr Wanted kWanted[] = {
  {kLeno, kKeyPlayer, kNotImpressed}, {1, kKeyPlayer, kDoubtsRole},   {3, kKeyPlayer, kDoubtsRole},     {4, kKeyPlayer, kBiggerRole},
  {5, kKeyPlayer, 0},                 {6, kKeyPlayer, kDoubtsRole},   {7, kKeyPlayer, kDoubtsRole},     {kSaka, kKeyPlayer, kDoubtsRole},
  {10, kKeyPlayer, kDoubtsRole},      {kMartinez, kNotCritical, kBiggerRole}, {43, kKeyPlayer, kDoubtsRole}, {73, kOpenToSell, kDoubtsRole},
  {133, kKeyPlayer, kDoubtsRole},     {163, kKeyPlayer, kDoubtsRole}, {223, kOpenToSell, kDoubtsRole},  {284, kKeyPlayer, kDoubtsRole},
  {314, kNotCritical, kNotImpressed}, {374, kKeyPlayer, kNotImpressed}, {405, kKeyPlayer, 0},           {435, kKeyPlayer, kGoodImpression},
  {465, kKeyPlayer, kDoubtsRole},     {496, kKeyPlayer, kDoubtsRole},
};

// The chosen comments by the numbers of their texts.
std::vector<uint32_t> shown(const std::vector<Comment>& all, size_t limit) {
  std::vector<WrittenComment> written;
  for (const Comment& c : all) written.push_back({c.kind, c.order, c.alone, std::to_string(c.text.front().text)});
  std::vector<uint32_t> out;
  for (const std::string& s : choose_comments(std::move(written), limit)) out.push_back(uint32_t(std::stoul(s)));
  return out;
}

void choice() {
  using List = std::vector<std::string>;
  CHECK(choose_comments({}, 3).empty());
  CHECK((choose_comments({{0, 1, false, "he"}, {0, 0, false, "him"}}, 3) == List{"him", "he"}));
  CHECK((choose_comments({{0, ~0u, false, "he"}, {1, ~0u, false, "bid"}}, 3) == List{"bid"}));                     // of himself only where nothing else is said
  CHECK((choose_comments({{3, 2, false, "b"}, {3, 1, false, "a"}, {1, ~0u, false, "bid"}, {4, 0, false, "c"}}, 3) == List{"bid", "a", "c"}));   // one of the later kinds
  CHECK((choose_comments({{2, 1, false, "b"}, {2, 0, false, "a"}, {1, ~0u, false, "bid"}}, 2) == List{"bid", "a"}));
  CHECK((choose_comments({{1, ~0u, false, "bid"}, {5, 3, true, "late"}, {5, 1, true, "alone"}}, 3) == List{"alone"}));
  CHECK((choose_comments({{1, 0, false, "same"}, {3, 0, false, "same"}, {3, 1, false, ""}}, 3) == List{"same"}));
}

void career(const std::string& data, const std::string& priv) {
  std::ifstream f(priv + "/ui9/cap/aug21.bin", std::ios::binary);
  const std::vector<uint8_t> e{std::istreambuf_iterator<char>(f), {}};
  CHECK(!e.empty());
  if (e.empty()) return;
  World w = pes::platform::load_ml_world(e);
  const MlTables t = pes::platform::read_ml_tables(data + "/../PES2021.exe");
  std::vector<std::string> issues;
  pes::competition::Xorshift128 rng{{1, 2, 3, 4}};

  {  // the count of who plays: the season's one match again, against the game's table
    World v = w;
    for (World::SquadUse& u : v.squad_use) { u.matches[0] = u.played[0] = 0; }
    v.date = make_date(2023, 8, 16);
    squad_use_after_match(v);
    int used = 0;
    for (const World::SquadUse& u : w.squad_use) {
      const auto mine = std::ranges::find(v.squad_use, u.player, &World::SquadUse::player);
      CHECK(mine != v.squad_use.end() && mine->matches == u.matches && mine->played == u.played);
      used += u.played[0];
    }
    CHECK(w.squad_use.size() == 37 && used >= 11);
    squad_use_new_season(v);
    CHECK(v.squad_use[0].matches[0] == 0 && v.squad_use[0].matches[1] == 1);
  }

  create_setup_entries(w, t, std::vector<uint32_t>(w.players.size()), &issues);
  for (const Seen& s : kSeen) {
    for (const ContractRef ref : w.deals.entries)
      if (Contract* c = live(w.deals.station, ref); c && uint32_t(c->subject & 0xFFFF) == s.player) c->offer_value = s.release;
    if (s.buyer == kNobody) continue;
    pes::scout::PassDeal d;
    d.player = s.player, d.buyer = s.buyer, d.seller = w.manager_club, d.transfer = true, d.fee = s.fee, d.contract_end = make_date(2027, 6, 30), d.wage = 42000;
    CHECK(post_incoming_offer(w, t, d, w.date, &rng, nullptr).posted);
  }
  for (const Seen& s : kSeen) {
    const auto said = shown(talks_comments(w, t, CommentPage::my_team, s.player, rng, issues), comment_limit(CommentPage::my_team));
    const std::vector<uint32_t> expected = s.buyer == kNobody ? std::vector{s.says} : std::vector{kBid, s.says};
    if (said != expected) { std::printf("FAIL: player %u: %u\n", s.player, said.empty() ? 0 : said.back()); ++fails; }

    UserCommand renew;
    renew.id = kCmdRenewalOffer, renew.player = s.player, renew.buyer = renew.seller = w.manager_club;
    std::string why;
    const auto sheet = open_offer(w, t, renew, why);
    if (!sheet) { std::printf("FAIL: player %u: no renewal: %s\n", s.player, why.c_str()); ++fails; continue; }
    const auto of_offer = shown(offer_comments(w, t, *sheet, true, rng, issues), kOfferComments);
    if (s.renewal && of_offer != std::vector{s.renewal}) { std::printf("FAIL: renewal of player %u: %u instead of %u\n", s.player, of_offer.empty() ? 0 : of_offer[0], s.renewal); ++fails; }
  }
  for (size_t k = 0; k < w.deals.lists[1].size(); ++k) {
    std::string why;
    const auto sheet = open_reoffer(w, t, 1, k, why);
    if (!sheet) { std::printf("FAIL: sale %zu: %s\n", k, why.c_str()); ++fails; continue; }
    if (sheet->player == 3926) CHECK((shown(offer_comments(w, t, *sheet, false, rng, issues), kOfferComments) == std::vector{kYourTerms}));
  }

  const auto purchase = [&](uint32_t player) {
    UserCommand buy;
    const Player& p = w.players[player];
    buy.id = kCmdOfferTransfer, buy.player = player, buy.buyer = w.manager_club, buy.seller = on_loan(p) ? p.loan_owner : p.team0;
    std::string why;
    auto sheet = open_offer(w, t, buy, why);
    if (!sheet) { std::printf("FAIL: player %u: no offer: %s\n", player, why.c_str()); ++fails; }
    return sheet;
  };
  const auto says = [&](const OfferSheet& sheet, bool own) {
    const auto said = shown(offer_comments(w, t, sheet, own, rng, issues), kOfferComments);
    return said.empty() ? 0 : said.front();
  };
  for (const Wanted& x : kWanted) {
    const auto sheet = purchase(x.player);
    if (!sheet) continue;
    const uint32_t club = says(*sheet, false), own = says(*sheet, true);
    if (club != x.club_says || (x.player_says && own != x.player_says)) { std::printf("FAIL: offer for player %u: %u %u\n", x.player, club, own); ++fails; }
  }
  // The warnings, with the rows moved as on the page.
  if (auto sheet = purchase(kMartinez)) {
    const auto to = [&](OfferItem item, bool last) { set_row(*sheet, item, last ? sheet->row(item)->last : 0); };
    to(OfferItem::fee, false);
    CHECK(says(*sheet, false) == kNotCritical);
    to(OfferItem::fee, true);
    CHECK(says(*sheet, false) == 17891811);           // the whole release fee
    to(OfferItem::release_fee, false);
    CHECK(says(*sheet, true) == kBiggerRole);         // no release fee, at 31
    to(OfferItem::release_fee, true);
    CHECK(says(*sheet, true) == 17891815);
    to(OfferItem::release_fee, false);
    for (const auto& [years, text] : {std::pair{2, kBiggerRole}, {3, 17891677u}, {5, 17891677u}}) {
      set_row(*sheet, OfferItem::years, years - 1);
      const auto all = offer_comments(w, t, *sheet, true, rng, issues);
      CHECK(shown(all, kOfferComments) == std::vector{text});
      if (years > 2) CHECK(all.size() > 1 && std::ranges::any_of(all, [](const Comment& c) { return c.alone && c.text[0].values == std::vector{TextValue{TextValue::Kind::Text, 1639079}}; }));   // "3 years"
    }
  }
  if (auto sheet = purchase(kSaka)) {
    set_row(*sheet, OfferItem::release_fee, 0);
    CHECK(says(*sheet, true) == 17891678);            // none, at 22
  }
}

}  // namespace

int main() {
  choice();
  const char *data = std::getenv("PES_DATA"), *priv = std::getenv("PES_PRIVATE");
  if (data && priv) career(data, priv);
  if (fails) { std::printf("%d failures\n", fails); return 1; }
  if (!data || !priv) { std::puts("skipped: needs PES_DATA and PES_PRIVATE"); return 77; }
  std::puts("director_comments_test: ok");
}
