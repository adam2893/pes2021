#include "ml/mailbox.h"

#include <algorithm>
#include <map>
#include <numeric>
#include <utility>

#include "competition/derby.h"
#include "ml/calendar.h"
#include "ml/career_view.h"
#include "ml/date.h"
#include "ml/messages.h"
#include "ml/ml_day_internal.h"
#include "ml/national_squads.h"
#include "ml/regulation_queries.h"

namespace pes::ml {
namespace {

constexpr uint32_t kNoTeam = pes::competition::kInvalidTeamHandle;
constexpr int kFirstYear = 2020;  // the season the game begins with
constexpr int kClubWorldCup = 1;

bool plays(const Match& m, uint32_t team) { return team != kNoTeam && (m.home == team || m.away == team); }
uint32_t other(const Match& m, uint32_t team) { return m.home == team ? m.away : m.home; }

// The matches of a day still to be played, in the day table's order.
template <class F> void coming_matches(const World& w, uint32_t date, F&& f) {
  const size_t row = size_t(calendar_row(date));
  if (row >= w.day_matches.size()) return;
  for (const int record : w.day_matches[row])
    for (const Match& m : w.matches)
      if (int(m.record) == record && m.date == date) { if (!m.recorded && !m.played) f(m); break; }
}

bool league_reg(const World& w, int reg) {
  const auto it = w.reg_words.find(reg);
  return it != w.reg_words.end() && is_league_type(int(it->second.period()));
}

// The first opponent in the cup of the summer, when his club plays in one of the three (0x1413AF350).
std::optional<uint32_t> summer_cup_opponent(const World& w) {
  for (const int reg : {105, 106, 107}) {
    if (!lists_team(w, reg, w.manager_club)) continue;
    uint32_t date = w.date;
    for (size_t n = 0; n < kCalendarRows; ++n, date = date_from_day_number(day_number(date) + 1)) {
      uint32_t found = kNoTeam;
      coming_matches(w, date, [&](const Match& m) { if (found == kNoTeam && m.reg == reg && plays(m, w.manager_club)) found = other(m, w.manager_club); });
      if (found != kNoTeam || calendar_has_event(w, 25, date)) return found;
    }
    return kNoTeam;
  }
  return std::nullopt;
}

// Whether a player of his club is among those the national teams have named today (0x1413B3660 with 0x141521B10).
bool own_player_called(const World& w, const Team& own) {
  for (const Team& n : w.teams)
    if (n.national && names_squad(w, n.handle, w.date))
      for (const uint32_t p : own.roster) if (std::find(n.roster.begin(), n.roster.end(), p) != n.roster.end()) return true;
  return false;
}

// 0x141508B40: one of his own players retires, or 23 who play in the same kind of league, those without a club counted in.
bool testimonial(const World& w, const CompetitionTables& t, const Team& own) {
  constexpr uint32_t kRetires = 0x4000000;
  constexpr int kMatchSquad = 23;
  for (const uint32_t p : own.roster) if (p < w.players.size() && (w.players[p].w13c & kRetires)) return true;
  std::map<uint32_t, bool> zone;
  const auto summer = [&](uint32_t team) { const auto [it, fresh] = zone.try_emplace(team); if (fresh) it->second = team != kNoTeam && icc_eligible(w, t, team); return it->second; };
  int n = 0;
  for (const Player& p : w.players) {
    if (!(p.w13c & kRetires)) continue;
    const uint32_t state = p.w13c & 15;
    if ((p.team0 == kNoTeam && (state == 1 || state == 2)) || summer(p.team0) == summer(own.handle)) if (++n >= kMatchSquad) return true;
  }
  return false;
}

uint32_t end_of_month(uint32_t date) {
  const int year = date_year(date), month = date_month(date);
  return date_from_day_number(day_number(month == 12 ? make_date(year + 1, 1, 1) : make_date(year, month + 1, 1)) - 1);
}

}  // namespace

bool first_stop_is_later(const World& w) { return w.august_start && w.date == make_date(kFirstYear, 7, 1); }

std::vector<MonthEntry> month_schedule(const World& w, const CompetitionTables& t, uint32_t from) {
  std::vector<MonthEntry> out;
  constexpr int kFinal = 54, kFriendlies = 56, kReg103 = 103;
  for (uint32_t date = from; date_month(date) == date_month(from); date = date_from_day_number(day_number(date) + 1)) {
    if (date_month(date) == 2 && date_day(date) == 29) break;  // the career's calendar has none
    coming_matches(w, date, [&](const Match& m) {
      int kind = 0;
      MonthEntry e;
      e.date = date; e.match = uint16_t(m.record); e.reg = uint16_t(m.reg); e.round = uint16_t(m.round); e.leg = uint8_t(m.rules.leg);
      if (plays(m, w.manager_club)) {
        e.opponent = other(m, w.manager_club);
        const bool league = league_reg(w, m.reg), whole = league && regulation_parent_or_self(w, m.reg) == m.reg;  // whole: not a stage of another competition
        const bool first = whole && m.round == 0;
        if (first) kind = MonthEntry::FirstMatch;
        if (whole && m.round + 1 == filed_rounds(w, m.reg)) kind = MonthEntry::LastMatch;
        if (m.reg == kReg103) kind = MonthEntry::Regulation103;
        else if (!league && m.round != kFinal) kind = MonthEntry::Cup;
        else if (!first) {
          const auto r = pes::competition::get_relation(t.derbies, m.home, m.away);
          if (r && (r->kind == 0 || r->kind == 2)) kind = MonthEntry::Derby;
          else if ((r && r->kind == 1) || detail::is_rival(w, m.home, m.away)) kind = MonthEntry::Rival;
        }
      }
      if (plays(m, w.national_job)) {
        e.opponent = other(m, w.national_job);
        if (m.reg == kFriendlies) kind = MonthEntry::NationalFriendly;
        else if (m.round != kFinal) kind = MonthEntry::Cup;
      }
      if (kind != 0) { e.kind = uint8_t(kind); out.push_back(e); }
    });
    for (const uint16_t event : calendar_day_events(w, date)) {
      switch (event) {
        case 3: case 5: case 6: case 8: case 28: case 29: case 30: break;
        case 22: if (date_year(date) == kFirstYear && date_month(date) <= 7) continue; break;
        case 27: if (date_year(date) == kFirstYear) continue; break;
        default: continue;
      }
      MonthEntry e;
      e.kind = MonthEntry::Event; e.date = date; e.event = event;
      out.push_back(e);
    }
  }
  if (out.size() > kMonthEntries) out.resize(kMonthEntries);
  return out;
}

std::vector<TextLine> month_entry_text(const World& w, const MonthEntry& e) {
  constexpr uint32_t kGetsUnderway = 18088017, kDerby = 17694859, kRival = 17694860;
  if (e.kind == MonthEntry::Event) return {view::event_line(int(e.event))};
  const TextLine competition{0, {{TextValue::Kind::Competition, e.reg}}};
  if (e.kind == MonthEntry::FirstMatch) return {{kGetsUnderway, competition.values}};
  Match m;
  m.reg = e.reg; m.round = e.round; m.rules.leg = e.leg; m.record = e.match;
  std::vector<TextLine> out{competition};
  if (const TextLine round = round_text(w, m); round.text) out.push_back(round);
  if (e.kind == MonthEntry::Derby) out.push_back({kDerby, {{TextValue::Kind::Team, e.opponent}}});
  if (e.kind == MonthEntry::Rival) out.push_back({kRival, {{TextValue::Kind::Team, e.opponent}}});
  return out;
}

size_t send_mails(World& w, const MlTables& t, const std::vector<World::Message>& known, uint32_t last_stop) {
  std::vector<MailboxItem> found;
  const auto send = [&](Mail m, uint32_t date) -> MailboxItem& {
    MailboxItem i;
    i.mail = m;
    i.sent = is_invalid_date(date) ? w.date : date;
    i.hours = uint8_t(w.deadline_hours);
    found.push_back(std::move(i));
    return found.back();
  };
  const auto mail = [](int number, uint32_t team = kNoTeam) { Mail m; m.mail = number; m.team = team; return m; };
  const bool begins = is_invalid_date(last_stop);
  const Team* const own = w.user_team();

  if (begins) {
    if (const auto opponent = summer_cup_opponent(w)) send(mail(0, *opponent), w.date);
    for (int n = 1; n <= 4; ++n) send(mail(n), w.date);
  }
  const auto stored = [&](uint32_t id, uint64_t player) {
    return std::any_of(w.messages.begin(), w.messages.end(), [&](const World::Message& m) { return m.id == id && m.a == player; });
  };
  constexpr int kSpecial = 6;
  const World::Message* newcomer = nullptr;
  bool tired_told = false;
  for (const World::Message& m : w.messages) {
    if (m.id == 0xFF || std::find(known.begin(), known.end(), m) != known.end()) continue;
    if (m.id == msg::kYouthListed) {  // one mail for them all: of the first special one, else of the last
      if (!newcomer || newcomer->w28 < kSpecial) newcomer = &m;
      continue;
    }
    if (const auto it = mail_of(w, t.competitions, m)) {
      const bool tired = m.id >= msg::kBackTired && m.id <= msg::kBackTiredWorldCup;  // one mail for them all, today's only
      if (!tired || (m.date == w.date && !std::exchange(tired_told, true))) send(*it, m.date);
    }
    switch (m.id) {
      case msg::kNewSigning:
        if (w.signing_explained || stored(msg::kPlayerLeft, m.a)) break;
        w.signing_explained = true;
        { Mail explains = mail(5); explains.players[0] = m.a; send(explains, m.date); }
        break;
      case msg::kClubOffer: {
        // Until the end of the month, those of May and November until the end of the next.
        Mail offer = m.team == w.manager_club ? mail(29) : mail(28, m.team);
        const int month = date_month(w.date);
        offer.date = end_of_month(make_date(date_year(w.date), month == 5 ? 6 : month == 11 ? 12 : month, 1));
        send(offer, w.date);
        break;
      }
      case msg::kDismissed: {
        Mail gone = mail(44, w.manager_club);
        if (const auto last = calendar_event_date(w, 26)) gone.date = make_date(date_year(w.date), date_month(*last), date_day(*last));
        send(gone, w.date);
        break;
      }
      default: break;
    }
  }
  if (newcomer && !begins)
    if (const auto it = mail_of(w, t.competitions, *newcomer)) send(*it, newcomer->date);
  if (own && calendar_has_event(w, 22, w.date)) {
    Mail calls = mail(own_player_called(w, *own) ? 22 : 23, own->handle);
    calls.reg = *call_up_competition(w, w.date);
    send(calls, w.date);
  }
  if (const Team* nation = w.team_of(w.national_job); nation && calendar_has_event(w, 21, w.date)) {
    constexpr int kFriendlies = 56;
    Mail picks = mail(24, nation->handle);
    picks.reg = uint16_t(*call_up_competition(w, w.date));
    picks.variant = picks.reg != kFriendlies;
    picks.number = nation->country;
    send(picks, w.date);
  }
  // The draw of a continental cup: of the first of the day's cups he is in, at the first stop after the day, for the last of them from the day itself on.
  if (own && !begins) {
    struct Entry { int event, reg, first_match; };
    static constexpr Entry kEntries[] = {{56, 3, 33}, {56, 2, 59}, {56, 5, 33}, {57, 9, 61}, {57, 8, 60}, {58, 15, 62}};
    const int64_t today = day_number(w.date), before = day_number(last_stop);
    for (const Entry& e : kEntries) {
      const auto named = calendar_event_date(w, e.event), starts = calendar_event_date(w, e.first_match);
      if (!named || !starts) continue;
      const int64_t day = day_number(make_date(date_year(w.date) - (date_month(*named) > date_month(w.date)), date_month(*named), date_day(*named)));
      constexpr int kSameDay = 58;
      if (!(day < today && (day > before || (day == before && e.event != kSameDay))) && !(e.event == kSameDay && day == today && before != today)) continue;
      if (!w.reg_words.count(e.reg) || !lists_team(w, e.reg, own->handle)) continue;
      Mail entry = mail(10, own->handle);
      entry.reg = uint16_t(e.reg);
      entry.date = make_date(date_year(w.date) + !icc_eligible(w, t.competitions, own->handle), date_month(*starts), date_day(*starts));
      send(entry, w.date);
      break;
    }
  }
  // The match of the world's best club against a selection: that it is held, and that the selection is named.
  if (own && (calendar_has_event(w, 54, w.date) || calendar_has_event(w, 55, w.date)) && leader_or_winner(w, kClubWorldCup) == own->handle) {
    if (calendar_has_event(w, 54, w.date)) { Mail held = mail(13); held.reg = kClubWorldCup; send(held, w.date); }
    if (calendar_has_event(w, 55, w.date)) send(mail(14), w.date);
  }
  if (const uint16_t best = w.coach_of_year.published.coach; best < w.coaches.size() && w.coaches[best].id != kManagerCoachId && calendar_has_event(w, 27, w.date)) {
    constexpr uint8_t kManagerOfYear = 7;
    Mail award = mail(16);
    award.code = kManagerOfYear;
    award.coach = w.coaches[best].id;
    send(award, w.date);
  }
  std::vector<TrainingNews> report;
  for (const TrainingNews& n : w.training_news) {
    if (n.kind == TrainingNews::SkillLearned || (n.kind == TrainingNews::StyleLearned && n.what != 0)) {
      Mail learned = mail(n.kind == TrainingNews::SkillLearned ? 86 : 87);
      learned.players[0] = n.player;
      learned.number = n.what;
      send(learned, w.date);
    } else if (n.kind >= TrainingNews::RatingUp && report.size() < kReportRows) {
      report.push_back(n);
    }
  }
  w.training_news.clear();
  for (const Mail& m : std::exchange(w.talks_news, {})) send(m, w.date);
  if (!report.empty()) send(mail(91), w.date).report = std::move(report);
  if (calendar_has_event(w, 12, w.date) && date_year(w.date) > kFirstYear) send(mail(30), w.date);
  if (own && calendar_has_event(w, 18, w.date) && testimonial(w, t.competitions, *own)) send(mail(42, own->handle), w.date);
  const bool new_month = !begins && date_month(w.date) != date_month(last_stop);
  if (begins || new_month)
    if (auto month = month_schedule(w, t.competitions, w.date); !month.empty()) {
      Mail schedule = mail(92);
      schedule.date = month.front().date;
      send(schedule, w.date).month = std::move(month);
    }
  if (new_month) {
    Mail earned = mail(93);
    earned.date = date_from_day_number(day_number(make_date(date_year(w.date), date_month(w.date), 1)) - 1);  // only its month is shown
    send(earned, w.date);
  }

  std::stable_sort(found.begin(), found.end(), [](const MailboxItem& a, const MailboxItem& b) { return a.mail.mail < b.mail.mail; });
  const size_t sent = found.size();
  w.mailbox.insert(w.mailbox.end(), std::make_move_iterator(found.begin()), std::make_move_iterator(found.end()));
  if (w.mailbox.size() > kMailboxSize) w.mailbox.erase(w.mailbox.begin(), w.mailbox.end() - std::ptrdiff_t(kMailboxSize));
  return sent;
}

std::vector<size_t> mailbox_order(const World& w) {
  std::vector<size_t> out(w.mailbox.size());
  std::iota(out.begin(), out.end(), size_t(0));
  std::stable_sort(out.begin(), out.end(), [&](size_t a, size_t b) {
    const MailboxItem &x = w.mailbox[a], &y = w.mailbox[b];
    if (x.sent != y.sent) return date_before(y.sent, x.sent);
    return x.hours < y.hours;
  });
  return out;
}

TextLine mail_sender(const MlTables& t, const Mail& m) {
  constexpr int kClub = 5;
  const int sender = t.texts.mails.at(size_t(m.mail)).sender;
  if (sender == kClub) return {0, {{TextValue::Kind::Team, m.team}}};
  return mail_line(t, m, t.texts.senders.at(size_t(sender)));
}

std::vector<uint64_t> mail_players(const Mail& m) {
  std::vector<uint64_t> out;
  for (const uint64_t p : m.players) if (view::player_of(p)) out.push_back(p);
  return out;
}

}  // namespace pes::ml
