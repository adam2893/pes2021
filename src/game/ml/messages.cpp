#include "ml/messages.h"

#include <algorithm>

#include "ml/calendar.h"
#include "ml/career_values.h"
#include "ml/ml_day_internal.h"
#include "ml/regulation_queries.h"

namespace pes::ml {
namespace {

bool posted(const World& w, uint32_t id, uint16_t reg) {
  return std::any_of(w.messages.begin(), w.messages.end(), [&](const World::Message& m) { return m.id == id && m.w30 == reg; });
}

// A notice about a regulation, as the day functions post it: the day index, today and the regulation.
World::Message regulation_message(const World& w, uint32_t id, int reg) {
  World::Message m = new_message(id);
  m.w28 = uint16_t(day_of_year(w.date));
  m.w2c = w.date;
  m.w30 = uint16_t(reg);
  return m;
}

// +0x230 == 1 (ML_DayStep_Outer 0x141300F7E): a final (round 0x35) of the regulation's family whose date plus 30 days is after today.
bool recent_final(const World& w, int reg) {
  const int family = regulation_parent_or_self(w, reg);
  return std::any_of(w.matches.begin(), w.matches.end(), [&](const Match& m) {
    return m.round == 0x35 && regulation_parent_or_self(w, m.reg) == family && (!has_date(m.date) || day_number(m.date) + 30 > day_number(w.date));
  });
}

// UserClub_NegotiationAlive(1, player) == 8: the last TeamContract round of an incoming offer for the player is agreed (status 4, or status 3
// on a round of kind 2).
bool sale_agreed(const UserDeals& d, uint32_t player) {
  for (const TrackerSlot& slot : d.lists[1])
    for (const Negotiation& n : slot.negotiations) {
      if (n.rounds.empty()) continue;
      const Contract* c = find_contract(d.station, n.rounds.back().contract);
      if (c && c->kind == kContractTeam && c->player == player) return c->status == 4 || (c->status == 3 && n.rounds.back().kind == 2);
    }
  return false;
}

}  // namespace

void message_clear(World::Message& m) {
  m = World::Message{};
  m.id = 0xFF;
  m.a = m.b = m.c = 0xFFFF;  // SquadRef_Invalid: index 0xFFFF, id 0
  m.team = 0xFFFFFFFFu;
  m.w20 = 0xFFFF;
  m.w24 = 0xFFFFFFFFu;
  m.w2c = kDateInvalid;
  m.w30 = 0xFFFF;
  m.date = kDateInvalid;
}

World::Message new_message(uint32_t id) {
  World::Message m;
  message_clear(m);
  m.id = id;
  return m;
}

World::Message player_message(const World& w, uint32_t id, uint32_t player) {
  World::Message m = new_message(id);
  m.a = uint64_t(player) | uint64_t(w.players[player].id30) << 32;
  return m;
}

World::Message amount_message(uint32_t id, int32_t amount) {
  World::Message m = new_message(id);
  m.w28 = uint16_t(uint32_t(amount));
  m.w2a = uint16_t(uint32_t(amount) >> 16);
  return m;
}

bool post_message(World& w, World::Message m) {
  int n36 = 0, n37 = 0;
  for (World::Message& slot : w.messages) {
    if (slot.id == 0x36 && ++n36 >= 16) return false;
    if (slot.id == 0x37 && ++n37 >= 10) return false;
    if (slot.id != 0xFF) continue;
    if (is_invalid_date(m.date)) m.date = w.date;
    slot = m;
    return true;
  }
  return false;
}

void messages_keep_only(World& w, std::span<const uint32_t> keep) {
  for (World::Message& m : w.messages)
    if (std::find(keep.begin(), keep.end(), m.id) == keep.end()) message_clear(m);
}

void user_club_move(World& w, const UserMoveRecord& m, DealsReport* r) {
  if (m.from != w.manager_club && m.to != w.manager_club) return;
  const bool fee_reached = w.deals.entries_known && on_user_move(w.deals, w.manager_club, m, r);
  const auto post = [&](uint32_t id, uint16_t w2a) {
    World::Message n = player_message(w, id, m.player);
    n.team = m.to;
    n.w28 = m.type;
    n.w2a = w2a;
    post_message(w, n);
  };
  if (m.from == w.manager_club) {
    if (w.scene_active) {
      post(msg::kPlayerLeft, fee_reached);
      if (m.type == 0 && m.fee == 0) post(msg::kPlayerLeftFree, 0);
    }
    const uint64_t ref = player_message(w, 0, m.player).a;
    for (World::Message& n : w.messages)
      if ((n.id == msg::kPlayerJoined || n.id == msg::kNewSigning) && n.a == ref) message_clear(n);
    return;
  }
  if (!w.scene_active) return;
  if (m.type == 2) {
    post_message(w, player_message(w, msg::kLoanEnded, m.player));
    return;
  }
  post(msg::kNewSigning, 0);
  post(msg::kPlayerJoined, m.state);
  post_message(w, player_message(w, msg::kPlayerJoinedNote, m.player));
}

void big_transfer_message(World& w, uint32_t player, uint32_t from, uint32_t to, bool loan) {
  if (from == w.manager_club || to == w.manager_club || w.dev[player].f[0x30] < 6) return;
  World::Message m = player_message(w, msg::kBigTransfer, player);
  m.team = to;
  m.w28 = loan;
  post_message(w, m);
}

void user_tracker_day(World& w, const MlTables& t, uint32_t date, DealsReport& r) {
  if (w.deals.empty()) return;
  const size_t first = r.manager_messages.size();
  size_t closed = r.closed_players.size();
  tracker_daily_step(w.deals, date, calendar_has_event(w, kCalendarEventSlotsClosed, date), &r);
  for (size_t i = first; i < r.manager_messages.size(); ++i) {
    const auto [id, list] = r.manager_messages[i];
    World::Message m = new_message(id);
    if (id == msg::kTalksClosed) {
      if (const uint32_t p = r.closed_players[closed++]; p < w.players.size()) m = player_message(w, id, p);
      m.w28 = uint16_t(list);
    }
    m.date = date;
    post_message(w, m);
  }

  if (!w.scene_active || !w.deals.entries_known || !(calendar_has_event(w, 3, date) || calendar_has_event(w, 6, date))) return;
  World::Message low = new_message(msg::kLowOfferValue);
  low.date = date;
  uint64_t* const field[] = {&low.a, &low.b, &low.c};
  size_t n = 0;
  for (ContractRef ref : w.deals.entries) {
    const Contract* c = n < 3 ? live(w.deals.station, ref) : nullptr;
    const uint32_t p = c ? contract_player(*c) : 0xFFFFFFFFu;
    if (p >= w.players.size() || (w.players[p].w13c & 1u << 26) || sale_agreed(w.deals, p)) continue;
    if (const auto st = w.deals.entry_state.find(p); st != w.deals.entry_state.end() && st->second == 3) continue;
    if (c->offer_value > 0 && c->offer_value < record_value(w, t.rating, p)) *field[n++] = player_message(w, 0, p).a;
  }
  if (n) post_message(w, low);
}

void messages_driver_day(World& w) {
  if (w.messages.empty()) return;
  if (calendar_has_event(w, 5, w.date) || calendar_has_event(w, 8, w.date)) post_message(w, new_message(msg::kWindowLastDay));

  for (const Match* m : detail::todays_matches(w)) {
    const World::RegWords* r = m->date == w.date && m->round >= 0x33 && m->round <= 0x35 ? reg_of(w, m->reg) : nullptr;
    if (!r || r->type != 3 || r->w76 != -1 || filed_rounds(w, m->reg) == 1 || !lists_team(w, m->reg, w.club_job)) continue;
    const uint32_t id = msg::kCupQuarterFinal + uint32_t(m->round - 0x33);
    if (!posted(w, id, uint16_t(m->reg))) post_message(w, regulation_message(w, id, m->reg));
  }

  const bool icc = calendar_has_event(w, 0x32, w.date), winter = calendar_has_event(w, 0x34, w.date);
  for (int reg : {105, 106, 107}) {
    const auto l = w.reg_teams.find(reg);
    if (!(reg == 106 ? winter : icc) || l == w.reg_teams.end() || std::find(l->second.begin(), l->second.end(), w.manager_club) == l->second.end()) continue;
    World::Message m = regulation_message(w, msg::kInvited, reg);
    m.w28 = 0;
    post_message(w, m);
    break;
  }
}

void messages_settle_step(World& w, const std::vector<World::Message>& before, uint32_t first, bool august_start, bool stop_status_2) {
  if (w.messages.empty() || before.size() != w.messages.size()) return;
  std::vector<World::Message> posted;
  for (size_t i = 0; i < before.size(); ++i)
    if (w.messages[i].id != 0xFF && w.messages[i] != before[i]) {
      posted.push_back(w.messages[i]);
      message_clear(w.messages[i]);
    }
  std::stable_sort(posted.begin(), posted.end(), [](const World::Message& a, const World::Message& b) { return date_before(a.date, b.date); });
  auto next = posted.begin();
  for (int64_t d = day_number(first); d < day_number(w.date); ++d) {
    const uint32_t date = date_from_day_number(d);
    for (; next != posted.end() && !date_before(date, next->date); ++next) post_message(w, *next);
    if (august_start || !calendar_has_event(w, 0x19, date)) continue;
    std::vector<uint32_t> keep = {3, 0x1B, 0x1C, 0x1E, 0x1F, 0x2D, 0x39};
    if (stop_status_2 && date == first) keep.push_back(msg::kIncomingOffer);
    messages_keep_only(w, keep);
  }
  for (; next != posted.end(); ++next) post_message(w, *next);
}

void messages_match_day(World& w) {
  for (const Match& m : w.matches) {
    if (m.date != w.date) continue;
    const int reg = regulation_parent_or_self(w, m.reg);
    for (World::Message& r : w.messages)
      if (r.id == msg::kCompetitionFinished && r.w30 == reg) message_clear(r);
  }
}

namespace {
void treble_message(World& w, const MlTables& t) {
  const Team* u = w.user_team();
  if (w.treble_noted || !u) return;
  const int league = first_league_regulation(w, u->handle);
  const World::RegWords* l = league == -1 ? nullptr : reg_of(w, league);
  if (!l || l->w304 >> 30 != 1) return;
  const auto won = [&](int reg) { return reg != -1 && regulation_complete(w, reg) && leader_or_winner(w, reg) == u->handle; };
  const int group = confederation_group(w, league);
  if (!won(group == 0 ? 4 : group == 1 ? 10 : group == 2 ? 16 : -1) || !won(national_cup(w, league)) || !regulation_complete(w, league)) return;
  const bool halves = period_of(*l) == 6;
  if (halves) {
    const int first = linked_playoff(w, t, league, 9) != -1 ? 9 : 7;
    for (int period : {first, first + 1})
      if (const int part = last_country_regulation(w, area_of(*l), period); part == -1 || leader_or_winner(w, part) != u->handle) return;
  } else if (leader_or_winner(w, league) != u->handle) return;
  World::Message m = new_message(halves ? msg::kTrebleBothHalves : msg::kTreble);
  m.w2c = w.date;
  post_message(w, m);
  w.treble_noted = true;
}
}  // namespace

void messages_outer_day(World& w, const MlTables& t, bool stop_status_2) {
  if (calendar_has_event(w, 1, w.date)) w.treble_noted = false;
  if (w.messages.empty() || !stop_status_2) return;
  for (const auto& [reg, count] : w.regs) {
    const World::RegWords* r = reg_of(w, reg);
    if (!r || reg == 56 || reg == 57 || reg == 58 || reg == 103) continue;
    if (r->w76 != -1) {
      const World::RegWords* parent = reg_of(w, r->w76);
      if (!parent || parent->type != 5) continue;
    }
    if (posted(w, msg::kCompetitionFinished, uint16_t(reg)) || !regulation_complete(w, reg)) continue;
    if (r->w230 == 1 && !recent_final(w, reg)) continue;
    post_message(w, regulation_message(w, msg::kCompetitionFinished, reg));
  }
  treble_message(w, t);
}

}  // namespace pes::ml
