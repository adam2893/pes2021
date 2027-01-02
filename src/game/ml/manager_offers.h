// The manager's own career, first part: which clubs and national teams offer him a post, his own request to a club, and how long an offer stands.
//
// Clubs (UserCoachAgent_GenerateClubOffers 0x140FA21B0, calendar event 13): 9 May and 7 November one club near his own in its league; 13 June and
// 12 December one club near his place in the leagues of the same division level of his confederation; 28 June and 30 December his own club again,
// one club of his league and one of another confederation. Nations (0x140FA2D40, event 12, 4 August from the second year on): his present team, the
// team of his own country, one team per confederation. A club's offer stands until the next event 26 (30 June, 31 December), a nation's for the day.
// A club's offer that is not taken lapses without any effect. The original leaves the choice to the manager; nothing here chooses for him.
//
// Read 2026-12-25 (IDA; FINDINGS "S1e package C"). Equal to the original in the emulator (src/tools/oracle/spec_manager_offers.py).
// The 11 captured offers fit, the four on days with logged draws exactly (tests/game/manager_offers_test.cpp). Only read: how long an offer stands and
// on which day a request is answered.
// Not held: the contract objects of an offer (terms are the same for all: none are shown or read), the list of the last ten teams that made an offer
// (0x1414D7140, screens only).
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "competition/league_order.h"

namespace pes::ml {

struct World;
struct CompetitionTables;
struct MlTables;

inline constexpr uint16_t kNoCountry = 0x1FF;

struct PostOffer {
  uint32_t team = 0xFFFFFFFFu;
  uint32_t made = 0, answer_by = 0;  // dates; the offer is gone on the day after answer_by
  bool operator==(const PostOffer&) const = default;
};

// UserCoachAgentComponent's data (heap in the game, not EditData): a World loaded from a capture does not know the offers open in it.
struct ManagerOffers {
  std::vector<PostOffer> clubs, nations;  // in the order they came; at most one per team
  struct Request {                        // the club he has asked for an offer
    uint32_t club = 0xFFFFFFFFu, answer_on = 0;
    bool operator==(const Request&) const = default;
  };
  std::optional<Request> request;
  // The offer he wants to take, one of each list (agent data +10, +12). It is carried out when the game leaves the last day of the offers.
  uint32_t chosen_club = 0xFFFFFFFFu, chosen_nation = 0xFFFFFFFFu;
  bool club_unseen = false, nation_unseen = false;   // an offer has come since he looked at that list
  bool operator==(const ManagerOffers&) const = default;
};

// He chooses an offer that stands, or (invalid team) gives up the choice of a club or of a nation. Until the last day of the offers has passed he
// can choose another one. False, and nothing changes, when that team makes no offer.
bool choose_offer(World& w, uint32_t team);
void drop_choice(World& w, bool national);
void offers_seen(World& w, bool national);

// The game leaves `date` (UserCoachAgent_VtableSlot16 0x140FA7030, the last call of MLDay_TrackerComponentsStep): a chosen offer whose last day has come is
// agreed. His own team: he stays, nothing else happens. Another team: the coach of the new team leaves it, a coach without a team, drawn evenly, takes the
// old one (0x140F9F2D0), and all three moves are made in the same step (0x140F6A440), so with the old date. National offers that end without a choice end
// his national post in the same way (0x140FA7060): a national team is kept only by taking its offer. True when a post changed.
bool manager_offers_leave_day(World& w, const MlTables& t, uint32_t date, pes::competition::Xorshift128& rng, std::vector<std::string>* issues = nullptr);

// He asks a club for an offer ("Transfer Request", UserAgent_SetTargetClub 0x140F400C0): the answer comes on the later of today + 10 days and 45 days
// before the next transfer window. A request to another club drops the earlier one and an offer that came of it. False, and nothing changes, for his
// own club, for a side that is no club and for the club he has asked already.
// The original's page lets him choose among the clubs of the leagues, without his own and those that have made an offer (platform/offers_pages.cpp).
bool request_club(World& w, uint32_t club);

// One day of the manager's agents, `date`: the answer to his request (0x140FA4820), the end of offers past their day (0x140F40860), then the offers of
// the day's calendar events. After the clubs' transfers of the day.
void manager_offers_day(World& w, const CompetitionTables& t, uint32_t date, pes::competition::Xorshift128& rng);
// Whether that day does anything: a request answered, an offer ended, or a day of offers.
bool manager_offers_due(const World& w, uint32_t date);

}  // namespace pes::ml
