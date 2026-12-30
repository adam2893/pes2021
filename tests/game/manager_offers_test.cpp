// S1e package C: the offers to the manager.
//  1. The clubs drawn on 13 and 28 June 2021 from the generator states probe 40 logged: the captured clubs, and the messages word for word.
//  2. The other captured days of offers, without a log: the captured clubs are among those the rule can give, over many generator states.
//  3. The rules without a capture: an offer lapses on the day after its last, a request is answered, refused or replaced, and national teams ask from
//     the second year on. These compare the port with its own statement only; the original's side is src/tools/oracle/spec_manager_offers.py.
//  4. The lines of the page "Manager Offers": their words, and what a finished league means for a club.
// Skips (77) without PES_DATA / PES_PRIVATE.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "ml/calendar.h"
#include "ml/date.h"
#include "ml/manager_offers.h"
#include "ml/manager_view.h"
#include "ml/messages.h"
#include "ml/ml_day.h"
#include "ml/regulation_queries.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

namespace {
using namespace pes::ml;
using pes::competition::Xorshift128;

int g_bad = 0;
void check(bool ok, const std::string& what) { std::printf("%s %s\n", ok ? "ok  " : "BAD ", what.c_str()); g_bad += !ok; }

World load(const std::string& path) {
  std::ifstream f(path, std::ios::binary);
  const std::vector<uint8_t> e{std::istreambuf_iterator<char>(f), {}};
  return pes::platform::load_ml_world(e);
}

// The generator before the first draw made at `site` in the step that starts on `day` (lines "S <state>", then one line per draw).
std::optional<Xorshift128> state_before(const std::string& log, const std::string& day, const std::string& site) {
  std::ifstream f(log);
  Xorshift128 r;
  bool in = false, have = false;
  for (std::string l; std::getline(f, l);) {
    if (l.rfind("DAY ", 0) == 0) { in = l.find("day=" + day + " ") != std::string::npos; have = false; continue; }
    if (!in) continue;
    if (l.rfind("S ", 0) == 0) { for (size_t k = 0; k < 4; ++k) r.s[k] = uint32_t(std::stoul(l.substr(2 + 9 * k, 8), nullptr, 16)); have = true; }
    else if (have && ((l.rfind("B ", 0) == 0 && l.size() > 10) || l.rfind("N ", 0) == 0)) {
      if (l.find(site) != std::string::npos) return r;
      r.next();
    }
  }
  return std::nullopt;
}

std::vector<World::Message> offers_of(const World& w, uint32_t date) {
  std::vector<World::Message> out;
  for (const auto& m : w.messages) if (m.id == msg::kClubOffer && m.date == date) out.push_back(m);
  return out;
}
std::string names(const std::vector<World::Message>& v) { std::string s; for (const auto& m : v) s += " " + std::to_string(m.team >> 14); return s; }

struct Day { const char* capture; uint32_t date; std::vector<uint32_t> open; const char* log = nullptr; const char* step = nullptr; };  // open: team ids of offers still open

void captured_day(const std::string& dir, const CompetitionTables& t, const Day& d) {
  World w = load(dir + d.capture);
  const auto want = offers_of(w, d.date);
  for (auto& m : w.messages) if (m.id == msg::kClubOffer && m.date == d.date) m = new_message(0xFF);
  for (uint32_t id : d.open)
    for (const Team& x : w.teams) if (x.handle >> 14 == id) w.manager_offers.clubs.push_back({x.handle, d.date, make_date(date_year(d.date), date_month(d.date) > 6 ? 12 : 6, date_month(d.date) > 6 ? 31 : 30)});
  const std::string what = std::string(d.capture) + ", offers of" + names(want);
  if (d.log) {
    auto rng = state_before(dir + d.log, d.step, "140fa5d44");
    check(rng.has_value(), what + ": the log holds the draw");
    if (!rng) return;
    manager_offers_day(w, t, d.date, *rng);
    const auto got = offers_of(w, d.date);
    check(!want.empty() && got == want, what + ": the port gives" + names(got));
    return;
  }
  std::set<std::vector<uint32_t>> all;
  bool seen = false;
  for (uint32_t k = 1; k <= 64; ++k) {
    World v = w;
    Xorshift128 rng;
    rng.s = {k * 0x9E3779B9u, k ^ 0x5DEECE66u, 0x2545F491u, k};
    for (int i = 0; i < 16; ++i) rng.next();
    manager_offers_day(v, t, d.date, rng);
    const auto got = offers_of(v, d.date);
    std::vector<uint32_t> teams;
    for (const auto& m : got) teams.push_back(m.team >> 14);
    all.insert(teams);
    seen |= got == want;
  }
  std::string s;
  for (const auto& v : all) { s += " |"; for (uint32_t x : v) s += " " + std::to_string(x); }
  check(!want.empty() && seen, what + ": among what the rule gives" + s);
}

void rules(const std::string& dir, const CompetitionTables& t) {
  World w = load(dir + "probe40/edit40_17.bin");
  Xorshift128 rng;
  rng.s = {123456789u, 362436069u, 521288629u, 88675123u};
  w.manager_offers = {};
  manager_offers_day(w, t, make_date(2021, 6, 28), rng);
  const auto n = w.manager_offers.clubs.size();
  check(n >= 1 && std::all_of(w.manager_offers.clubs.begin(), w.manager_offers.clubs.end(), [](const PostOffer& o) { return o.answer_by == make_date(2021, 6, 30); }), "the offers of 28 June stand until 30 June");
  manager_offers_day(w, t, make_date(2021, 6, 30), rng);
  check(w.manager_offers.clubs.size() == n && !manager_offers_due(w, make_date(2021, 6, 30)), "on 30 June they are open");
  manager_offers_day(w, t, make_date(2021, 7, 1), rng);
  check(w.manager_offers.clubs.empty(), "on 1 July they are gone");

  // Requests: Real Madrid's manager asks the last of the club ranking (never refused) and, from the last club, the first (refused in 100 - 10 of 100).
  const uint32_t best = w.club_ranking.front(), last = w.club_ranking.back(), own = w.club_job;
  w.date = make_date(2021, 7, 1);
  check(!request_club(w, own), "his own club cannot be asked");
  check(request_club(w, last) && !request_club(w, last), "a club can be asked once");
  const uint32_t on = w.manager_offers.request->answer_on;
  check(on == make_date(2021, 11, 17), "the answer comes 45 days before 1 January: " + std::to_string(date_day(on)) + "." + std::to_string(date_month(on)));
  World v = w;
  manager_offers_day(v, t, on, rng);
  check(!v.manager_offers.request && v.manager_offers.clubs.size() == 1 && v.manager_offers.clubs[0].team == last && offers_of(v, on).size() == 1, "a lower ranked club makes an offer");
  v = w;
  v.club_job = v.manager_club = last;
  check(request_club(v, best), "another request replaces the first");
  int refused = 0;
  const auto asked = v.manager_offers;
  for (int i = 0; i < 200; ++i) {
    v.manager_offers = asked;
    for (auto& m : v.messages) m = new_message(0xFF);
    manager_offers_day(v, t, on, rng);
    refused += std::any_of(v.messages.begin(), v.messages.end(), [](const auto& m) { return m.id == msg::kRequestRefused; });
  }
  check(refused > 160 && refused < 195, "the best club refuses the manager of the worst: " + std::to_string(refused) + " of 200 (89 %)");

  // National teams.
  w.manager_offers = {};
  for (int year : {2020, 2022, 2023}) {
    World x = w;
    x.date = make_date(year, 8, 4);
    for (auto& row : x.calendar) for (auto& s : row) if (s.type == 12) s.date = make_date(year, 8, 4);
    manager_offers_day(x, t, x.date, rng);
    const auto& l = x.manager_offers.nations;
    const bool national = std::all_of(l.begin(), l.end(), [&](const PostOffer& o) { const Team* q = x.team_of(o.team); return q && q->national && o.answer_by == x.date; });
    std::string s;
    for (const auto& o : l) s += " " + std::to_string(o.team >> 14);
    check(national && (year == 2020 ? l.empty() : l.size() >= 5 && l.size() <= 6), "4 August " + std::to_string(year) + ": national offers" + s);
  }
}

// The page "Manager Offers" (0x140EE66F0, 0x140B94820, 0x1415141C0): only read, but for the states "asked", "received" and "planned", which are captured.
void page(const std::string& dir, const CompetitionTables& t) {
  World w = load(dir + "probe40/edit40_17.bin");
  w.manager_offers = {};
  check(view::offer_lines(w, t, false).empty() && view::offer_lines(w, t, true).empty(), "no offers, no lines");
  const int league = first_league_regulation(w, w.club_job), below = w.reg_words.at(league).below;
  const auto table = reg_table(w, league), second = reg_table(w, below);
  if (table.size() < 10 || second.empty()) { check(false, "the tables of league " + std::to_string(league) + " and of the one below, " + std::to_string(below)); return; }
  const uint32_t own = w.club_job, best = table.front().team, last = table.back().team, fourth_last = table[table.size() - 4].team, up = second.front().team, until = make_date(2021, 6, 30);
  for (const uint32_t club : {own, last, fourth_last, up}) w.manager_offers.clubs.push_back({club, w.date, until});
  w.manager_offers.request = {best, make_date(2021, 11, 17)};
  auto lines = view::offer_lines(w, t, false);
  const auto status = [&] { std::vector<uint32_t> out; for (const auto& l : lines) out.push_back(l.status); return out; };
  check(lines.size() == 5 && lines[0].team == best && lines[0].asked && !lines[1].asked && lines[1].own && lines[1].until == until, "the club he has asked first, then the offers");
  check(status() == std::vector<uint32_t>{1900578, 1901250, 1901202, 1901202, 1901202}, "asked, renewal by his own club, received");
  using view::Outlook;
  check(regulation_complete(w, league) && lines[0].league == league && lines[0].outlook == Outlook::none && lines[2].outlook == Outlook::relegated && lines[3].outlook == Outlook::none && lines[4].league == below &&
            lines[4].outlook == Outlook::promoted, "the last three of a finished league go down, the first of the second goes up");
  check(choose_offer(w, last), "he takes one");
  lines = view::offer_lines(w, t, false);
  check(status() == std::vector<uint32_t>{1900578, 1900773, 1901207, 1900773, 1900773} && lines[2].chosen, "one planned, the others on hold");
  for (const Team& x : w.teams) if (x.national) w.manager_offers.nations.push_back({x.handle, w.date, w.date});
  std::set<uint32_t> areas;
  bool plain = true;
  for (const auto& l : view::offer_lines(w, t, true)) areas.insert(l.area), plain &= l.status == 1901202 && l.league == -1 && l.outlook == Outlook::none;
  check(plain && areas == std::set<uint32_t>{6684799, 6684801, 6684815, 6684825, 6684925}, "nations: each with one of the five parts of the world");
}
}  // namespace

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("SKIP: PES_DATA or PES_PRIVATE unset\n"); return 77; }
  const std::string dir = std::string(priv) + "/";
  if (!std::ifstream(dir + "probe40/run40.log")) { std::printf("SKIP: probe 40 missing\n"); return 77; }
  MlTables t = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  t.competitions.derbies = pes::platform::read_derbies(data);
  captured_day(dir, t.competitions, {"probe40/edit40_7.bin", make_date(2021, 6, 13), {173}, "probe40/run40.log", "161"});
  captured_day(dir, t.competitions, {"probe40/edit40_17.bin", make_date(2021, 6, 28), {173, 2069}, "probe40/run40.log", "177"});
  // The offer of 7 November is not in the capture (the mail goes with the next stop). Club 1207 can only be drawn while one club of his own league has
  // an open offer, whichever it is; 204 is one of the three that day's rule draws from.
  captured_day(dir, t.competitions, {"probe45/edit45_12.bin", make_date(2021, 12, 12), {204}});
  captured_day(dir, t.competitions, {"probe45/edit45_20.bin", make_date(2021, 12, 30), {204, 1207}});
  captured_day(dir, t.competitions, {"probe47/edit47_9.bin", make_date(2022, 6, 28), {}});
  rules(dir, t.competitions);
  page(dir, t.competitions);
  std::printf("%d bad\n", g_bad);
  return g_bad ? 1 : 0;
}
