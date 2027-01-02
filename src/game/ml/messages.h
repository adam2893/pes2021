#pragma once
// The manager's message store (World::messages, manager record +0x80A98): the record operations, the message ids the rules post, and the
// rules that belong to no other subsystem. The other rules post at their own place with post_message. Catalogue: docs/s1d-messages.tsv.
// fidelity: exact for the store operations (read from the disassembly, checked against the dumps in their comments). A rule's payload is
// taken from its call site; the evidence per id is in the catalogue. The reply paths are not ported.

#include <cstdint>
#include <array>
#include <span>

#include "ml/ml_day.h"

namespace pes::ml {

// Message ids (record +0). A payload field a comment does not name keeps the free image's value.
namespace msg {
inline constexpr uint32_t kRetirement = 0x01;          // a: player
inline constexpr uint32_t kInjury = 0x04;              // a: player, team: his club, w28: injury type, w2c: today; every club's players
inline constexpr uint32_t kInjuryMatch = 0x05;         // as kInjury with w30: the competition; hurt in the manager's match (0x14134AA50), beside a kInjury
inline constexpr uint32_t kInjuryMatchSecond = 0x06;   // the same, from the second mark of the match
inline constexpr uint32_t kInjuryMatchLight = 0x07;    // the same, the lighter kind. The texts of the three are not read
inline constexpr uint32_t kInjuryUser = 0x08;          // as kInjury, the user club's players only
inline constexpr uint32_t kInjuryHealed = 0x09;        // a: player
inline constexpr uint32_t kScoutedNobody = 0x0B;       // no payload; a scout record that holds nobody, once until its next find
inline constexpr uint32_t kBestPlayer = 0x0F;          // a: player, w28: day index, w30: regulation; the awards of a finished competition (ml/awards.h)
inline constexpr uint32_t kTopScorer = 0x11;           // as kBestPlayer
inline constexpr uint32_t kTopAssists = 0x13;          // as kBestPlayer
inline constexpr uint32_t kYouthListed = 0x16;         // a: player, w28: class (field 0x30, at most 7)
inline constexpr uint32_t kCupQuarterFinal = 0x18;     // w28: day index, w2c: today, w30: regulation; also 0x19 (semi-final) and 0x1A (final)
inline constexpr uint32_t kCompetitionFinished = 0x1B; // w28: day index, w2c: today, w30: regulation
inline constexpr uint32_t kPlayerJoined = 0x1C;        // a: player, team: the user club, w28: move kind, w2a: his state before the move (3: youth list)
inline constexpr uint32_t kLoanEnded = 0x1D;           // a: player
inline constexpr uint32_t kEmergencySigning = 0x1E;    // team: the user club, which was short of players (ml/user_commands.h emergency_signing)
inline constexpr uint32_t kPlayerLeft = 0x1F;          // a: player, team: the new club, w28: move kind, w2a: 1 when the fee reaches the held offer value
inline constexpr uint32_t kPlayerLeftFree = 0x23;      // a: player, team: the new club; kind 0 without a fee
inline constexpr uint32_t kScoutedSpecial = 0x24;      // a: player, team: his club, w28: search class 6..8, w2a: the value asked for
inline constexpr uint32_t kBackTired = 0x29;           // no payload; one of the user's internationals is back below 100 stamina
inline constexpr uint32_t kBackTiredQualifier = 0x2A;  // as kBackTired, from qualifiers (regulations 37..40)
inline constexpr uint32_t kBackTiredContinental = 0x2B; // as kBackTired, from a continental national cup (41..46, 104)
inline constexpr uint32_t kBackTiredWorldCup = 0x2C;   // as kBackTired, from the World Cup (34, 35)
inline constexpr uint32_t kManagerJoinedClub = 0x2D;   // no payload; the manager has another club (ml/manager_posts.h)
inline constexpr uint32_t kIncomingOffer = 0x2E;       // a: player, team: the buyer
inline constexpr uint32_t kScoutedPlayers = 0x2F;      // a: the player when there is one, w28: how many
inline constexpr uint32_t kCoachChanged = 0x30;        // team: the club he leaves, w20: the coach, w24: his id, w28: the day of the year
inline constexpr uint32_t kManagerJoinedNation = 0x31; // as kCoachChanged, team: the national team he takes or keeps
inline constexpr uint32_t kGrowthSpurt = 0x33;         // a: player
inline constexpr uint32_t kSkillLearned = 0x34;        // a: player, w28: the skill's field id (60..107)
inline constexpr uint32_t kPlayerJoinedNote = 0x36;    // a: player; with kPlayerJoined
inline constexpr uint32_t kTransferListed = 0x37;      // a: player the manager has put on, or left on, the transfer list
inline constexpr uint32_t kWindowLastDay = 0x38;       // no payload
inline constexpr uint32_t kRoleChanged = 0x39;         // a: player, w28: his new role (development phase); from the user development pass
inline constexpr uint32_t kFavouriteRegistered = 0x3A; // a: player the manager has ticked as a favourite the day before
inline constexpr uint32_t kClubOffer = 0x3B;           // team: the club that offers the manager a post, w2c: today
inline constexpr uint32_t kRequestRefused = 0x3C;      // team: the club he had asked, w2c: today
inline constexpr uint32_t kInterestEnded = 0x3F;       // a: player, team: the club whose interest ended without an offer
inline constexpr uint32_t kRenewalSigned = 0x40;       // a: player
inline constexpr uint32_t kNewSigning = 0x41;          // a: player, team: the user club, w28: move kind
inline constexpr uint32_t kBigTransfer = 0x42;         // a: player, team: the new club, w28: move kind; class 6 or more, no user club
inline constexpr uint32_t kClubRanking = 0x46;         // team: the user club, w28: rank
inline constexpr uint32_t kReviewDone = 0x47;          // no payload; calendar event 0x2F (its text is not read)
inline constexpr uint32_t kBetterTerms = 0x4F;         // a: a player of the user club who asks for better terms, once
inline constexpr uint32_t kLowOfferValue = 0x51;       // a, b, c: up to three players whose contract's offer value is below their value
inline constexpr uint32_t kFeeCapOffer = 0x52;         // as kIncomingOffer, w28 | w2a << 16: the gross fee
inline constexpr uint32_t kFreeAgreement = 0x53;       // as kIncomingOffer; no fee, and the club has passed the player's renewal over
inline constexpr uint32_t kObjectiveGiven = 0x54;      // a: the objective's player, team, w28: objective id, w2a: its parameter, w2c: today, w30: regulation
inline constexpr uint32_t kObjectiveMet = 0x56;        // as kObjectiveGiven
inline constexpr uint32_t kObjectiveFailed = 0x57;     // as kObjectiveGiven
inline constexpr uint32_t kDismissed = 0x58;           // w2c: today; the manager loses his club and his national team
inline constexpr uint32_t kInvited = 0x5C;             // w2c: today, w30: regulation 105..107
inline constexpr uint32_t kTreble = 0x5D;              // w2c: today; league, national cup and continental cup won in one season
inline constexpr uint32_t kTrebleBothHalves = 0x61;    // as kTreble, with both halves of a two-part league
inline constexpr uint32_t kObjectiveTalk = 0x73;       // no payload; the scenes about the season objective (ml/scenes.h)
inline constexpr uint32_t kSceneNews = 0x74;           // w28: the story scene's id
inline constexpr uint32_t kMonthlyEleven = 0x63;       // a, b, c: the user's players in his league's eleven of the month, w28: how many more, w2c: its date, w30: the league
inline constexpr uint32_t kRenewalsDue = 0x65;         // w28: requests opened or answered, w2a: players passed over
inline constexpr uint32_t kTalksClosedDeadline = 0x6D; // no payload
// The manager's own actions on the negotiation screen (0x140CC19D0): `a` is the player. counter_rounds: ml/user_commands.cpp.
inline constexpr uint32_t kPurchaseAccepted = 0x6E;    // a, w28: counter rounds
inline constexpr uint32_t kSaleAccepted = 0x6F;        // a, w28: counter rounds, w2a: the first fee in percent of the player's value
inline constexpr uint32_t kRenewalAccepted = 0x70;     // a, w28: counter rounds
inline constexpr uint32_t kTalksEndedByUser = 0x71;    // a, w28: tracker list
inline constexpr uint32_t kOwnerReward = 0x72;         // w28 | w2a << 16: amount
inline constexpr uint32_t kTalksClosed = 0x76;         // a: player, w28: tracker list
}  // namespace msg

// FUN_140AC6EA0: a record cleared to the free image: id 0xFF, the three payloads SquadRef_Invalid (index 0xFFFF, id 0), team
// Team_InvalidHandle, +0x20 the six bytes of DAT_14351AE48 (0xFFFF, 0, 0xFFFFFFFF), +0x28/+0x2A 0, +0x2C Date_Invalid, +0x30 0xFFFF,
// +0x34 Date_Invalid. Every free record of the captured dumps has exactly these 0x38 bytes (1,091 of 1,091 in probes 42 and 74).
void message_clear(World::Message& m);

// The free image with an id: what a poster starts from (the captured records hold the free image in every field a poster does not set).
World::Message new_message(uint32_t id);
World::Message player_message(const World& w, uint32_t id, uint32_t player);  // new_message with the player's ref (index, id) as `a`

// Manager_Messages_Post (0x1414DC4E0) and its record form (0x1414DC330), which store the same way: the record goes to the first free slot,
// its date is today unless it holds one. Refused (false) without a free slot, or when 16 records with id 0x36 or 10 with id 0x37 lie before
// the first free slot. A World without a store keeps none.
bool post_message(World& w, World::Message m);

// A record that holds amount as w28 (low half) and w2a (high half).
World::Message amount_message(uint32_t id, int32_t amount);

// Clears every record whose id is not in `keep` (a free record is cleared again, to the same image); records keep their slots.
// FUN_1414DC910 with a non-empty list, and FUN_1412F8780 with its fixed list.
void messages_keep_only(World& w, std::span<const uint32_t> keep);
// Clears every record with one of these ids (0x1412EE1F0 without a regulation).
void messages_drop(World& w, std::span<const uint32_t> ids);

// FUN_1412F8780's fixed keep list (bit mask 0x80000008000008 for ids up to 0x37, then 0x6E..0x70): the stop purge that
// MLScene_MatchDayPrep_StoreStatusDate (0x1412F8E60) runs on the manager's store when EditData +0x178950D is set, just before it
// stores today into +0x1789474 (World::duty_from). Probes 38-75: on all 118 dump pairs whose +0x1789474 changed, no record outside
// this list survived unchanged (private-reference/s1d/stop_pairs.py).
inline constexpr std::array<uint32_t, 6> kStopPurgeKeep = {3, 0x1B, 0x37, 0x6E, 0x6F, 0x70};

// MLScene_MatchDayPrep_StoreStatusDate (0x1412F8E60) after the day's matches and the stop purge, on every date the day job passes: the
// kCompetitionFinished record of each competition (parent or self) with a match in today's row goes, so when its next edition starts.
// Captures: 317 of 317 such records are gone in the next dump; of the 19,426 others 19,410 stay, 16 belong to pairs of two different runs or with a
// whole edition between the dumps (private-reference/s1d/rule1b.tsv).
void messages_match_day(World& w);

// ML_DayDriver's messages on the day being finished (w.date), in its order: kWindowLastDay on a day with event 5 or 8; then for each match of the
// day in a knock-out regulation (type 3) without a parent and with a number of rounds other than one, which the user club or his national team is in, the quarter-final, semi-final or
// final notice (rounds 0x33 to 0x35), once per regulation while the notice lives; then kInvited: on a day with event 0x32 for the first of regulations 105 and
// 107 whose new list holds the user club, on one with event 0x34 for regulation 106 (the lists the day draws, World::reg_teams).
void messages_driver_day(World& w);

// ML_UserClub_DailyUpdate (0x141330140) on the date the step reaches, after the stamina of that date: one kBackTired* record when a player of the user club
// with a national team is below 100 stamina. The competition is that of the last national match (+0x230 == 1), in day-table order, from the last stop (World::duty_from)
// to two days before `today`; without one of the named competitions only when the calendar has an international duty day since the stop (`duty`).
void internationals_back_message(World& w, uint32_t today, bool duty);

// ML_DayStep_Outer (0x1413007D0) on the new date, after the objectives: on a status-2 stop, kCompetitionFinished for every complete regulation
// in table order that no live record names. Not regulations 56, 57, 58 and 103, nor a regulation with a parent other than type 5; one with +0x230 == 1 needs a final
// (round 0x35) of its family dated less than 30 days ago. Then sub_140FC7290 (event code 17): once a season kTreble or kTrebleBothHalves, when the
// user club, in a first division of a confederation with a champions' cup (regulations 4, 10, 16), has won that cup, its national cup and its league,
// or both halves (or both championship play-offs) of a two-part one, all complete.
void messages_outer_day(World& w, const CompetitionTables& t, bool stop_status_2);

// SdComponent_OnUserMove (0x140EFC120) for a move from or to the user club: the held contracts (on_user_move), then its messages. A player who
// leaves: kPlayerLeft, kPlayerLeftFree for a kind-0 move without a fee; his own joining records stay. One who joins: kNewSigning, kPlayerJoined and kPlayerJoinedNote, or kLoanEnded for kind 2.
void user_club_move(World& w, const UserMoveRecord& m, DealsReport* r = nullptr);

// How talks about a player stand, by the numbers of UserClub_NegotiationAlive (0x140EE7440 with 0x140EE61B0). `sent` / `sent_again`: the manager's own
// offer waits, the second from the second pair of rounds on; `offered` / `offered_again`: the other side's; `accepted`: they agreed to his;
// `ended`: over, but the message about it is still there; `agreed`: only the last word is missing.
enum class TalksState : uint8_t { none, sent, offered, sent_again, accepted, refused, offered_again, ended, agreed };
// In the user's tracker list 0 (he buys), 1 (he sells) or 2 (a renewal). The first slot about him decides, by its last rounds: a contract that is in
// force or unset does not count. Without a slot: a kTalksEndedByUser or kTalksClosed record about him and that list.
TalksState talks_state(const World& w, size_t list, uint32_t player);
inline bool negotiation_alive(const World& w, size_t list, uint32_t player) { return talks_state(w, list, player) != TalksState::none; }
inline bool negotiation_agreed(const World& w, size_t list, uint32_t player) { return talks_state(w, list, player) == TalksState::agreed; }
// Neither refused nor over.
inline bool in_open_talks(const World& w, size_t list, uint32_t player) {
  const TalksState s = talks_state(w, list, player);
  return s != TalksState::none && s != TalksState::refused && s != TalksState::ended;
}

// kBigTransfer for a move between other clubs of a player of class 6 or more.
void big_transfer_message(World& w, uint32_t player, uint32_t from, uint32_t to, bool loan);

// Whether a player of the user club deserves better terms (0x140EE7A40). His held offer value is above 0 and 1.4 times it below Finance_Player_Value, and
// one of: he is first or second in his league's assists or goals once the winter window has closed; or, with the league complete, he is in its eleven of the
// season, his squad meter is full, or the club is in the relegation zone and only six players or fewer of the squad are as good or better.
bool deserves_better_terms(const World& w, const MlTables& t, uint32_t player, uint32_t today);

// The user tracker's day in MLMode_DailyComponentsStep: tracker_daily_step on `date`, whose closed slots post kTalksClosed (and once
// kTalksClosedDeadline on an event-31 day), then sub_140F03F20 over the held entries without a retirement flag, an agreed sale or a requested renewal of
// state 3: kBetterTerms for each player who deserves better terms and has not asked yet, and on a day with event 3 or 6 one kLowOfferValue with the first three
// whose offer value is above 0 and below Finance_Player_Value.
void user_tracker_day(World& w, const MlTables& t, uint32_t date, DealsReport& r);

// The end of a day step that began on `first` with the store `before` (after the stop purge). run_day evaluates some rules of the date it reaches before
// rules of the date it leaves, so the records it posted are stored again in date order, which is the game's. After the records of each date that
// is not the last, the season purge of ML_DayDriver (0x141305FA6) when the date has event 0x19 and `august_start` is clear: it keeps 3, 0x1B, 0x1C, 0x1E, 0x1F,
// 0x2D and 0x39, and 0x2E when that date was a status-2 stop (`stop_status_2`, only `first` can be one).
void messages_settle_step(World& w, const std::vector<World::Message>& before, uint32_t first, bool august_start, bool stop_status_2);

}  // namespace pes::ml
