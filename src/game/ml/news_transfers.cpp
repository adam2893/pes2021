// Transfers and talk about them (process::InfoNewsTransfer 0x1412D9A60), the part that goes by the messages of his own club. Told: 90 to 93 (men who end
// their careers), 103 (a club has an eye on one of his best ten, 0x1412C84C0), 104 and 105, 106 to 112, 113 to 115, 121, 154, 165 and 166, 182, 237, 239.
// The market and his own post: news_market.cpp. Not told: 167 (it only reads a message nobody posts), 240, 245 and 246 (Become a Legend only).
#include <algorithm>
#include <array>

#include "ml/calendar.h"
#include "ml/date.h"
#include "ml/messages.h"
#include "ml/ml_day_internal.h"
#include "ml/news.h"
#include "ml/player_card.h"
#include "ml/user_precheck.h"
#include "scout/player_search.h"

namespace pes::ml::detail {
namespace {
using Kind = TextValue::Kind;

constexpr uint32_t kNobody = 0xFFFFFFFFu;

struct Transfers {
  NewsPass& n;
  const World& w;
  const Team& own;
  bool window_month;   // 0x14151E090: January, July or August
  TextValue us, coach{Kind::Coach, 0};

  TextValue name(uint32_t p) const { return name_of(w, p); }
  static TextValue team(uint32_t h) { return {Kind::Team, h}; }
  static bool valid(uint32_t h) { return h != pes::competition::kInvalidTeamHandle; }
  int rating(uint32_t p) const { return rating_of(w, p, n.t.development); }
  int reputation(uint32_t p) const { return w.dev[p].f[0x30]; }

  std::vector<Note> notes(std::initializer_list<uint32_t> ids) const { return notes_of(w, ids); }
  bool any(uint32_t id) const { return std::any_of(w.messages.begin(), w.messages.end(), [&](const World::Message& m) { return m.id == id; }); }
  bool any(uint32_t id, uint32_t p) const { return std::ranges::any_of(notes({id}), [&](const Note& x) { return x.player == p; }); }
  template <class T> const T* chance(const std::vector<T>& v) { return v.empty() ? nullptr : &v[n.rng.below(uint32_t(v.size()))]; }
  template <class T> const T* chance(const std::vector<T>&&) = delete;   // it would point into a list that is gone
  template <class Key> static const Note* highest(const std::vector<Note>& v, Key key) {
    const auto at = std::max_element(v.begin(), v.end(), [&](const Note& a, const Note& b) { return key(a.player) < key(b.player); });
    return at == v.end() ? nullptr : &*at;
  }
  NewsItem& about(NewsItem& i, uint32_t p, uint32_t club, uint32_t other = kNobody) {
    i.player = p;
    i.team = club;
    i.other_team = other;
    return i;
  }
  // The club a move has taken him from: his own one still, or the one before when he is there already.
  uint32_t from_of(uint32_t p, uint32_t to) const {
    const Player& x = w.players[p];
    return x.team0 == to ? x.loan_owner : x.team0;
  }
};

// 0x1412D3C20 (ahead of it) and 0x1412D4DB0 (after it): a testimonial match. His best man who ends his career, else the opponent's best known one.
void testimonial(Transfers& t) {
  constexpr int kTestimonial = 103, kPractice = 58;
  const World& w = t.w;
  const auto man = [&](const Match& m) -> std::optional<uint32_t> {
    const auto best = [&](const Team& club, auto wanted, auto value) {
      std::optional<uint32_t> out;
      for (const uint32_t p : club.roster)
        if (p < w.players.size() && wanted(p) && (!out || value(p) > value(*out) || (value(p) == value(*out) && w.players[p].id30 <= w.players[*out].id30))) out = p;
      return out;
    };
    if (const auto own = best(t.own, [&](uint32_t p) { return ends_career(w.players[p]); }, [&](uint32_t p) { return t.rating(p); })) return own;
    const uint32_t opponent = m.home == t.own.handle ? m.away : m.home;
    const auto club = std::find_if(w.teams.begin(), w.teams.end(), [&](const Team& x) { return x.handle == opponent; });
    if (club == w.teams.end()) return std::nullopt;
    return best(*club, [](uint32_t) { return true; }, [&](uint32_t p) { return t.reputation(p); });
  };
  const auto tell = [&](int story, int variant, const Match& m) {
    const auto p = man(m);
    if (!p) return;
    NewsItem& i = t.about(t.n.tell(story, variant, {}, {t.name(*p)}), *p, w.players[*p].team0);
    i.reg = m.reg;
  };
  const auto one = [](const Match& m) { return m.reg == kTestimonial || m.reg == kPractice; };
  for (const Match& m : w.matches)
    if (m.date == w.date && !m.played && !m.recorded && one(m) && (m.home == t.own.handle || m.away == t.own.handle)) {
      tell(92, int(t.n.rng.below(3)), m);
      break;
    }
  if (const auto last = his_last_match(w); last && one(last->m)) if (const auto variant = t.n.draw_variant(93)) tell(93, *variant, last->m);
}

// 0x1412D3610: somebody has announced his last season; 0x1412D4500: the day a testimonial is arranged.
void retiring(Transfers& t) {
  constexpr int kAnnounced = 18;   // calendar event
  std::vector<uint32_t> men;
  for (const uint32_t p : t.own.roster) if (p < t.w.players.size() && ends_career(t.w.players[p])) men.push_back(p);
  const auto first = [&](auto value) { return *std::max_element(men.begin(), men.end(), [&](uint32_t a, uint32_t b) { return value(a) < value(b); }); };
  if (t.any(msg::kRetirement) && !men.empty()) {
    const uint32_t p = first([&](uint32_t x) { return view::affection_of(t.w, x); });
    t.about(t.n.tell(90, int(t.n.rng.below(3)), {}, {t.name(p)}), p, t.own.handle);
  }
  if (!calendar_has_event(t.w, kAnnounced, t.w.date)) return;
  if (men.empty()) {
    t.n.tell(91, 3, {}, {t.us}).team = t.own.handle;
    return;
  }
  const uint32_t p = first([&](uint32_t x) { return t.rating(x); });
  t.about(t.n.tell(91, int(t.n.rng.below(3)), {}, {t.name(p)}), p, t.own.handle);
}

void sought_after(Transfers& t) {
  constexpr int kBest = 10, kThisWindow = 2;   // the variant that speaks of the open window
  NewsPass& n = t.n;
  const World& w = t.w;
  std::vector<const PendingEvent*> found;
  for (const uint32_t p : t.own.roster) {
    if (p >= w.players.size() || n.place_in_squad(t.own, p) > kBest) continue;
    const auto e = std::find_if(w.player_events.pending.begin(), w.player_events.pending.end(), [&](const PendingEvent& x) { return x.player == p; });
    if (e != w.player_events.pending.end() && !e->matured && date_before(n.last_stop, e->date) && !date_before(w.date, e->date)) found.push_back(&*e);
  }
  const auto* one = t.chance(found);
  if (!one || !t.valid((*one)->club0())) return;
  const PendingEvent& e = **one;
  int variant = int(n.rng.below(4));
  if (variant == kThisWindow && !t.window_month) variant = std::array{0, 1, 3}[n.rng.below(3)];
  const TextValue name = t.name(e.player);
  NewsItem& i = variant ? n.tell(103, variant, {name}, {t.us, name, t.team(e.club0())}) : n.tell(103, 0, {name}, {t.us, name});
  t.about(i, e.player, t.own.handle, e.club0());
}

// 0x1412C7B20: a club has lost its interest. 0x1412CFA30: one has made an offer. 0x1412D0B20: one offers the release fee. 0x1412D8E00: he wants better terms.
void offers(Transfers& t) {
  constexpr int kHappy = 55, kImportant = 10;
  const World& w = t.w;
  const auto rating = [&](uint32_t p) { return t.rating(p); };
  if (!t.any(msg::kIncomingOffer)) {
    std::vector<Note> gone = t.notes({msg::kInterestEnded});
    std::erase_if(gone, [&](const Note& x) { return !squad_holds(w, x.player) || view::affection_of(w, x.player) < kHappy; });
    if (const Note* x = t.highest(gone, rating)) {
      const TextValue name = t.name(x->player), club = t.team(x->m->team);
      const int variant = int(t.n.rng.below(4));
      std::vector<TextValue> body = variant == 0 ? std::vector{name, t.us, club} : variant == 1 ? std::vector{t.coach, name, club} : std::vector{t.us, name, club};
      t.about(t.n.tell(104, variant, {name}, std::move(body)), x->player, t.own.handle, x->m->team);
    }
  }
  const std::vector<Note> made = t.notes({msg::kIncomingOffer});
  if (const Note* x = t.highest(made, rating); x && !t.any(msg::kFeeCapOffer, x->player) && t.n.place_in_squad(t.own, x->player) <= kImportant) {
    const TextValue name = t.name(x->player), club = t.team(x->m->team);
    const int variant = int(t.n.rng.below(4));
    t.about(t.n.tell(105, variant, {name}, variant ? std::vector{t.us, name, club} : std::vector{t.us, name}), x->player, t.own.handle, x->m->team);
  }
  std::vector<Note> release = t.notes({msg::kFeeCapOffer});
  std::erase_if(release, [&](const Note& x) {   // 0x140EE8D40
    for (const TrackerSlot& s : w.deals.lists[1])
      if (const Contract* c = slot_round_contract(w.deals.station, s, kContractTeam, 0); c && c->player == x.player) return !pays_fee_cap(w, t.n.t, c).value_or(false);
    return true;
  });
  if (const Note* x = t.highest(release, [&](uint32_t p) { return t.reputation(p); })) {
    const TextValue name = t.name(x->player), club = t.team(x->m->team);
    const int variant = int(t.n.rng.below(4));
    const std::array<std::vector<TextValue>, 4> body{{{name, club, t.us, name}, {name, t.us, name}, {club, name, t.coach}, {name, club, t.coach}}};
    NewsItem& i = t.about(t.n.tell(182, variant, {name}, body[size_t(variant)]), x->player, t.own.handle, x->m->team);
    if (variant == 1) i.quote.values = {club, t.us};
    if (variant == 3) i.quote.values = {name};
  }
  const std::vector<Note> better = t.notes({msg::kBetterTerms, 0x50});
  if (const Note* x = t.chance(better)) t.about(t.n.tell(237, 0, {}, {t.name(x->player)}), x->player, t.own.handle);
}

// Who has come, gone, been borrowed or come back: 0x1412D2A20, 0x1412CEF20, 0x1412D2180, 0x1412D14F0, 0x1412CC840, 0x1412D0460.
void moves(Transfers& t) {
  constexpr uint16_t kFromYouth = 3, kLoan = 1;
  constexpr int kStar = 6, kBest = 90;
  NewsPass& n = t.n;
  const World& w = t.w;
  const auto rating = [&](uint32_t p) { return t.rating(p); };

  std::vector<Note> lent = t.notes({msg::kPlayerJoined, msg::kPlayerLeft});
  std::erase_if(lent, [&](const Note& x) { return x.m->w28 != kLoan || (t.window_month && x.m->team == t.own.handle); });
  if (const Note* x = t.chance(lent)) {
    const uint32_t to = x->m->team, from = t.from_of(x->player, to);
    if (t.valid(from)) {
      const int story = from == t.own.handle ? 109 : 108, variant = int(n.rng.below(4));
      const TextValue name = t.name(x->player), old = t.team(from);
      std::vector<TextValue> body = variant == 0 ? std::vector{t.team(to), name, old} : variant == 1 && story == 109 ? std::vector{t.coach, name, old} : std::vector{old, name};
      t.about(n.tell(story, variant, {name}, std::move(body)), x->player, from, to);
    }
  }

  if (t.window_month) {
    std::vector<Note> come = t.notes({msg::kPlayerJoined});
    std::erase_if(come, [&](const Note& x) { return x.m->w2a == kFromYouth || !t.valid(w.players[x.player].team0) || t.any(msg::kLoanEnded, x.player); });
    if (const Note* x = t.highest(come, rating)) if (const auto variant = n.draw_variant(110))
      t.about(n.tell(110, *variant, {t.name(x->player)}, {t.us, t.name(x->player)}), x->player, t.own.handle);

    std::vector<Note> back = t.notes({msg::kLoanEnded});
    std::erase_if(back, [&](const Note& x) { return !squad_holds(w, x.player); });
    if (std::ranges::any_of(back, [&](const Note& x) { return t.rating(x.player) >= kBest; })) std::erase_if(back, [&](const Note& x) { return t.rating(x.player) < kBest; });
    if (const Note* x = t.chance(back))
      t.about(n.tell(111, int(n.rng.below(3)), {t.name(x->player)}, {t.us, t.name(x->player)}), x->player, t.own.handle);

    std::vector<Note> young = t.notes({msg::kPlayerJoinedNote});
    std::erase_if(young, [&](const Note& x) { return !squad_holds(w, x.player) || w.players[x.player].loan_owner != t.own.handle || t.reputation(x.player) < kStar; });
    if (const Note* x = t.chance(young)) if (const auto variant = n.draw_variant(112))
      t.about(n.tell(112, *variant, {}, {t.name(x->player)}), x->player, t.own.handle);
  }

  const auto sale = [&](int story, const Note& x, uint32_t from) {
    const int variant = int(n.rng.below(4));
    const TextValue name = t.name(x.player), to = t.team(x.m->team), old = t.team(from);
    std::vector<TextValue> body = variant ? std::vector{old, name} : story == 107 ? std::vector{to, name, old} : std::vector{to, old, name};
    NewsItem& i = t.about(n.tell(story, variant, {name, to}, std::move(body)), x.player, story == 107 ? from : x.m->team, story == 107 ? x.m->team : from);
    if (story == 107 && variant == 2) i.quote.values = {old};
    if (story == 106 && variant == 3) i.quote.values = {to};
  };
  if (t.window_month && !calendar_has_event(w, 5, w.date) && !calendar_has_event(w, 8, w.date)) {
    // His own man who has gone comes first, else a star between two others.
    std::vector<Note> gone, others;
    for (const Note& x : t.notes({msg::kPlayerLeft, msg::kBigTransfer})) {
      if (x.m->w28 != 0 || x.m->w2a != 0 || !t.valid(x.m->team) || !t.valid(w.players[x.player].team0)) continue;
      const uint32_t from = t.from_of(x.player, x.m->team);
      if (w.players[x.player].team0 == w.players[x.player].loan_owner || !t.valid(from)) continue;
      if (from == t.own.handle) gone.push_back(x);
      else if (x.m->team != t.own.handle && t.reputation(x.player) >= kStar) others.push_back(x);
    }
    if (const Note* x = t.highest(gone.empty() ? others : gone, [&](uint32_t p) { return t.reputation(p); })) sale(107, *x, t.from_of(x->player, x->m->team));
  }
  else if (!t.window_month && w.deadline_hours == 0) {
    // The original sorts them by a number it never fills in: the first one stays the first.
    for (const Note& x : t.notes({msg::kPlayerJoined, msg::kBigTransfer})) {
      if (x.m->w28 != 0) continue;
      const uint32_t from = t.from_of(x.player, x.m->team);
      if (t.valid(x.m->team) && t.valid(from) && from != x.m->team) sale(106, x, from);
      break;
    }
  }
}

// 0x1412CE360: an offer has been refused today. 0x1412C8D10: a contract is extended. 0x1412C61B0: one of the best five is for sale. 0x1412C6800: the youth team.
// 0x1412CDF10: a favourite of his speaks.
void talks(Transfers& t) {
  constexpr int kImportant = 5, kFirstSeason = 365;
  NewsPass& n = t.n;
  const World& w = t.w;
  std::vector<uint32_t> refused;
  for (const size_t list : {size_t{0}, size_t{1}})
    for (const TrackerSlot& s : w.deals.lists[list]) {
      if (s.negotiations.empty() || s.negotiations.front().rounds.empty() || s.negotiations.front().rounds.back().date_a != w.date) continue;
      if (const auto p = slot_subject(w.deals.station, s); p && *p < w.players.size() && talks_state(w, list, *p) == TalksState::refused) refused.push_back(*p);
    }
  if (const uint32_t* p = t.chance(refused); p && t.valid(w.players[*p].team0)) t.about(n.tell(113, 0, {t.name(*p)}, {t.name(*p)}), *p, w.players[*p].team0);

  // The best man of the squad with all who equal him, and the next two.
  std::vector<uint32_t> best;
  for (const uint32_t p : t.own.roster) if (p < w.players.size()) best.push_back(p);
  std::stable_sort(best.begin(), best.end(), [&](uint32_t a, uint32_t b) { return t.rating(a) > t.rating(b); });
  const size_t equal = size_t(std::count_if(best.begin(), best.end(), [&](uint32_t p) { return t.rating(p) == t.rating(best.front()); }));
  best.resize(std::min(best.size(), equal + 2));
  std::vector<Note> stars, others;
  for (const Note& x : t.notes({msg::kRenewalSigned})) if (squad_holds(w, x.player)) (std::ranges::find(best, x.player) != best.end() ? stars : others).push_back(x);
  if (const Note* x = t.chance(stars)) {
    if (const auto variant = n.draw_variant(239)) t.about(n.tell(239, *variant, {}, {t.name(x->player)}), x->player, t.own.handle).quote.values = {t.us};
  }
  else if (const Note* y = t.chance(others)) t.about(n.tell(114, 0, {t.name(y->player)}, {t.us, t.name(y->player)}), y->player, t.own.handle);

  if (t.window_month) {
    std::vector<Note> listed = t.notes({msg::kTransferListed});
    std::erase_if(listed, [&](const Note& x) { return !squad_holds(w, x.player) || n.place_in_squad(t.own, x.player) > kImportant; });
    if (const Note* x = t.chance(listed)) t.about(n.tell(115, 0, {t.name(x->player)}, {t.us, t.name(x->player)}), x->player, t.own.handle);
  }
  if (!is_invalid_date(w.season_start) && day_number(w.date) - day_number(w.season_start) > kFirstSeason)
    if (const auto listed = t.notes({msg::kYouthListed}); !listed.empty()) t.about(n.tell(121, 0, {}, {}), listed.front().player, t.own.handle);
  if (const auto ticked = t.notes({msg::kFavouriteRegistered}); !ticked.empty())
    t.about(n.tell(154, int(n.rng.below(5)), {}, {t.name(ticked.front().player), t.coach}), ticked.front().player, t.own.handle);
}

// 0x1412CB590: what he has bought while the last hours run.
void last_hours(Transfers& t) {
  constexpr size_t kBest = 3;
  const World& w = t.w;
  if (w.deadline_hours == 0 || w.deadline_hours >= 12) return;
  std::vector<uint32_t> best = t.own.roster;
  std::erase_if(best, [&](uint32_t p) { return p >= w.players.size(); });
  std::stable_sort(best.begin(), best.end(), [&](uint32_t a, uint32_t b) { return t.rating(a) > t.rating(b); });
  best.resize(std::min(best.size(), kBest));
  std::optional<uint32_t> star, other;
  for (const Note& x : t.notes({msg::kPurchaseAccepted})) {
    const uint32_t from = w.players[x.player].loan_owner;
    if (!t.valid(from) || from == t.own.handle) continue;
    if (std::ranges::find(best, x.player) != best.end()) star = x.player;   // the last one
    else if (!other) other = x.player;                                      // the first one
  }
  if (star) if (const auto variant = t.n.draw_variant(165)) t.about(t.n.tell(165, *variant, {}, {t.us, t.name(*star)}), *star, t.own.handle);
  if (!other) return;
  const Player& p = w.players[*other];
  const int variant = int(t.n.rng.below(4));
  std::vector<TextValue> body{t.team(p.team0), t.team(p.loan_owner), t.name(*other), t.name(*other)};
  if (variant >= 2) body.back() = t.team(p.team0), body.push_back(t.coach);
  t.about(t.n.tell(166, variant, {}, std::move(body)), *other, p.team0, p.loan_owner);
}

}  // namespace

void news_transfers(NewsPass& n) {
  Transfers t{n, n.w, *n.w.user_team(), pes::scout::transfer_window_date(n.w.date), {Kind::Team, n.w.manager_club}};
  last_hours(t);
  testimonial(t);
  retiring(t);
  sought_after(t);
  offers(t);
  moves(t);
  talks(t);
}

}  // namespace pes::ml::detail
