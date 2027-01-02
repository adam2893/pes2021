#include "ml/going_on.h"

#include "ml/calendar.h"
#include "ml/date.h"
#include "ml/manager_posts.h"
#include "ml/messages.h"
#include "ml/national_squads.h"
#include "ml/user_commands.h"
#include "ml/user_precheck.h"
#include "ml/user_tracker.h"

namespace pes::ml {
namespace {

constexpr uint32_t kNoTeam = pes::competition::kInvalidTeamHandle;
constexpr int kNationalChoiceDay = 12, kClubChoiceDay = 26;  // calendar events: 4 August; 30 June and 31 December
// Texts of the game.
constexpr uint32_t kFullFee = 0xE301F6, kFreeTransfer = 0xE3020E, kChooseClub = 0x116027E;
constexpr uint32_t kTakesClub = 0x10E0080, kStaysAtClub = 0x10E007F, kTakesNation = 0x10E0083, kNoNation = 0x10E0084;
constexpr uint32_t kSquadForFriendly = 0x10E0081, kSquadForCompetition = 0x10E0082;
constexpr int kFriendlies = 56;

struct ForcedSales {
  std::vector<const Contract*> bids;
  bool full_fee = false;
};

ForcedSales forced_sales(const World& w, const MlTables& t) {
  ForcedSales out;
  for (const TrackerSlot& slot : w.deals.lists[1]) {
    const Contract* bid = slot_round_contract(w.deals.station, slot, kContractTeam, 0);
    if (!bid) continue;
    const TalksState s = talks_state(w, 1, bid->player);
    if (s != TalksState::offered && s != TalksState::accepted && s != TalksState::offered_again) continue;
    const bool at_cap = pays_fee_cap(w, t, bid).value_or(false);
    if (!at_cap && !leaves_for_nothing(w, bid)) continue;
    out.bids.push_back(bid);
    out.full_fee = out.full_fee || at_cap;
  }
  return out;
}

}  // namespace

std::optional<GoingOnQuestion> before_going_on(const World& w, const MlTables& t, GoingOn how) {
  using Kind = GoingOnQuestion::Kind;
  if (!w.job.dismissed)
    if (const ForcedSales sales = forced_sales(w, t); !sales.bids.empty()) {
      GoingOnQuestion q{Kind::sales, {sales.full_fee ? kFullFee : kFreeTransfer, {}}, {}};
      for (const Contract* bid : sales.bids) q.players.push_back(bid->player);
      return q;
    }
  if (how != GoingOn::day) return std::nullopt;
  if (must_choose_club(w)) return GoingOnQuestion{Kind::choose_club, {kChooseClub, {}}, {}};
  const auto confirm = [](uint32_t text, uint32_t team) {
    GoingOnQuestion q{Kind::confirm, {text, {}}, {}};
    if (team != kNoTeam) q.text.values.push_back({TextValue::Kind::Team, team});
    return q;
  };
  if (calendar_has_event(w, kClubChoiceDay, w.date)) {
    const uint32_t chosen = w.manager_offers.chosen_club;
    return chosen != kNoTeam && chosen != w.manager_club ? confirm(kTakesClub, chosen) : confirm(kStaysAtClub, kNoTeam);
  }
  if (calendar_has_event(w, kNationalChoiceDay, w.date) && date_year(w.date) != date_year(w.season_start)) {   // 0x14151D0A0 compares the years: never in the first
    const uint32_t chosen = w.manager_offers.chosen_nation;
    return chosen != kNoTeam ? confirm(kTakesNation, chosen) : confirm(kNoNation, kNoTeam);
  }
  if (calendar_has_event(w, kCallUpDay, w.date) && w.national_job != kNoTeam) {
    const int reg = *call_up_competition(w, w.date);
    GoingOnQuestion q = confirm(reg == kFriendlies ? kSquadForFriendly : kSquadForCompetition, kNoTeam);
    if (reg != kFriendlies) q.text.values.push_back({TextValue::Kind::Competition, uint32_t(reg)});
    return q;
  }
  return std::nullopt;
}

bool accept_forced_sales(World& w, const MlTables& t, pes::competition::Xorshift128& rng, DealsReport* r) {
  // By contract: a sale that is carried out at once takes its slot away.
  std::vector<uint16_t> ids;
  for (const Contract* bid : forced_sales(w, t).bids) ids.push_back(bid->id);
  bool all = true;
  for (const uint16_t id : ids) {
    UserCommand c;
    c.id = kCmdAcceptOffer;
    c.contract_a = id;
    all = run_user_command(w, t, c, r, &rng).result == CommandResult::Done && all;
  }
  return all;
}

}  // namespace pes::ml
