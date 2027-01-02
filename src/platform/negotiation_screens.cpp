#include "negotiation_screens.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <optional>

#include "ml/career_values.h"
#include "ml/contract_offer.h"
#include "ml/deadline_day.h"
#include "ml/messages.h"
#include "ml/negotiation_view.h"
#include "ml/user_offer.h"
#include "ml/user_precheck.h"
#include "ml/user_tracker.h"
#include "player_screens.h"
#include "screens/emblems.h"

namespace pes::platform {
namespace {

namespace view = ml::view;
using ml::TalksState;
using screens::NegotiationOffer;
using view::TalkKind;

// Texts of the game.
constexpr uint32_t kTeamTalks = 1901155, kPlayerTalks = 1901157, kInfo = 1704102;
constexpr uint32_t kInProgress = 1900578, kWaiting = 1901307, kFailed = 1901094, kSameTerms = 1901360, kAgreed = 1901110, kOfKind = 7078151, kTransfer = 42008754, kLoan = 1900565;
constexpr uint32_t kOnLoan = 1901209, kOnHold = 1900773, kNoRenewal = 1900852;
constexpr uint32_t kProposed = 42008746, kCurrent = 1901324, kFirstTeam = 2031725;
constexpr uint32_t kReleaseFee = 1901294, kContractEnds = 1704607, kAppearance = 1901152, kCleanSheet = 1901310, kGoal = 1901153, kWin = 1901197, kResale = 1901312, kTraded = 1901159;
constexpr uint32_t kOptionToBuy = 1901158, kFeeToBuy = 1901308, kPlayerBuyout = 1901309, kPerCent = 36831271, kNone = 393259, kOn = 7077898, kOff = 7077899;
constexpr uint32_t kHeight = 2293762, kWeight = 2294115;
constexpr uint32_t kConfirmSigning = 17891494, kReleased = 17891495, kSignsOnLoan = 17891496, kLeavesOnLoan = 17891497, kTrade = 17891498, kSignsByOption = 17891499, kYouthOnLoan = 17891691, kSellingOn = 17891747;
constexpr uint32_t kFeePaid = 17891500, kFeeReceived = 17891501, kSeverance = 18284999, kNoFee = 17891515, kWage = 17891502, kLoanClubPays = 17891503, kWeKeepPaying = 17891504, kWePayWage = 17891692;
constexpr uint32_t kPlacesLeft = 1900827, kRenewContract = 2031691, kFeeTooLow = 17891816, kProceed = 7077914;
constexpr uint32_t kTransferBudget = 1639046, kSalaryBudget = 1639047, kInformation = 3342558;
constexpr uint32_t kOnTheBooks = 17891605, kLetGo = 17891606, kExtended = 17891607, kExchanged = 17891608, kCheckBudget = 17891609;
constexpr uint32_t kTakesHours = 17891590, kLastTalks = 17891591, kLastHour = 17891593, kHoursToClose = 17039420;
const std::string kDash = "-";

class Texts {
 public:
  Texts(const CareerSession& s, const CareerScreens& c) : s_(s), c_(c) {}
  std::string of(uint32_t n, const std::vector<std::string>& values = {}) const { return s_.names.text(n, values); }
  std::string sum(int64_t hundreds) const { return amount(s_, hundreds); }
  std::string salary(int32_t yearly) const { return salary_amount(s_, yearly); }
  std::string salary_word() const { return platform::salary_word(s_); }
  // Against the round before, when it is another one (0x141567C50, whose sign stands before the number as on the pages about the club's money).
  std::string change(std::optional<int64_t> before, int64_t now) const {
    if (!before || *before == now) return "";
    return signed_amount(s_, now - *before);
  }
  std::string salary_change(std::optional<int64_t> before, int64_t now) const { return !before || *before == now ? "" : signed_salary(s_, int32_t(now - *before)); }
  std::string date(view::Day d) const { return d ? c_.date(d) : kDash; }
  std::string club(uint32_t team) const { return c_.club(team); }
  std::string listed(uint32_t player) const { return s_.names.listed_player(s_.career.world, player); }

 private:
  const CareerSession& s_;
  const CareerScreens& c_;
};

// The talks of a kind about a player, and in them the terms with the club and with him.
struct Talks {
  std::optional<view::TalkView::Terms> club, own;
  TalksState state = TalksState::none;
};
Talks talks_about(const ml::World& w, TalkKind kind, uint32_t player) {
  Talks out;
  out.state = ml::talks_state(w, size_t(kind), player);
  for (const view::TalkView& t : view::talks(w, kind)) {
    if (t.player != player) continue;
    for (const auto& x : t.terms) if (auto& side = x.personal ? out.own : out.club; !side) side = x;
    break;
  }
  if (out.club && out.club->loan_until) out.own.reset();   // the borrowing club takes his contract as it is
  return out;
}

uint32_t state_text(TalksState s) {
  switch (s) {
    case TalksState::none: break;
    case TalksState::sent: case TalksState::sent_again: return kInProgress;
    case TalksState::offered: case TalksState::accepted: return kWaiting;
    case TalksState::refused: case TalksState::ended: return kFailed;
    case TalksState::offered_again: return kSameTerms;
    case TalksState::agreed: return kAgreed;
  }
  return 0;
}

std::string status(const ml::World& w, const Texts& t, const Talks& about, TalkKind kind, const view::PlayerCard& p) {   // 0x140B505A0
  if (about.state == TalksState::none) {
    if (kind == TalkKind::Renewal)
      switch (view::renewal_plan(w, p.player.player)) {
        case view::RenewalPlan::on_hold: return t.of(kOnHold);
        case view::RenewalPlan::none: return t.of(kNoRenewal);
        case view::RenewalPlan::open: break;
      }
    return p.player.loan ? t.of(kOnLoan) : kDash;
  }
  const std::string words = t.of(state_text(about.state));
  return kind == TalkKind::Renewal ? words : t.of(kOfKind, {words, about.club ? t.of(about.club->loan_until ? kLoan : kTransfer) : ""});
}

using Lines = std::vector<NegotiationOffer::Line>;

std::string bonus(const Texts& t, int64_t hundreds) { return hundreds > 0 ? t.sum(hundreds) : t.of(kOff); }
std::string resale(const Texts& t, const std::optional<int>& share) { return share ? t.of(kPerCent, {std::to_string(*share)}) : t.of(kOff); }
std::string traded(const Texts& t, const view::TalkView::Terms& club) { return club.exchange.empty() ? kDash : t.listed(club.exchange.front()); }

// The bonuses of a contract: a goalkeeper and a defender get one for a match without a goal against, the others for a goal.
void add_bonuses(Lines& out, const Texts& t, bool defends, const std::array<int64_t, 4>* bonuses) {
  const auto line = [&](uint32_t name, size_t which) { out.push_back({t.of(name), bonuses ? bonus(t, (*bonuses)[which]) : kDash}); };
  line(kAppearance, 0);
  line(defends ? kCleanSheet : kGoal, defends ? 3 : 2);
  line(kWin, 1);
}
void add_proposed_contract(Lines& out, const Texts& t, bool defends, const std::optional<view::TalkView::Terms>& own) {
  out.push_back({t.of(kReleaseFee), !own ? kDash : own->release_fee > 0 ? t.sum(own->release_fee) : t.of(kNone)});
  out.push_back({t.of(kContractEnds), own ? t.date(own->contract_until) : kDash});
  add_bonuses(out, t, defends, own ? &own->bonuses : nullptr);
}

NegotiationOffer offer(ui::Library& lib, const CareerSession& s, const Texts& t, NegotiationList list, TalkKind kind, const view::PlayerCard& p) {
  constexpr float kLargeEmblem = 72, kSmallEmblem = 40;
  const ml::World& w = s.career.world;
  const uint32_t player = p.player.player;
  // The page of a youth player is that of a purchase, with what other clubs offer for him (0x140B5A650).
  const bool defends = p.player.position <= view::Position::RB, contract = kind == TalkKind::Renewal, buying = !contract && list != NegotiationList::my_team;
  const Talks about = talks_about(w, kind, player);
  NegotiationOffer o;
  o.kind = buying ? NegotiationOffer::Kind::buying : contract ? NegotiationOffer::Kind::contract : NegotiationOffer::Kind::selling;
  o.status = status(w, t, about, kind, p);
  if (contract) {
    o.with = t.listed(player);
    o.picture = screens::player_picture(lib, p.player.id);
  } else {
    if (about.club) o.with = t.club(about.club->other), o.picture = screens::team_emblem(lib, view::team_id(about.club->other), buying ? kSmallEmblem : kLargeEmblem);
    const bool counts = about.club && !about.club->in_force;
    o.fee = {counts ? t.sum(about.club->fee) : kDash, counts ? t.change(about.club->before, about.club->fee) : ""};
    o.value = t.sum(p.player.value);
  }
  if (contract || buying) {
    const bool youth = list == NegotiationList::youth;
    const int64_t now = youth ? ml::setup_player_wage(w, s.tables.development, player, w.manager_club) : p.player.salary;
    o.salary_name = t.of(kProposed, {t.salary_word()});
    o.held_salary_name = t.of(youth ? kFirstTeam : kCurrent, {t.salary_word()});
    o.salary = {about.own ? t.salary(about.own->salary) : kDash, about.own ? t.salary_change(about.own->before, about.own->salary) : ""};
    o.held_salary = now > 0 ? t.salary(int32_t(now)) : kDash;
  }

  const auto& club = about.club;
  if (contract) add_proposed_contract(o.details, t, defends, about.own);
  else if (club && club->loan_until) {
    o.details = {{t.of(kContractEnds), t.date(club->loan_until)}, {t.of(kOptionToBuy), t.of(club->option_to_buy ? kOn : kOff)}, {t.of(kFeeToBuy), club->option_to_buy ? t.sum(*club->option_to_buy) : kDash}};
    if (buying) o.details.push_back({t.of(kPlayerBuyout, {t.salary_word()}), about.own ? t.salary(about.own->salary) : kDash});
  } else {
    if (buying) add_proposed_contract(o.details, t, defends && (club || about.own), about.own);   // without an offer the page keeps its goal bonus, for a goalkeeper too (0x140B55EF0)
    o.details.push_back({t.of(kResale), club ? resale(t, club->resale_share) : kDash});
    o.details.push_back({t.of(kTraded), club ? traded(t, *club) : kDash});
  }

  if (buying) {
    const auto fee = ml::offer_fee_cap(w, s.tables, player, p.player.team);
    o.held = {{t.of(kReleaseFee), fee && *fee > 0 ? t.sum(*fee) : kDash}, {t.of(kContractEnds), t.date(p.player.contract_until)}};
  } else {
    const auto held = view::held_terms(w, player);
    o.held = {{t.of(kReleaseFee), !held ? kDash : held->release_fee > 0 ? t.sum(held->release_fee) : t.of(kNone)}, {t.of(kContractEnds), t.date(held ? held->until : p.player.contract_until)}};
    if (contract) add_bonuses(o.held, t, defends, held ? &held->bonuses : nullptr);
    else {   // 0x140B56AB0
      const auto share = view::resale_share(w, player, w.manager_club);
      o.held.push_back({t.of(kResale), resale(t, share ? std::optional<int>(share->percent) : std::nullopt)});
    }
  }
  if (!contract) {
    const auto page = list == NegotiationList::my_team ? ml::CommentPage::my_team : list == NegotiationList::other_teams ? ml::CommentPage::other_teams : ml::CommentPage::youth;
    std::vector<std::string> issues;
    o.comment = written(s, ml::talks_comments(w, s.tables, page, player, s.career.rng, issues), ml::comment_limit(page));
  }
  return o;
}

screens::NegotiationPlayer info(ui::Library& lib, const CareerSession& s, const CareerScreens& c, const Texts& t, NegotiationList list, const view::PlayerCard& p) {
  const ml::World& w = s.career.world;
  screens::NegotiationPlayer out;
  out.facts = std::get<screens::PlayerFacts>(player_page(s, c, p, 0).page);
  out.role = std::get<screens::PlayerRole>(player_page(s, c, p, kRolePage).page).role;
  for (std::string* words : {&out.role, &out.facts.playing_style}) if (words->empty()) *words = kDash;
  // The original divides by the matches he played, but never writes the number before them; another club's player has the number alone.
  const bool own = list != NegotiationList::other_teams;
  const uint32_t club = own ? w.manager_club : p.player.team;
  const auto f = club != view::kNoTeam ? view::season_figures(w, s.tables, club, p.player.player) : view::SeasonFigures{};
  char grade[16];
  std::snprintf(grade, sizeof grade, "%.1f", f.grade);
  out.matches = own ? "0/" + std::to_string(f.matches) : std::to_string(f.matches);
  out.grade = f.grade > 0 ? grade : "0";
  out.goals = std::to_string(f.goals);
  out.assists = std::to_string(f.assists);
  const auto clubs = view::clubs_in_contact(w, p.player.player);
  for (size_t i = 0; i < out.in_contact.size(); ++i)
    out.in_contact[i] = i < clubs.size() ? screens::NegotiationPlayer::Club{t.club(clubs[i]), screens::team_emblem(lib, view::team_id(clubs[i]), 32)}
                                         : screens::NegotiationPlayer::Club{kDash, screens::team_emblem(lib, 0, 32)};
  const auto policy = view::transfer_policy(w, p.player.player);
  out.policy = {policy.on_transfer_list, policy.on_loan_list, policy.open_to_high_offers, policy.all_refused};
  return out;
}

screens::NegotiationAbilities abilities(const CareerSession& s, const CareerScreens& c, const view::PlayerCard& p) {
  using Row = screens::PlayerRows::Row;
  screens::NegotiationAbilities out;
  for (const size_t page : {1, 2}) {
    auto rows = std::get<screens::PlayerRows>(player_page(s, c, p, page).page).rows;
    for (Row& r : rows) {
      if (r.kind == Row::Kind::trained) r.kind = Row::Kind::ability;
      out.rows.push_back(std::move(r));
    }
  }
  // Here the unit stands with the name.
  for (const auto& [name, field] : {std::pair{kHeight, view::Field::Height}, {kWeight, view::Field::Weight}})
    for (Row& r : out.rows) if (r.name == s.names.text(name)) r.value = std::to_string(p.player.field(field));
  return out;
}

screens::NegotiationSkills skills(const CareerSession& s, const CareerScreens& c, const view::PlayerCard& p) {
  screens::NegotiationSkills out;
  const auto rows = std::get<screens::PlayerRows>(player_page(s, c, p, 3).page).rows;   // each list below its header
  for (size_t i = 0; i < out.skills.size(); ++i) out.skills[i] = rows.at(1 + i).name;
  for (size_t i = 0; i < out.styles.size(); ++i) out.styles[i] = rows.at(2 + out.skills.size() + i).name;
  out.positions = std::get<screens::PlayerPositions>(player_page(s, c, p, 8).page);
  return out;
}

}  // namespace

ui::Scene budgets(ui::Library& lib, const CareerSession& s, const CareerScreens& contents) {
  const auto f = view::finance_view(s.career.world);
  return ui::information_bar(lib, contents.date(view::day_of(s.career.world.date)), {{s.names.text(kTransferBudget), amount(s, f.transfer_budget)}, {s.names.text(kSalaryBudget), salary_amount(s, int32_t(f.salary_free))}});
}

screens::NegotiationRow negotiation_row(const CareerSession& s, NegotiationList list, const view::PlayerCard& p) {
  using Mark = screens::NegotiationRow::Mark;
  const ml::World& w = s.career.world;
  const auto alive = [&](TalkKind k) { return ml::negotiation_alive(w, size_t(k), p.player.player); };
  const bool out = list != NegotiationList::other_teams && alive(TalkKind::Sale), in = alive(list == NegotiationList::other_teams ? TalkKind::Purchase : TalkKind::Renewal);
  return {s.names.listed_player(w, p.player.player), int(p.player.position), std::to_string(p.player.rating), in && out ? Mark::both : in ? Mark::in : out ? Mark::out : Mark::none,
          std::ranges::find(w.deals.unseen, p.player.player) != w.deals.unseen.end()};
}

std::string written(const CareerSession& s, const std::vector<ml::Comment>& comments, size_t limit) {
  std::vector<ml::WrittenComment> all;
  for (const ml::Comment& c : comments) {
    std::string words;
    for (const ml::TextLine& l : c.text) words += (words.empty() ? "" : " ") + s.names.line(s.career.world, l, s.manager);
    all.push_back({c.kind, c.order, c.alone, std::move(words)});
  }
  std::string out;
  for (const std::string& c : ml::choose_comments(std::move(all), limit)) out += (out.empty() ? "" : "\n") + c;
  return out;
}

size_t negotiation_pages(NegotiationList list) { return list == NegotiationList::my_team ? 6 : 5; }

NegotiationPanel negotiation_panel(ui::Library& lib, const CareerSession& s, const CareerScreens& c, NegotiationList list, const view::PlayerCard& p, size_t page) {
  const Texts t(s, c);
  const bool mine = list == NegotiationList::my_team;
  if (page == 0) {
    return {t.of(kTeamTalks), offer(lib, s, t, list, list == NegotiationList::other_teams ? TalkKind::Purchase : TalkKind::Sale, p)};
  }
  if (mine && page == 1) return {t.of(kPlayerTalks), offer(lib, s, t, list, TalkKind::Renewal, p)};
  switch (page - (mine ? 1 : 0)) {
    case 1: return {t.of(kInfo), info(lib, s, c, t, list, p)};
    case 2: return {t.of(kInfo), abilities(s, c, p)};
    case 3: return {t.of(kInfo), skills(s, c, p)};
    default: return {t.of(kInfo), screens::NegotiationRole{std::get<screens::PlayerRole>(player_page(s, c, p, kRolePage).page), development(s, p, 2, t.of(kTrainingEffect))}};
  }
}

std::string with_proceed(const CareerSession& s, std::string question, int command) {
  const uint32_t left = s.career.world.deadline_hours, hours = ml::deadline_command_hours(left, command);
  if (hours && hours == left) question += "\n" + s.names.text(kLastTalks);
  else if (hours) question += "\n" + s.names.text(left == 1 ? kLastHour : kHoursToClose, {std::to_string(left)}) + "\n" + s.names.text(kTakesHours, {std::to_string(hours)});
  return question + "\n" + s.names.text(kProceed);
}

std::string action_question(const CareerSession& s, const CareerScreens& c, view::PlayerAction action, NegotiationList list, uint32_t player) {
  using A = view::PlayerAction;
  const Texts t(s, c);
  const ml::World& w = s.career.world;
  const std::string name = t.listed(player);
  std::string q;
  const auto add = [&](uint32_t text, const std::vector<std::string>& values = {}) { q += (q.empty() ? "" : "\n") + t.of(text, values); };
  if (action == A::exercise_option) {   // 0x140CC67B0
    add(kSignsByOption, {name});
    if (const ml::Contract* loan = ml::find_contract(w.deals.station, view::action_command(w, action, list, player).value_or(ml::UserCommand{}).contract_a); loan && loan->buyout) {
      add(kFeePaid, {t.sum(loan->buyout->value)});
      add(kWage, {t.salary(loan->buyout->wage)});
    }
    return with_proceed(s, q, ml::kCmdExerciseBuyOut);
  }
  if (action == A::release) {   // 0x140CC5FB0
    add(kReleased, {name});
    add(kSeverance, {t.sum(ml::severance(w, player))});
    return with_proceed(s, q, ml::kCmdRelease);
  }
  if (action == A::receive_fee) {   // 0x140CC6C70
    const auto lent = ml::view::lent_view(w);
    const auto he = std::find_if(lent.begin(), lent.end(), [&](const ml::view::LentView& l) { return l.player == player; });
    return t.of(kFeeReceived, {t.sum(he != lent.end() && he->option ? *he->option : 0)});
  }
  if (action == A::sign_youth) {   // 0x140CC5A10
    add(kConfirmSigning, {name});
    add(kWage, {t.salary(ml::setup_player_wage(w, s.tables.development, player, w.manager_club))});
    add(kNoFee);
    if (!w.deadline_hours) q += "\n" + t.of(kPlacesLeft) + " " + std::to_string(ml::kMostPurchases - w.deals.lists[0].size());
    return with_proceed(s, q, ml::kCmdSignYouth);
  }
  if (action == A::accept_renewal) {   // 0x140CC6200: a club's open bid that reaches the new release fee would take him away
    const Talks renewal = talks_about(w, TalkKind::Renewal, player), bid = talks_about(w, TalkKind::Sale, player);
    if (renewal.own && bid.club && !bid.club->loan_until && renewal.own->release_fee > 0 && renewal.own->release_fee <= bid.club->fee) return t.of(kFeeTooLow, {t.club(bid.club->other)});
    return with_proceed(s, t.of(kRenewContract), ml::kCmdAcceptRenewal);
  }
  const bool buying = list == NegotiationList::other_teams, youth = ml::in_youth_pool(w.players[player]);   // 0x140CC6E80
  const Talks about = talks_about(w, buying ? TalkKind::Purchase : TalkKind::Sale, player);
  if (!about.club) return with_proceed(s, name, buying ? ml::kCmdAcceptPurchase : ml::kCmdAcceptOffer);
  const auto& club = *about.club;
  if (club.loan_until) {
    add(buying ? kSignsOnLoan : youth ? kYouthOnLoan : kLeavesOnLoan, {name});
    add(buying ? kFeePaid : kFeeReceived, {t.sum(club.fee)});
    if (youth && !buying) add(kWage, {t.salary(ml::setup_player_wage(w, s.tables.development, player, w.manager_club))});
    add(buying ? kLoanClubPays : youth ? kWePayWage : kWeKeepPaying);
  } else {
    if (!club.exchange.empty()) add(kTrade, {name, t.listed(club.exchange.front())});
    else add(buying ? kConfirmSigning : kReleased, {name});
    if (buying) {
      if (about.own) add(kWage, {t.salary(about.own->salary)});
      if (club.fee > 0) add(kFeePaid, {t.sum(club.fee)});
      else add(kNoFee);
    }
  }
  // What a former club was promised of this money: of the fee for a player who leaves, of the value of one who goes in exchange. The original
  // looks the promise up under the record's owner of a lent player (0x140CC74D9, 0x140CC79FF), not under the club he plays for, so the line
  // stays away from an ordinary sale. Kept.
  if (!buying) {
    if (const auto share = view::resale_share(w, player, w.players[player].loan_owner); share && share->percent)
      add(kSellingOn, {name, t.club(share->club), t.sum(int64_t(float(share->percent) / 100.0f * float(club.fee)))});
  } else if (!club.loan_until && !club.exchange.empty()) {
    const uint32_t traded = club.exchange.front();
    if (const auto share = view::resale_share(w, traded, w.players[traded].loan_owner))
      add(kSellingOn, {t.listed(traded), t.club(share->club), t.sum(std::lround(float(ml::record_value(w, s.tables.development.rating, traded)) * (float(share->percent) / 100.0f)))});
  }
  return with_proceed(s, q, buying ? ml::kCmdAcceptPurchase : ml::kCmdAcceptOffer);
}

screens::StaffReport deal_report(const CareerSession& s, const CareerScreens& c, view::PlayerAction action, NegotiationList list, uint32_t player) {   // 0x140B92910, 0x140CC19D0
  using A = view::PlayerAction;
  const Texts t(s, c);
  const bool buying = list == NegotiationList::other_teams;
  uint32_t text = action == A::accept_renewal ? kExtended : action == A::release || (action == A::accept && !buying) ? kLetGo : kOnTheBooks;
  std::vector<std::string> names{t.listed(player)};
  if (action == A::accept)
    if (const Talks about = talks_about(s.career.world, buying ? TalkKind::Purchase : TalkKind::Sale, player); about.club && !about.club->exchange.empty())
      text = kExchanged, names.push_back(t.listed(about.club->exchange.front()));
  return {t.of(kInformation), t.of(text, names) + "\n" + t.of(kCheckBudget), {}, {}, view::team_id(s.career.world.manager_club)};
}

void close_report(CareerSession& s, const CareerScreens& c, screens::StaffReport& report) {
  const Texts t(s, c);
  const ml::BudgetChange by = ml::take_budget_change(s.career.world);
  const auto line = [&](uint32_t title, std::string now, std::string change) { return screens::StaffReport::Budget{t.of(title), std::move(now), change.empty() ? "" : "(" + change + ")"}; };
  report.transfer = line(kTransferBudget, t.sum(s.career.world.finance.transfer), by.transfer ? signed_amount(s, by.transfer) : "");
  report.salary = line(kSalaryBudget, t.salary(int32_t(ml::wage_headroom(s.career.world))), by.salary ? signed_salary(s, int32_t(by.salary)) : "");
}

}  // namespace pes::platform
