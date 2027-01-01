#include "ml/negotiation_news.h"

#include <algorithm>
#include <optional>
#include <utility>

#include "ml/accept_chance.h"
#include "ml/messages.h"
#include "ml/player_event.h"
#include "ml/user_commands.h"
#include "ml/user_offer.h"
#include "ml/user_precheck.h"
#include "ml/user_renewal.h"
#include "scout/club_plan.h"
#include "scout/day_calendar.h"

namespace pes::ml {
namespace {

constexpr uint32_t kNoTeam = 0xFFFFFFFFu;
constexpr int kNegotiationMail = 27, kLikely = 70;  // a chance from 70 on is a good one
enum Status { kOpen = 1, kRefused = 2 };           // Contract::status

// The sentences by their rows in the original's table (TextTables::talks).
enum Sentence : uint8_t {
  kRenewalAgreed = 0, kRenewalCounter = 1, kRenewalAgreedCool = 2, kRenewalCounterCool = 3, kRenewalYears = 4, kRenewalUnhappy = 5, kRenewalWage = 6, kRenewalNo = 7, kRenewalLoyalty = 8,
  kBuyAgreed = 9, kBuyCounter = 10, kBuyRefused = 11, kClubWantsMore = 13, kClubHardly = 14, kClubReason = 15, kClubRole = 19, kPlayerCounter = 22, kPlayerCounterHardly = 23,
  kBid = 33, kLoanBid = 34, kSaleAgreed = 35, kSaleCounter = 36, kSaleCounterHardly = 37, kSaleRefused = 38, kBidReason = 39, kBidContractEnds = 54, kBidAfter16 = 55,
  kBidOther = 57, kDecline = 59, kThink = 60, kSell = 61, kLend = 62, kLetGo = 63, kReleaseFeePaid = 64,
};

struct Talks {
  size_t list = 0;
  const TrackerSlot& slot;
  const Contract *club = nullptr, *club_before = nullptr, *own = nullptr, *own_before = nullptr;  // the club's and the player's contract of the last two rounds
  uint32_t player = kNoTeam, buyer = kNoTeam, seller = kNoTeam;
  TalksState state = TalksState::none;
  bool loan() const { return club && !is_invalid_date(club->loan_date); }
};

// 0x140F23080
std::optional<Talks> talks_of(const World& w, size_t list, const TrackerSlot& slot) {
  const ContractStation& s = w.deals.station;
  Talks k{list, slot};
  k.club = slot_round_contract(s, slot, kContractTeam, 0);
  k.club_before = slot_round_contract(s, slot, kContractTeam, 1);
  k.own = slot_round_contract(s, slot, kContractPlayer, 0);
  k.own_before = slot_round_contract(s, slot, kContractPlayer, 1);
  const Contract* const c = k.club ? k.club : k.own;
  if (!c || contract_player(*c) >= w.players.size()) return std::nullopt;
  k.player = contract_player(*c);
  k.buyer = c->buyer;
  k.seller = k.club ? uint32_t(c->subject) : w.players[k.player].team0;
  k.state = talks_state(w, list, k.player);
  return k;
}

// A renewal (rules 0 to 2).
bool renewal(const ChanceContext& c, const Talks& k, Mail& m) {
  if (!k.own) return true;
  constexpr int kCool = -20;
  if (k.state == TalksState::accepted || k.state == TalksState::offered_again) {
    const auto score = negotiation_renewal_score(c.w, c.t, *k.own);
    if (!score) { c.issues.push_back("negotiation news: the renewal's score"); return false; }
    const bool agreed = k.state == TalksState::accepted;
    m.talks[0] = *score >= kCool ? agreed ? kRenewalAgreed : kRenewalCounter : agreed ? kRenewalAgreedCool : kRenewalCounterCool;
  } else if (k.state == TalksState::refused) {
    const auto why = renewal_refusal(c, *k.own);
    if (!why) return false;
    switch (*why) {
      case Refusal::plans: m.talks[0] = kRenewalNo; break;
      case Refusal::years: m.talks[0] = kRenewalYears; break;
      case Refusal::renewal_wage: m.talks[0] = kRenewalWage; break;
      case Refusal::morale: m.talks[0] = kRenewalUnhappy; break;
      case Refusal::loyalty: m.talks[0] = kRenewalLoyalty; break;
      default: break;
    }
  }
  return true;
}

// The manager wants to buy or to borrow (rules 3 to 9).
bool purchase(const ChanceContext& c, const Talks& k, Mail& m) {
  const bool from_club = k.seller != kNoTeam;
  if (k.state == TalksState::accepted) { m.talks[0] = kBuyAgreed; return true; }
  if (k.state == TalksState::offered_again) {
    m.talks[0] = kBuyCounter;
    m.team = k.seller;
    if (from_club && k.club && k.club->status == kOpen) {
      const int32_t before = k.club_before ? k.club_before->fee : 0;
      if (k.club->fee != before) {
        const auto chance = club_accept_chance(c, *k.club);
        if (!chance) return false;
        m.talks[1] = *chance < kLikely ? kClubHardly : kClubWantsMore;
        m.number = k.club->fee;
        m.money = k.club->fee - before;
      }
    }
    if (k.own && k.own->status == kOpen) {
      const auto chance = player_accept_chance(c, *k.own, k.own_before);
      if (!chance) return false;
      m.talks[2] = *chance < kLikely ? kPlayerCounterHardly : kPlayerCounter;
    }
    return true;
  }
  if (k.state != TalksState::refused) return true;
  m.talks[0] = kBuyRefused;
  m.team = k.seller;
  Refusal club = Refusal::none;
  if (from_club && k.club && k.club->status == kRefused) {
    const auto why = club_refusal(c, *k.club);
    if (!why) return false;
    club = *why;
    if (club != Refusal::none) m.talks[1] = uint8_t(kClubReason + int(club) - 1);
    if (m.talks[1] == kClubRole) m.code = uint8_t(c.w.dev[k.player].phase);
  }
  if (k.own && k.own->status == kRefused) {
    const auto why = player_refusal(c, *k.own, k.own_before, k.loan());
    if (!why) return false;
    // The sentences 24 to 32; those the club's reason would say again stay away.
    switch (*why) {
      case Refusal::standing: if (from_club && club != *why) m.talks[2] = 24; break;
      case Refusal::plans: m.talks[2] = 25; break;
      case Refusal::phase_19: if (from_club && club != *why) m.talks[2] = 26; break;
      case Refusal::phase_18: if (from_club && club != *why) m.talks[2] = 27; break;
      case Refusal::level: m.talks[2] = 28; break;
      case Refusal::rivals: if (club != *why) m.talks[2] = 29; break;
      case Refusal::wage: m.talks[2] = 30; break;
      case Refusal::years: m.talks[2] = 31; break;
      case Refusal::options: m.talks[2] = 32; break;
      default: break;
    }
  }
  return true;
}

// Another club's bid (rules 10, 11, 17 and 18): what it is, why it comes, and what the coach thinks of it.
void bid(const ChanceContext& c, const Talks& k, Mail& m) {
  const World& w = c.w;
  const Player& p = w.players[k.player];
  m.talks[0] = k.loan() ? kLoanBid : kBid;
  m.team = k.buyer;
  const auto& pending = w.player_events.pending;
  const auto event = std::find_if(pending.begin(), pending.end(), [&](const PendingEvent& e) { return e.player == k.player; });
  const int type = event == pending.end() ? 0 : event->type;
  constexpr int kLastPlain = 15, kContractEnds = 16, kLast = 20, kYear = 365;
  if (type > 0 && type <= kLastPlain) m.talks[1] = uint8_t(kBidReason + type - 1);
  else if (type == kContractEnds) m.talks[1] = days_between(contract_date(p), c.today) < kYear ? kBidContractEnds : kBidOther;
  else if (type > kContractEnds && type <= kLast) m.talks[1] = uint8_t(kBidAfter16 + type - kContractEnds - 1);

  const Team* const own = w.team_of(w.manager_club);
  if (!own) return;
  const scout::ClubPlan plan = scout::club_plan(w, c.t, size_t(own - w.teams.data()));
  constexpr uint32_t kYouth = 3, kPromising = 0x20;
  const int tier = (p.w13c & 15) == kYouth ? (scout::plan_flags_of(w, c.t, plan, k.player) & kPromising) ? 5 : 6 : scout::tier_of(w, c.t, plan, k.player);
  if (tier >= 1 && tier <= 7) m.talks[2] = tier <= 2 ? kDecline : tier <= 4 ? kThink : tier == 5 ? k.loan() ? kLend : kSell : kLetGo;
}

// A sale or a loan to another club (rules 10 to 18).
bool sale(const ChanceContext& c, const Talks& k, Mail& m) {
  switch (k.state) {
    case TalksState::offered: bid(c, k, m); return true;
    case TalksState::accepted: m.talks[0] = kSaleAgreed; break;
    case TalksState::refused: m.talks[0] = kSaleRefused; break;
    case TalksState::offered_again: {
      const auto chance = k.club ? club_accept_chance(c, *k.club) : std::optional<int>(0);
      if (!chance) return false;
      m.talks[0] = *chance >= kLikely ? kSaleCounter : kSaleCounterHardly;
      break;
    }
    default: return true;
  }
  m.team = k.buyer;
  if (k.state == TalksState::refused || !k.club || counter_rounds(k.slot, k.list) == 0) return true;
  const auto pays = pays_fee_cap(c.w, c.t, k.club);
  const auto cap = offer_fee_cap(c.w, c.t, k.player, k.buyer);
  if (!pays || !cap) { c.issues.push_back("negotiation news: the release fee"); return false; }
  if (*pays) { m.talks[0] = kReleaseFeePaid; m.number = *cap; }
  return true;
}

}  // namespace

void negotiation_news_day(World& w, const MlTables& t, uint32_t today, pes::competition::Xorshift128 rng, std::vector<std::string>& issues) {
  auto changed = std::exchange(w.deals.changed, {});
  if (changed.empty()) return;
  // The component does nothing while the manager is told that he has another club.
  if (std::any_of(w.messages.begin(), w.messages.end(), [](const World::Message& m) { return m.id == msg::kManagerJoinedClub; })) return;
  std::sort(changed.begin(), changed.end());
  changed.erase(std::unique(changed.begin(), changed.end()), changed.end());
  const scout::DayCalendar cal(w, false, issues);
  const ChanceContext c{w, t, cal, today, issues, &rng};
  for (const auto& [list, index] : changed) {
    if (index >= w.deals.lists[list].size() || w.deals.lists[list][index].negotiations.empty()) continue;
    const auto k = talks_of(w, list, w.deals.lists[list][index]);
    if (!k || (list == 2 && player_not_loan_bound(w, k->player))) continue;
    Mail m;
    m.mail = kNegotiationMail;
    m.number = m.money = 0;
    m.players[0] = player_message(w, 0, k->player).a;
    const bool known = list == 0 ? purchase(c, *k, m) : list == 1 ? sale(c, *k, m) : renewal(c, *k, m);
    if (known && m.talks[0] != Mail::kNoSentence) w.talks_news.push_back(m);
  }
}

}  // namespace pes::ml
