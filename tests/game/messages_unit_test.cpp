// The manager's message store (ml/messages.h). S1d N3 (stop purge), acceptance AC1: ml::message_clear gives FUN_140AC6EA0's free image, and
// ml::messages_keep_only clears exactly the records whose id is not kept, in place, leaving kept records unchanged. Then the posting rules, the user club's
// moves, the match day's removal and the order a step leaves its records in. The posting days themselves: messages_day_probe_test.cpp (captures).
#include <cstdio>

#include "ml/career_view.h"
#include "ml/calendar.h"
#include "ml/date.h"
#include "ml/manager_history.h"
#include "ml/manager_offers.h"
#include "ml/messages.h"
#include "ml/user_tracker.h"

using namespace pes;
static int fails = 0;
static constexpr uint32_t kUser = 5u << 14;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static bool same(const ml::World::Message& x, const ml::World::Message& y) {
  return x.id == y.id && x.a == y.a && x.b == y.b && x.c == y.c && x.team == y.team && x.w20 == y.w20 && x.pad22 == y.pad22 &&
         x.w24 == y.w24 && x.w28 == y.w28 && x.w2a == y.w2a && x.w2c == y.w2c && x.w30 == y.w30 && x.pad32 == y.pad32 && x.date == y.date;
}

int main() {
  ml::World::Message f;
  ml::message_clear(f);
  // the 0x38 bytes of every free record in probes 42 and 74
  CHECK(f.id == 0xFF && f.a == 0xFFFF && f.b == 0xFFFF && f.c == 0xFFFF && f.team == 0xFFFFFFFFu && f.w20 == 0xFFFF);
  CHECK(f.pad22[0] == 0 && f.pad22[1] == 0 && f.w24 == 0xFFFFFFFFu && f.w28 == 0 && f.w2a == 0 && f.w2c == 0xFFFF && f.w30 == 0xFFFF);
  CHECK(f.pad32[0] == 0 && f.pad32[1] == 0 && f.date == 0xFFFF);

  ml::World w;
  const uint32_t ids[] = {0x1B, 0x33, 0xFF, 0x37, 0x2E, 0x6F, 3, 0x70, 0x71, 0x6D};
  for (uint32_t k = 0; k < 10; ++k) {
    ml::World::Message m;
    m.id = ids[k];
    m.a = 100 + k;
    m.team = 7u << 14 | k;
    m.date = 0x010107E7;
    m.pad22 = {1, 2};
    w.messages.push_back(m);
  }
  const auto before = w.messages;
  ml::messages_keep_only(w, ml::kStopPurgeKeep);
  CHECK(w.messages.size() == before.size());
  for (size_t k = 0; k < 10; ++k) {
    const bool kept = ids[k] == 0x1B || ids[k] == 0x37 || ids[k] == 0x6F || ids[k] == 3 || ids[k] == 0x70;
    CHECK(kept ? same(w.messages[k], before[k]) : same(w.messages[k], f));
  }
  // an empty keep list clears every record
  ml::messages_keep_only(w, {});
  for (const auto& m : w.messages) CHECK(same(m, f));
  {  // Posting: the first free slot, today's date unless the record holds one, nothing without a free slot or a store, the caps of 0x36 and 0x37.
    ml::World p;
    p.date = ml::make_date(2021, 3, 5);
    CHECK(!ml::post_message(p, ml::new_message(0x38)));
    p.messages.assign(20, ml::new_message(0xFF));
    p.messages[0].id = 0x1B;
    CHECK(ml::post_message(p, ml::new_message(0x38)) && p.messages[1].id == 0x38 && p.messages[1].date == p.date);
    ml::World::Message dated = ml::amount_message(0x72, -2);
    dated.date = ml::make_date(2021, 3, 4);
    CHECK(ml::post_message(p, dated) && same(p.messages[2], dated) && dated.w28 == 0xFFFE && dated.w2a == 0xFFFF);
    for (int k = 0; k < 20; ++k) ml::post_message(p, ml::new_message(0x37));
    CHECK(p.messages[12].id == 0x37 && p.messages[13].id == 0xFF);  // ten
    CHECK(!ml::post_message(p, ml::new_message(0x38)));              // the cap stops every record, as the free slots lie behind the ten
    p.messages.assign(20, ml::new_message(0xFF));
    for (int k = 0; k < 20; ++k) ml::post_message(p, ml::new_message(0x36));
    CHECK(p.messages[15].id == 0x36 && p.messages[16].id == 0xFF);
    p.messages.assign(2, ml::new_message(1));
    CHECK(!ml::post_message(p, ml::new_message(0x38)));
  }
  {  // The user club's moves: who joins, who leaves (his own arrival notes go), a returning loan, and nothing while the manager's day is not running.
    constexpr uint32_t kOther = 9u << 14;
    ml::World u;
    u.date = ml::make_date(2021, 7, 5);
    u.manager_club = kUser;
    u.scene_active = true;
    u.players.resize(3);
    for (uint32_t i = 0; i < 3; ++i) u.players[i].id30 = 100 + i;
    u.messages.assign(20, ml::new_message(0xFF));
    const auto ids = [&] {
      std::vector<uint32_t> v;
      for (const auto& m : u.messages) if (m.id != 0xFF) v.push_back(m.id);
      return v;
    };
    ml::UserMoveRecord in;
    in.player = 1; in.from = kOther; in.to = kUser; in.state = 3; in.fee = 10;
    ml::user_club_move(u, in);
    CHECK((ids() == std::vector<uint32_t>{0x41, 0x1C, 0x36}));
    CHECK(u.deals.unseen == std::vector<uint32_t>{1});  // he is marked as new until the user has looked at him
    CHECK(u.messages[1].a == (1u | uint64_t(101) << 32) && u.messages[1].team == kUser && u.messages[1].w2a == 3 && u.messages[0].w2a == 0);
    ml::UserMoveRecord out;
    out.player = 1; out.from = kUser; out.to = kOther; out.fee = 0;
    ml::user_club_move(u, out);
    CHECK((ids() == std::vector<uint32_t>{0x41, 0x1C, 0x36, 0x1F, 0x23}));  // his joining records stay
    CHECK(u.deals.unseen.empty());
    ml::UserMoveRecord back = in;
    back.player = 2; back.type = 2;
    ml::user_club_move(u, back);
    CHECK((ids() == std::vector<uint32_t>{0x41, 0x1C, 0x36, 0x1F, 0x23, 0x1D}));
    ml::UserMoveRecord elsewhere;
    elsewhere.player = 0; elsewhere.from = kOther; elsewhere.to = 7u << 14;
    ml::user_club_move(u, elsewhere);
    u.scene_active = false;
    ml::user_club_move(u, in);
    CHECK(ids().size() == 6);
  }
  {  // What the manager has not seen: each mark stands until he has looked.
    ml::World m;
    m.date = m.season_start = ml::make_date(2020, 8, 1);
    const auto seen = [&] { return ml::view::unseen(m); };
    CHECK(seen().first_day && !seen().messages && !seen().negotiations() && !seen().titles && !seen().favourites);
    m.date = ml::make_date(2020, 8, 2);
    m.manager_club = kUser;
    m.mailbox.push_back({.unread = false});
    m.history.titles.push_back({1, kUser, m.date, true});
    m.history.diaries.push_back({.player = 3, .registered = true, .fresh = true});
    m.manager_offers.nations.push_back({5, m.date, m.date});
    CHECK(!seen().first_day && !seen().messages && seen().titles && seen().favourites && !seen().offers);
    m.mailbox.back().unread = m.manager_offers.club_unseen = true;
    CHECK(seen().messages && seen().offers);
    ml::offers_seen(m, false);
    ml::titles_seen(m);
    ml::favourites_seen(m);
    CHECK(!seen().offers && !seen().titles && !seen().favourites && m.history.diaries.back().registered);
    for (uint32_t p = 0; p < 120; ++p) m.deals.note_unseen(p % 110);
    CHECK(m.deals.unseen.size() == 100);   // the game has a hundred places
  }
  {  // A match day takes the finished notice of the match's competition, or of the one it is a part of, whatever its id's order.
    ml::World m;
    m.date = ml::make_date(2021, 8, 20);
    m.regs = {{4, 0}, {17, 0}, {51, 0}, {166, 0}};
    for (const auto& [id, n] : m.regs) m.reg_words[id] = {};
    m.reg_words[166].w76 = 51;
    for (int reg : {4, 17, 51}) {
      ml::World::Message r = ml::new_message(0x1B);
      r.w30 = uint16_t(reg);
      m.messages.push_back(r);
    }
    ml::Match a, b;
    a.date = m.date; a.reg = 166;
    b.date = ml::make_date(2021, 8, 21); b.reg = 17;
    m.matches = {a, b};
    ml::messages_match_day(m);
    CHECK(m.messages[0].id == 0x1B && m.messages[1].id == 0x1B && m.messages[2].id == 0xFF);
  }
  {  // A step of three days: its records in the order of their dates, and the season purge on the day of event 0x19, not on an August start.
    for (const bool august : {false, true}) {
      ml::World d;
      d.year = 2021;
      d.calendar.assign(365, ml::CalendarRow{});
      const uint32_t day[] = {ml::make_date(2021, 6, 29), ml::make_date(2021, 6, 30), ml::make_date(2021, 7, 1)};
      ml::calendar_add(d, 0x19, day[1]);
      d.date = day[2];
      d.messages.assign(8, ml::new_message(0xFF));
      d.messages[0].id = 0x33;
      const auto start = d.messages;
      for (const auto& [id, when] : {std::pair{0x54u, 2}, std::pair{0x1Bu, 1}, std::pair{0x2Eu, 1}, std::pair{0x04u, 0}}) {
        ml::World::Message r = ml::new_message(id);
        r.date = day[when];
        ml::post_message(d, r);
      }
      ml::messages_settle_step(d, start, day[0], august, false);
      std::vector<uint32_t> ids;
      for (const auto& r : d.messages) if (r.id != 0xFF) ids.push_back(r.id);
      CHECK((ids == (august ? std::vector<uint32_t>{0x33, 0x04, 0x1B, 0x2E, 0x54} : std::vector<uint32_t>{0x54, 0x1B})));
    }
  }
  {  // a player who is fit again on a day is left out of that day's fatigue roll, and in the roll of the next day
    ml::World d;
    d.year = 2021;
    d.date = ml::make_date(2021, 3, 1);
    d.day = ml::day_of_year(d.date);
    d.players.resize(1);
    d.dev.resize(1);
    d.teams.resize(1);
    d.teams[0].handle = d.players[0].team0 = 5u << 14;
    d.teams[0].roster = {0};
    d.players[0].days_out = 1;
    d.players[0].stamina = 50;
    for (int64_t n = ml::day_number(d.date); n < ml::day_number(d.date) + 5; ++n) ml::calendar_add(d, 0x1F, ml::date_from_day_number(n));
    pes::competition::Xorshift128 rng;
    int rolls = 0;
    ml::MlOptions opt;
    opt.on_block = [&](ml::Block b, uint32_t, pes::competition::Xorshift128&) { rolls += b == ml::Block::Injury; };
    ml::run_day(d, {}, rng, nullptr, opt);
    CHECK(d.players[0].days_out == 0 && rolls == 0);
    ml::run_day(d, {}, rng, nullptr, opt);
    CHECK(rolls == 1);
  }
  std::printf(fails ? "messages_unit: %d failures\n" : "messages_unit: ok\n", fails);
  return fails ? 1 : 0;
}
