// A7 stage 1: the user club's contract station and negotiation tracker (docs/a7-stage1-tracker-2026-12-09.md; scope doc
// docs/t7-a7-scope-2026-12-07.md section 3). Persistent state (World::deals) plus the day rules read so far. fidelity: behavioural, static
// (probable; no capture). There is no producer of negotiations yet: the tests build them through add_negotiation.
//
// Statuses are numbers with provisional meanings (no semantic names): 0 created, 1 registered/open, 2 closed without a deal, 3 answered
// yes (the decision passes to the other side; corrected session 109, FINDINGS), 4 agreed, 5 in force, 6 withdrawn, 7 ended or superseded.
//
// Single-threaded port: the game's write scopes commit at the end of each dispatch or daily pass, and nothing reads a committed copy
// while a scope is open, so sequential calls give the same result (no snapshot copies).
#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <utility>
#include <vector>

#include "ml/date.h"

namespace pes::ml {

constexpr uint16_t kNoContract = 0xFFFF;
// Contract kinds. Coach contracts are a later stage (S1e); the store stays generic.
constexpr uint8_t kContractPlayer = 0;
constexpr uint8_t kContractTeam = 1;
constexpr uint8_t kContractAnyKind = 4;  // Negotiation_RoundRecordBack (0x140EE3B40): kind 4 accepts a contract of any kind

// Message ids the rules report to other components (the listeners are not ported).
constexpr uint32_t kMsgSlotClosed = 0x10C000E;    // at the station: a tracker slot closed
constexpr uint32_t kMsgUnregistered = 0x10C0014;  // listener message of ContractStation_Unregister
constexpr uint32_t kManagerMsgSlotClosed = 118;   // manager message, argument = tracker list number
constexpr uint32_t kManagerMsgSlotsClosedEvent = 109;  // after any 118 on a day with calendar event 31 (0x1F)
constexpr uint32_t kManagerMsgIncomingOffer = 46;  // AddNegotiation's new list-1 slot (A7 path I); argument = the contract id
constexpr uint16_t kCalendarEventSlotsClosed = 31;

enum BonusOption { kOptionAppearance, kOptionWin, kOptionGoal, kOptionCleanSheet };  // Contract::options by the kind each option class returns (slot +0x70)

struct Contract {
  uint16_t id = kNoContract;        // u16 id from the station (kNoContract: not registered yet)
  uint8_t kind = kContractPlayer;
  uint8_t status = 0;
  uint32_t status_date = kDateInvalid;  // the status's date (activation reads it for status 4)
  uint64_t subject = 0;                 // player key (kContractPlayer) or team handle (kContractTeam)
  std::vector<uint64_t> members;        // kContractTeam: the player keys the contract covers (list 0 slot joining)
  // A7 stage 2b, kContractPlayer renewals (PlayerContract payload +8 / +0xC and the four option values). kDateInvalid / 0 when the contract
  // carries none (stage-1 tests). The offer value (payload +0x10) is not held: it is unread (docs/a7-renewals-criteria-2026-12-08.md 4).
  uint32_t end = kDateInvalid;
  int32_t wage = 0;
  std::array<int32_t, 4> options{};     // by option kind 0..3; 0 = no option of that kind (every option a contract keeps is non-zero)
  // A7 path U2e: the bonus option's payload byte +12 (Contract_OptionIsFixed, 0x140EE9560). Set on the option the CPU counter adds
  // (sub_140F31280); copies keep it.
  std::array<bool, 4> option_fixed{};
  // A7 path E (session 105, probable). The base status member's +8: the offering club (Offer_Buyer), every kind. TeamContract payload:
  // `subject` is the seller (+0), then the player (+4, a player index here), the fee (+0x10) and the loan date (+0x14, kDateInvalid: no
  // loan); `members` is the ref vector (+0x18), which UserFinance_CommitAnswer treats as exchange players.
  uint32_t buyer = 0xFFFFFFFFu;
  uint32_t player = 0xFFFFFFFFu;
  int32_t fee = 0;
  uint32_t loan_date = kDateInvalid;
  // A7 path U1 (session 107, ml/user_offer.h). PlayerContract payload +0x10: the offer value (Finance_Player_OfferValue or 0).
  // TeamContract payload +0xC: the gross fee; +0x10 (`fee`, the one the answer and Contract_GetTermD read) is the cash fee, the gross fee
  // less the summed values of the exchange players (`members`), floored at 0: ComAgent_CounterDrawTeamFee 0x140F31BD0 writes +0xC and
  // then +0x10 that way (session 133 read; probable). Equal without exchange players, as in every probe 101 contract; the port's paths
  // that would write them with members fail closed. The TeamContract's options: a ResellOption (transfer drafts) or a BuyOutOption (loan drafts).
  int32_t offer_value = 0;
  int32_t fee_first = 0;
  struct Resell {          // ResellOption payload (sub_140F7AEB0 defaults): +0 value, +4 player (the contract's), +0xC byte, +0x10 buyer,
    int32_t value = 0;     // +0x14 seller
    uint8_t byte_c = 0;
    uint32_t buyer = 0xFFFFFFFFu;
    uint32_t seller = 0xFFFFFFFFu;
  };
  // BuyOutOption payload (sub_140F78C80 defaults): +0 value, +8 the PlayerContract handle, +0x10 byte (set by the exercise, A7 path L).
  // The held PlayerContract (buyer and player = the TeamContract's) is registered by the submit only when the option survives the prune,
  // i.e. the user enabled it (probe 102: PC 0x20 and TC 0x21; probe 100, not enabled: one id per loan). `held` is its station id
  // (kNoContract while it is a draft); end / wage / offer value are its terms as drafted (the station copy is the registered contract).
  struct BuyOut {
    int32_t value = 0;
    uint32_t end = kDateInvalid;  // the held PlayerContract's payload +8, +0xC, +0x10
    int32_t wage = 0;
    int32_t offer_value = 0;
    uint8_t byte_10 = 0;
    uint16_t held = kNoContract;
  };
  std::optional<Resell> resell;
  std::optional<BuyOut> buyout;
  // Port identity of one registration (A7 I2a-0, session 122): the game's references are weak handles whose count block dies when
  // ContractStation_Unregister (0x140F58730) sets its dead byte (vtable +32, 0x140EDF920). A reused station id is a new registration, so
  // a reference holds {id, serial}. 0 = never registered.
  uint32_t serial = 0;
};

// A weak reference to a registered contract (ModeHandle with ModeHandle_IsAlive 0x140EDF7C0): dead once the contract is unregistered.
struct ContractRef {
  uint16_t id = kNoContract;
  uint32_t serial = 0;
  bool operator==(const ContractRef&) const = default;
};

// The tracker's five-entry offer table (tracker data +0x330, 5 x 16 bytes; session 107): {+0 player ref, +8 fee cap, +0xC scouted flag}.
// Written by UserClubTracker_OfferTableAdd (0x140EF4280) after a list-0 submit into the first empty entry only (all five full: nothing),
// read by UserOffer_FeeCap and UserOffer_IsScoutedPlayer, cleared per player by CloseSlot / PostDeal_B (list 0, 0x140EF9520) and whole on
// a calendar event-31 day (UserClubTracker_DailyStep). Persists through save / load (probe 98). The padding bytes +0xD..+0xF are not
// written by the game's init (probe 98 shows stale bytes) and not held.
struct OfferEntry {
  uint64_t ref = 0xFFFF;  // SquadRef_Invalid: index 0xFFFF, id 0 (empty)
  int32_t cap = 0;
  uint8_t scouted = 0;
  bool empty() const { return (ref >> 32) == 0; }
};
constexpr size_t kOfferEntries = 5;

// The game's ContractStation: contracts in station order, the id free list, and the deferred unregistrations (persistent state).
struct ContractStation {
  struct Deferred { uint32_t date = kDateInvalid; std::vector<uint16_t> ids; };
  std::vector<Contract> contracts;
  // RegisterContract takes the free list's first id (assembly 0x140F580FE..0x140F58119, probable). Where and in which order Unregister's id
  // reaches the list is not read: it is appended here (guess).
  std::vector<uint16_t> free_ids;
  uint16_t max_id = kNoContract;   // highest id handed out; kNoContract: none yet, the first id is 0 (0x140F580E8, probable; probe 98 fits)
  std::vector<Deferred> deferred;
  uint32_t next_serial = 0;  // the last Contract::serial handed out (port identity, see ContractRef)
  bool empty() const { return contracts.empty() && free_ids.empty() && max_id == kNoContract && deferred.empty() && next_serial == 0; }
};

// One round of a negotiation. Round kind is carried, not interpreted.
struct Round {
  uint16_t contract = kNoContract;  // kNoContract from the contract's release on (release_contract), as a weak handle of the game
  uint8_t kind = 0;
  uint32_t date_a = kDateInvalid;  // the closing test (status 2 and today after it)
  uint32_t date_b = kDateInvalid;  // the lapse test (today after it)
};
// Ordered rounds; identity = the first round whose contract is still registered.
struct Negotiation { std::vector<Round> rounds; };
struct TrackerSlot { std::vector<Negotiation> negotiations; };

// A7 path U2a (ml/user_answer.h): where the port first met a mechanism it does not run after a draw the game also takes (a counter-offer:
// sub_140F289E0's tree draws more). From that point the World's RNG and negotiation state are not the game's; kept so a saved World says so.
struct UnsupportedBoundary {
  uint32_t date = kDateInvalid;
  uint16_t contract = kNoContract;
  bool set() const { return contract != kNoContract; }
};

// The squad screen's list window (ml/user_commands.h set_player_listing); 0: any offer.
constexpr uint8_t kOffersAboveValue = 1;  // "only accept offers that exceed the market price"
constexpr uint8_t kRefuseOffers = 2;      // "refuse all"

struct UserDeals {
  ContractStation station;
  std::array<std::vector<TrackerSlot>, 3> lists;  // the tracker's lists 0, 1, 2
  // A7 stage 2b: the tracker's per-player entries (40 slots, state dword +8): 1 renewal requested, 2 team condition failed. An entry exists
  // for every player of the user squad; only the non-zero states are held, keyed by player index (ml/user_renewal.h).
  std::map<uint32_t, uint8_t> entry_state;
  std::set<uint32_t> asked_better;  // the same slots' byte +14: the player has asked for better terms (message 0x4F), until he leaves
  std::map<uint32_t, uint8_t> offer_policy;  // the same slots' bytes +12 and +13: how the manager takes offers for the player (OfferPolicy), by player index
  // A7 path E: TransferManager's mode-0 queue (+0x108 list): each deal's contract ids, in queue order. TransferManager_RunDueDeals
  // executes a deal once any of its live contracts is dated on or before today (ml/user_commands.h).
  std::vector<std::vector<uint16_t>> queued;
  // A7 path L: the mode-1 queue (+0x108 list +0x18): buy-out deals (0x10C0009) not yet due; TransferManager_RunDueDeals runs them after
  // the mode-0 queue through ExecuteDeal_B.
  std::vector<std::vector<uint16_t>> queued_b;
  std::array<OfferEntry, kOfferEntries> offers{};  // A7 path U1: the five-entry offer table (see OfferEntry)
  // A7 path U2a: the CPU agent's negotiation lists (agent +0x128 + 24 * kind, 56-byte entries): copies of the negotiations whose round waits
  // for its date, by the last round's contract kind (0 PlayerContract, 1 TeamContract, 2 / 3 unused here), in queue order.
  std::array<std::vector<Negotiation>, 4> agent_lists;
  // A7 I3 (docs/a7-path-i3-criteria-2026-12-13.md): the CPU agent's list 4 (*(agent+0x128)+0x60): every negotiation ComAgent_PostDealMessage
  // (0x140F94340) posted, in posting order, with its contract group (Negotiation_GetGroup 0x140F01FA0: the shared group ContractGroups_FindOrAdd
  // gives a TeamContract and the PlayerContract that joins it; held here as the TeamContract's reference) and the agent's user club at posting
  // (ComAgent_RoundUsesWindowEnd's kind-1 test; constant while the port has no manager moves, S1e). The user's own round on an incoming offer
  // replaces the posted copy (agent_store).
  struct Posted {
    Negotiation negotiation;
    ContractRef group;
    uint32_t user_club = 0xFFFFFFFFu;
  };
  std::vector<Posted> agent_posted;
  UnsupportedBoundary first_unsupported;
  // UI-9: the slots {list, index} a negotiation was put into since the day's news were made (ml/negotiation_news.h). Not saved: only the other side's rounds make
  // news, and they come within the day's step.
  std::vector<std::pair<size_t, size_t>> changed;
  // UI-9: the players whose talks have news the user has not seen (+0x1675D34, 0x140F0A0B0): a hundred places, a further one is not noted. Only the marks read it.
  std::vector<uint32_t> unseen;
  void note_unseen(uint32_t player) { if (unseen.size() < 100 && std::ranges::find(unseen, player) == unseen.end()) unseen.push_back(player); }
  // A7 I2a-0 (session 122; docs/a7-path-i-criteria-2026-12-12.md 7.1a): the tracker's held-contract object (tracker +0x428): +0x68 the
  // entries (PlayerContracts, UserClub_Tracker_FindEntry's), +0x80 the loaned-in and +0x98 the loaned-out TeamContracts. Weak references
  // to registered contracts, in vector order; a dead one is skipped by every reader (the game erases it lazily in place, which keeps the
  // order of the live ones). `entries_known`: the setup pass (ml/user_entries.h) built them; false for a World loaded from a dump, whose
  // entries are unknown (readers report an unsupported boundary).
  std::vector<ContractRef> entries, loaned_in, loaned_out;
  bool entries_known = false;
  bool offers_empty() const {
    return std::all_of(offers.begin(), offers.end(), [](const OfferEntry& e) { return e.empty() && e.cap == 0 && e.scouted == 0; });
  }
  bool empty() const {
    return station.empty() && lists[0].empty() && lists[1].empty() && lists[2].empty() && entry_state.empty() && asked_better.empty() && offer_policy.empty() && queued.empty() && queued_b.empty() &&
           offers_empty() && std::all_of(agent_lists.begin(), agent_lists.end(), [](const auto& l) { return l.empty(); }) && agent_posted.empty() &&
           !first_unsupported.set() && entries.empty() && loaned_in.empty() && loaned_out.empty() && !entries_known;
  }
};

// What the rules would hand to other systems: listener message ids and the manager messages of the closed slots (stored by ml::user_tracker_day), contracts
// whose in-force switch needs the apply step (not ported), players dropped from the owner's 100-entry handle set (UserDeals::unseen).
struct DealsReport {
  std::vector<std::pair<uint32_t, uint64_t>> station_messages;  // {id, contract id} or {kMsgSlotClosed, first contract id of the negotiation}
  std::vector<std::pair<uint32_t, int>> manager_messages;       // {118, list} then maybe {109, 0}; {46, contract id} (path I)
  std::vector<uint32_t> closed_players;                         // the player of each {118, list}, in the same order
  std::vector<uint16_t> apply_requests;                         // status 4 -> 5 this pass; the contract stays registered
  std::vector<uint64_t> handle_set_removals;                    // player keys
  // A7 stage 2b (ml/user_renewal.h): what the renewal steps would hand on. Nothing is posted.
  std::vector<uint64_t> handle_set_adds;                        // player keys added to the 100-entry handle set (sub_140F0A0B0), request or not
  std::vector<std::array<int, 2>> renewal_counts;               // manager message 101: {A requests opened or answered, B skipped for another reason}
  struct Accepted { uint64_t player = 0; uint32_t end = kDateInvalid; int32_t wage = 0; };
  std::vector<Accepted> renewals_accepted;                      // automatic acceptances (record end and wage written)
  // A7 path U1: list-0 contracts the user club offered (round kind 1, status 1) whose round date has come: the CPU club's answer
  // (ComAgent_SendNegotiation -> ComAgent_AnswerOffer) is U2, not ported, so nothing answers them (reported, never invented).
  std::vector<uint16_t> unanswered_offers;
  // A7 path U2a: each CPU answer to a user offer, in the order given. outcome: ComAgent_AnswerOffer's value (2 refused, 3 answered yes,
  // 1 counter: not ported, nothing posted); chance -1 when no chance was computed; drew: one Below(100) was taken.
  struct Answer { uint16_t contract = kNoContract; uint8_t outcome = 0; int chance = -1; bool drew = false; };
  std::vector<Answer> answers;
};

// ContractStation_RegisterContract (0x140F58050). A contract with no id gets one (the free list's first, else 0 or max_id + 1); with an id it is inserted
// under it (a present id is only given the status). Returns the id, or kNoContract when the u16 ids are exhausted.
uint16_t register_contract(ContractStation& s, Contract c, uint8_t status);
const Contract* find_contract(const ContractStation& s, uint16_t id);
// A negotiation's identity: the contract of its first round that is still registered (nullptr: none).
const Contract* negotiation_identity(const ContractStation& s, const Negotiation& n);
// ContractStation_Unregister (0x140F58730): false for an unknown id; else removes it, frees the id, reports kMsgUnregistered.
bool unregister_contract(ContractStation& s, uint16_t id, DealsReport* r = nullptr);

// ContractStation_OnSlotClosed (0x140F584A0): the live contracts of every round (unique, round order) are released now (release_contract)
// when `date` is `today` or invalid, else on `date` (World::deals.station.deferred).
void on_slot_closed(UserDeals& d, const Negotiation& n, uint32_t date, uint32_t today, DealsReport* r = nullptr);

// ContractStation_Unregister with its 0x10C0014 listener (A7 I3): ComAgent_OnContractUnregistered (0x140F93210) runs first (the station
// posts before it removes; synchronous dispatch, probable), then the removal. false for an unknown id (no second release). The listener:
// (1) ComAgent_PurgeContract: every agent negotiation (lists 0..3 and list 4) with a live round on the contract is erased; (2) status 6:
// nothing more; (3) the list-4 negotiations of the contract's group (posting order, not the contract's own) are collected; (4) a released
// PlayerContract whose player is an exchange player (`members`) of a collected negotiation's live TeamContract round
// (team_contract_includes): nothing more (the TeamContract still owns the deal); (5) else each collected negotiation with a live last round: purged when that contract is a
// TeamContract whose seller is the posting user club (ComAgent_RoundUsesWindowEnd 0x140F93DA0, kind 1) or its status is 4 or 5, else
// closed today (0x10C000E -> on_slot_closed: its contracts released now).
bool release_contract(UserDeals& d, uint16_t id, DealsReport* r = nullptr);
// The station's deal messages (0x10C0007 ContractStation_PostDeal_C 0x140F54DF0, 0x10C0008 _PostDeal_B 0x140F54600, 0x10C0009 _PostDeal_A
// 0x140F52E30): the message holds whole negotiations. Their last rounds at status 4 are kept; once the deal is posted on, every other live
// round contract is unregistered. Returns those (negotiation and round order, unique); the caller releases them after executing or queueing.
std::vector<uint16_t> superseded_contracts(const UserDeals& d, const std::vector<Negotiation>& negotiations);
// ComAgent_PostDealMessage's list-4 push (A7 I3): `n` posted by the agent whose user club is `user_club`, in group `group`.
void agent_post(UserDeals& d, Negotiation n, ContractRef group, uint32_t user_club);

// ComAgent_RunDealStep's store (0x140F95A80, first loop): a round addressed to the CPU buyer replaces the negotiation about the same subject on
// the agent's list 4; its group stays. shortcut: without such an entry the game appends one; the port has one for every incoming offer it posted
// and does not know the group for the others (a World loaded from a dump), whose accept stays unsupported.
void agent_store(UserDeals& d, const Negotiation& n);
// ComAgent_RoundUsesWindowEnd (0x140F93DA0; PS4 0x1226570) in Master League (game kind 9; A7 I3b reading 2): round kind 1 -> a TeamContract
// whose seller is the user club; round kind 2 -> the contract's buyer is the user club; else false. The kind-9 component's vtable +0x58
// answer is taken as "is the user club" (inferred from probes 96 / 97 / 100 / 101 / 104, its body not read).
bool round_uses_window_end(uint32_t user_club, uint8_t round_kind, const Contract& c);
// The agent's list-4 negotiation for an exchange player's contract with `club` (0x140F90880 / 0x140F90BE0: by player and club); nullptr: none.
const Negotiation* exchange_negotiation(const UserDeals& d, uint64_t player, uint32_t club);

// TeamContract_IncludesPlayer (0x140F41B40; PS4 0x12ABEE0, same reading): the TeamContract's ref vector (payload +0x18, `members`, the
// exchange players) holds `player`; the TeamContract's own player (+4) is not compared (session 139 read; probable).
bool team_contract_includes(const Contract& tc, uint64_t player);
// The players UserClub_Tracker_HasPlayerWithStatus (0x140F02790) finds in lists 0..2 with the statuses 1, 3 and 4, as ScoutComponent_UserNegotiates
// (0x140F1CC60) asks: every negotiation's last round, when its contract is registered with such a status, gives the contract's player and a
// TeamContract's exchange players. Player indices in list order; probable (decompile).
std::vector<uint32_t> negotiated_players(const UserDeals& d);
// ComAgent_EvaluateNegotiation over list 4 for the negotiation holding `id` (A7 I3b): the live last-round contracts of the list-4
// negotiations in its group, in posting order. nullopt: no list-4 negotiation holds `id`.
std::optional<std::vector<uint16_t>> agent_group_last_contracts(const UserDeals& d, uint16_t id);
// ComAgent_PurgeContract (0x140F960E0): every agent negotiation (lists 0..3, then list 4) with a live round on `id` is erased.
void agent_purge(UserDeals& d, uint16_t id);

// sub_140F592C0 (station, player ref, buyer, seller, status) = ContractList_FindLoanTeamContract 0x140F4C130: the first registered
// TeamContract in station order with a valid loan date, that player, buyer and seller, and status `status` (0: any; asm session 122: the
// setup pass passes 0, the 0x10C0015 handler 4, then 5; PostDeal_B's and ContractExpiry_PostMove's argument is not read: any status).
Contract* find_loan_contract(ContractStation& s, uint32_t player, uint32_t buyer, uint32_t seller, uint8_t status = 0);
const Contract* find_loan_contract(const ContractStation& s, uint32_t player, uint32_t buyer, uint32_t seller, uint8_t status = 0);
// The player of a contract (PlayerContract: subject; TeamContract: player); 0x140EE3840 reads payload +0 / +4.
inline uint32_t contract_player(const Contract& c) { return c.kind == kContractPlayer ? uint32_t(c.subject) : c.player; }
// A slot's subject player (0x140EE39F0): the first negotiation, in order, whose identity contract names a player. shortcut: the game first
// asks 0x140EE3CE0 (408 lines, not read); every slot a port producer makes holds negotiations about one player, so the answer is the same.
std::optional<uint32_t> slot_subject(const ContractStation& s, const TrackerSlot& slot);
// UserClubTracker_SlotContract (0x140EE3CE0 through 0x140EE2A50; session 128, probable): the first negotiation, in slot order, whose round
// at index count - 1 - back (Negotiation_RoundRecordBack 0x140EE3B40) holds a live contract of `kind` (kContractAnyKind: any kind); nullptr when none. (The kind-0 search
// runs twice, the second time for the first one's player: the same negotiation.)
const Contract* slot_round_contract(const ContractStation& s, const TrackerSlot& slot, uint8_t kind, size_t back);
// UserClubTracker_ClearList0Entry (0x140EF9520): the first entry for the player is reset. shortcut: the port matches the record index
// (the ref's low word); the game compares index and id, which differ only if the record was reused by a regen while the entry stood.
void clear_offer_entry(UserDeals& d, uint32_t player);

// What the CPU player search may not hand out because of the user club's deals (session 132, probable; FINDINGS "Session 132"; consumers:
// scout/player_search.cpp for the agents, ml/player_moves.cpp for the behavioural CPU transfer model).
// PlayerSearch_Index_Rebuild's exclusion list (FUN_140F97E80 = PS4 sub_1237A70), read by PlayerSearch_Index_Include: per TransferManager
// mode-0 deal in queue order, its first registered TeamContract's player (payload +4) and then its exchange players (members), else its last
// registered PlayerContract's player. The port's mode-0 queue (UserDeals::queued) holds the user club's deals only: CPU deals execute when
// they are agreed.
std::vector<uint32_t> queued_deal_players(const UserDeals& d);
// TransferManager_FindDealOfPlayer (sub_140F16C50 with the contract test 0x140F114A0, read session 135): the first mode-0 queued deal
// (UserDeals::queued) holding a live contract whose player is `player` (a PlayerContract's payload +0, a TeamContract's +4); nullptr when
// none. Transfer_PlayerHasQueuedDeal (0x140EE9F10) is `queued_deal_of(...) != nullptr`.
const std::vector<uint16_t>* queued_deal_of(const UserDeals& d, uint32_t player);
// PlayerSearch_Index_Refresh's first step (FUN_140F993A0): PlayerSearch_Index_MarkUsed for the player of each of the five offer-table
// entries, in table order (empty entries skipped). The port matches the record index (the ref's low word), as clear_offer_entry does.
std::vector<uint32_t> offer_table_players(const UserDeals& d);

// The message 0x10C000C for a copy of a negotiation whose last round is taken back: ContractStation_OnMessageC (0x140F58CF0) hands it first to
// the tracker (0x140EFBBC0: in every list and slot the negotiation about the same contract loses its last round, or goes when it was the only
// one) and to the agent (0x140F963E0: lists 0..3 drop it; list 4 loses the round too, but not when its copy is shorter), then gives the
// round's contract status 6 and releases it, unless the round before holds the same contract. Static; probable.
void withdraw_last_round(UserDeals& d, const Negotiation& n, DealsReport* r = nullptr);

// UserClubTracker_CloseSlot (0x140EF64A0). false when out of range. Closes the slot's negotiations whose last round's contract is live
// (status 2, then on_slot_closed with today when `today_flag`, else today + 1) and empties the slot (it stays until compaction).
// List 0: the slot subject's offer-table entry is cleared first (0x140EF9520, session 107).
bool close_slot(UserDeals& d, size_t list, size_t index, bool today_flag, uint32_t today, DealsReport* r = nullptr);

// UserClubTracker_DailyStep (0x140F04C70). `event31`: today has calendar event 31. Runs before scouting and the agents' pass. On an
// event-31 day the five-entry offer table is reset after the lists (and message 109); the 100-entry handle set reset there is not modelled.
void tracker_daily_step(UserDeals& d, uint32_t today, bool event31, DealsReport* r = nullptr);

// ContractStation_DailyPass (0x140F59140): ContractStation_DailyActivate (0x140F566E0), then ContractStation_ProcessDeferred (0x140F57460:
// every deferred entry dated today or earlier, in ascending contract id). run_day calls it once per stop, after the day's deal execution
// (ML_DayStep_Outer's tail; not on the dates a step passes), so a deferred entry is released on
// the first stop on or after its date (V5-1, session 136).
// The scan (station order): status 4 with a date on or before today -> 5 (reported in apply_requests) and the apply step; status 5 ->
// the apply step; status 7 -> unregistered. Apply (A7 I2a-0, criteria 7.1a item 6): a PlayerContract (0x140F56C20) stays while today is
// before its status date, or while the player's live entry has today on or before its end; a TeamContract (0x140F56F30) stays while today
// is before its status date, while a ResellOption is held and today is on or before NextContractWindowEnd(status date + 3 years), or, with
// a valid loan date, while it is held in loaned_in / loaned_out and today is on or before the loan date; otherwise unregistered (after the
// scan, in scan order). `window_end` is Calendar_NextContractWindowEnd; when it has no answer the contract is kept and the first
// unsupported boundary is recorded (fail closed: nothing is unregistered on an unknown date). With the entries unknown (a World loaded
// from a dump) the apply step is not decidable and is skipped: the contract stays registered (the behaviour before session 122).
using WindowEndFn = std::optional<uint32_t> (*)(const void* ctx, uint32_t date);
void station_daily_step(UserDeals& d, uint32_t today, WindowEndFn window_end = nullptr, const void* ctx = nullptr, DealsReport* r = nullptr);

// Weak references (ContractRef). `live` answers nullptr for a dead reference (unregistered, or its id since reused).
ContractRef reference(const Contract& c);
const Contract* live(const ContractStation& s, ContractRef ref);
Contract* live(ContractStation& s, ContractRef ref);
// UserClub_Tracker_FindEntry (0x140F01FE0): the first live entry whose PlayerContract is about `player` (payload +0 = the player).
const Contract* find_entry(const UserDeals& d, uint32_t player);

// The user club's move handlers for the tracker's held contracts (criteria 7.1a items 3-5). Move record types: 0 a transfer (Mode0 kind
// 0), 1 a loan (kind 1), 2 a loan return, 3 the buy-out (ExecuteDeal_B), 4 a contract expiry, 5 a departure, 6 (not produced by the
// port). `pc` is the move record's PlayerContract (+0x20; kNoContract: none).
struct UserMoveRecord {
  uint8_t type = 0;
  uint32_t player = 0xFFFFFFFFu;
  uint32_t from = 0xFFFFFFFFu, to = 0xFFFFFFFFu;  // team handles
  uint16_t pc = kNoContract;
  int32_t fee = 0;    // +0x14
  uint8_t state = 0;  // +0x28: the player's state (+0x13C bits 0-3) before the move; 3 = from the youth list
};
// SdComponent_OnDealExecuted (0x140EFAB50, message 0x10C0016 from TransferManager_ExecuteDeal with the user club buying): the first live
// entry about the deal PlayerContract's player gets status 7 and is replaced in place by it; none -> it is appended.
void on_deal_executed(UserDeals& d, uint16_t pc);
// SdComponent_OnUserMove (0x140EFC120, message 0x10C0015), the held-contract part only (the handler's other steps are elsewhere).
// True when a player leaves on a PlayerContract and the fee reaches the offer value of the entry held about him.
bool on_user_move(UserDeals& d, uint32_t user_club, const UserMoveRecord& m, DealsReport* r = nullptr);
// SdComponent_OnMessage17 (0x140EFB430, message 0x10C0017: a buy-out move of the user club).
void on_buyout_move(UserDeals& d, uint32_t user_club, const UserMoveRecord& m);

enum class AddResult { Replaced, Appended, Joined, NoSubject, NoSlot, Unsupported };
// UserClubTracker_AddNegotiation (0x140F093E0): a negotiation with the same subject anywhere (the given list first, then the others) is
// replaced in place; else list 1 appends a new slot when the last round's contract is a TeamContract (vtable +0x50 == 1) and reports
// manager message 46 (A7 path I, session 119; messages 82 / 83 and the follow-up sub_140F06470 are not ported: conditions unread), any
// other list-1 negotiation is dropped (NoSlot); list 0 joins the slot whose team contract includes the player. List 2 has no
// insertion branch (read 2026-12-08: the function returns after the replace scan): a list-2 negotiation is only ever replaced, never
// added, so NoSlot when there is none; the renewal commit appends the slot itself (user_renewal). Any list above 2: Unsupported.
// NoSubject: no round's contract is registered, or a list-0 negotiation is not about a player.
AddResult add_negotiation(UserDeals& d, size_t list, Negotiation n, DealsReport* r = nullptr);

}  // namespace pes::ml
