#include "ml/offer_sheet.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "ml/calendar.h"
#include "ml/career_values.h"
#include "ml/date.h"
#include "ml/finance.h"
#include "ml/user_renewal.h"
#include "ml/user_tracker.h"

namespace pes::ml {
namespace {

using Item = OfferItem;
using Mode = OfferSheet::Mode;

// The game's table 0x1426B3000: the factor of the opening value at the bar's start, a step, and the last step. The share of the next sale is what the factor is above 1.
struct Scale { float base, step; int last; };
Scale scale_of(Item item) {
  switch (item) {
    case Item::resale: case Item::sale_fee: return {1.0f, 0.05f, 11};
    case Item::release_fee: return {0.4f, 0.1f, 12};
    case Item::years: return {1.0f, 1.0f, 4};
    case Item::exchange: case Item::loan_length: case Item::buyout: return {0.0f, 1.0f, 1};
    default: return {0.5f, 0.1f, 11};
  }
}
// The step on which a value stands as it was (0x140B9EDE0).
int one(Item item) {
  const Scale s = scale_of(item);
  return int((1.0f - s.base) / s.step + 0.5f);
}
float factor(Item item, int at) { return float(at - one(item)) * scale_of(item).step + 1.0f; }   // 0x140B9EEA0

// An option's bar begins with "none".
bool option(Item item) { return item == Item::release_fee || item == Item::appearance || item == Item::goal || item == Item::win || item == Item::clean_sheet; }
size_t bonus_kind(Item item) { return item == Item::appearance ? 0 : item == Item::win ? 1 : item == Item::goal ? 2 : 3; }
constexpr int kMenuBonus = 10;   // renewal_option_value's `extra` on the user's path

int32_t scaled(int32_t value, const OfferRow& r) {
  if (option(r.item) && r.at == 0) return 0;
  return int32_t(float(value) * factor(r.item, r.at));
}

void add(OfferSheet& s, Item item, OfferRow::Kind kind, int at) { s.rows.push_back({item, kind, at, at, scale_of(item).last}); }

// The rows in the original's order (0x140BA2970).
bool fill(OfferSheet& s, const World& w, const MlTables& t, std::string& why) {
  using K = OfferRow::Kind;
  if (const std::optional<Contract>& c = s.draft.club) {
    const std::optional<int32_t> cap = s.loan() ? 0 : offer_fee_cap(w, t, c->player, uint32_t(c->subject));
    if (!cap) { why = "the release fee is not known (tracker entries unknown)"; return false; }
    s.cap = *cap;
    const Item fee = s.mode == Mode::buy ? Item::fee : Item::sale_fee;
    add(s, fee, K::bar, one(fee));
    if (s.loan()) {
      const std::optional<uint32_t> window = next_contract_window_end(w, date_from_day_number(day_number(w.date) - 1));
      const std::optional<uint32_t> half = window ? loan_end_date(w, 1, *window) : std::nullopt, year = window ? loan_end_date(w, 2, *window) : std::nullopt;
      if (!half || !year) { why = "the ends of loans are not known (events 24 and 25)"; return false; }
      const bool is_half = c->loan_date == *half;
      s.loan_end_changed = is_half ? *year : *half;
      if (s.later && (!is_half || !date_before(contract_date(w.players[c->player]), *year))) add(s, Item::loan_length, K::box, 0);
      if (s.mode == Mode::buy) {
        add(s, Item::buyout, K::box, s.draft.buyout_on);
        add(s, Item::buyout_fee, K::bar, one(Item::buyout_fee));
        add(s, Item::buyout_wage, K::bar, one(Item::buyout_wage));
        s.rows.back().enabled = s.rows[s.rows.size() - 2].enabled = s.draft.buyout_on;
      }
    } else if (uint32_t(c->subject) != pes::competition::kInvalidTeamHandle || (w.players[c->player].w13c & 0xF) != 1) {   // 0x140BA2090: not for a player without a club
      const int percent = c->resell ? c->resell->byte_c : 0;
      s.exchange = s.opening_exchange = c->members.empty() ? kNoExchange : uint32_t(c->members.back());
      if (c->resell) add(s, Item::resale, K::bar, percent / int(scale_of(Item::resale).step * 100.0f));
      add(s, Item::exchange, K::box, s.exchange != kNoExchange);
    }
  }
  if (const std::optional<Contract>& c = s.draft.player) {
    const bool defends = w.dev[s.player].f[0] < 4;   // a goalkeeper or a defender
    const int years = days_between(w.date, c->end) / 365;
    add(s, Item::wage, K::bar, one(Item::wage));
    add(s, Item::years, K::choice, years >= 1 && years <= 5 ? years - 1 : 0);
    add(s, Item::release_fee, K::bar, c->offer_value > 0 ? one(Item::release_fee) : 0);
    for (const Item item : {Item::appearance, Item::goal, Item::win, Item::clean_sheet})
      if (item != (defends ? Item::goal : Item::clean_sheet)) add(s, item, K::bar, s.later && c->options[bonus_kind(item)] > 0 ? one(item) : 0);
  }
  if (s.rows.empty()) { why = "the draft holds no contract"; return false; }
  return true;
}

}  // namespace

const OfferRow* OfferSheet::row(OfferItem item) const {
  const auto at = std::find_if(rows.begin(), rows.end(), [&](const OfferRow& r) { return r.item == item; });
  return at == rows.end() ? nullptr : &*at;
}
OfferRow* OfferSheet::row(OfferItem item) { return const_cast<OfferRow*>(std::as_const(*this).row(item)); }

bool OfferSheet::changed() const {
  return exchange != opening_exchange || std::any_of(rows.begin(), rows.end(), [](const OfferRow& r) { return r.at != r.opening; });
}

std::optional<OfferSheet> open_offer(const World& w, const MlTables& t, const UserCommand& cmd, std::string& why) {
  OfferSheet s;
  s.player = cmd.player;
  if (cmd.id == kCmdRenewalOffer) {
    s.mode = Mode::renew;
    s.draft.player = renewal_draft(w, t, cmd.player);
    if (!s.draft.player) { why = "the renewal's draft is not computable"; return std::nullopt; }
  } else {
    std::vector<std::string> issues;
    const scout::DayCalendar cal(w, false, issues);
    const char* reason = "";
    std::optional<OfferDraft> d = offer_draft(w, t, cal, {cmd, cmd.id, cmd.player, cmd.player_id, cmd.buyer, cmd.seller}, issues, reason);
    if (!d) { why = reason; return std::nullopt; }
    s.draft = std::move(*d);
  }
  return fill(s, w, t, why) ? std::optional(std::move(s)) : std::nullopt;
}

std::optional<OfferSheet> open_reoffer(const World& w, const MlTables& t, size_t list, size_t slot, std::string& why) {
  OfferSheet s;
  s.mode = list == 0 ? Mode::buy : list == 1 ? Mode::sell : Mode::renew;
  s.later = true;
  std::vector<std::string> issues;
  const scout::DayCalendar cal(w, false, issues);
  const char* reason = "";
  std::optional<OfferDraft> d = reoffer_draft(w, t, cal, list, slot, issues, reason);
  if (!d) { why = reason; return std::nullopt; }
  s.draft = std::move(*d);
  if (s.mode == Mode::sell) s.draft.player.reset();
  if (!s.draft.club && !s.draft.player) { why = "the slot holds no contract"; return std::nullopt; }
  s.player = s.draft.club ? s.draft.club->player : uint32_t(s.draft.player->subject);
  return fill(s, w, t, why) ? std::optional(std::move(s)) : std::nullopt;
}

bool set_row(OfferSheet& s, OfferItem item, int at) {
  OfferRow* r = s.row(item);
  if (!r || !r->enabled || at < 0 || at > r->last || at == r->at) return false;
  r->at = at;
  if (item == Item::buyout)
    for (const Item part : {Item::buyout_fee, Item::buyout_wage}) s.row(part)->enabled = at != 0;
  return true;
}
void set_exchange(OfferSheet& s, uint32_t player) {
  s.exchange = player;
  if (OfferRow* r = s.row(Item::exchange)) r->at = player != kNoExchange;
}
void undo_row(OfferSheet& s, OfferItem item) {
  if (item == Item::exchange) set_exchange(s, s.opening_exchange);
  else if (const OfferRow* r = s.row(item)) set_row(s, item, r->opening);
}

OfferTerms offer_terms(const World& w, const MlTables& t, const OfferSheet& s) {
  OfferTerms o;
  if (const std::optional<Contract>& c = s.draft.club) {
    const OfferRow* fee = s.row(s.mode == Mode::buy ? Item::fee : Item::sale_fee);
    // The last step of a bar is the release fee itself, where the club asks one of a buyer (0x140BA2970).
    const Player& p = w.players[s.player];
    const bool to_cap = s.mode == Mode::buy && !s.loan() && s.cap > 0 && has_offer_value_flag(p) && fee->at == fee->last && c->fee_first > 0;
    const float f = to_cap ? float(s.cap) / float(c->fee_first) : factor(fee->item, fee->at);
    o.fee = int32_t(std::ceil(float(c->fee_first) * f));
    if (s.cap > 0) o.fee = std::min(*o.fee, s.cap);
    if (const OfferRow* r = s.row(Item::resale)) o.resale = std::max(0, int(std::floor((factor(Item::resale, r->at) - 1.0f) * 100.0f + 0.5f)));
    if (s.row(Item::exchange)) o.exchange = s.exchange;
    if (const OfferRow* r = s.row(Item::loan_length); r && r->at) o.loan_end = s.loan_end_changed;
    if (const OfferRow* r = s.row(Item::buyout)) {
      o.buyout = r->at != 0;
      o.buyout_value = scaled(c->buyout->value, *s.row(Item::buyout_fee));
      o.buyout_wage = scaled(c->buyout->wage, *s.row(Item::buyout_wage));
    }
  }
  if (const std::optional<Contract>& c = s.draft.player) {
    o.wage = scaled(c->wage, *s.row(Item::wage));
    o.end = event5_contract_end(w, w.date, s.row(Item::years)->at + 1);
    const OfferRow& release = *s.row(Item::release_fee);
    o.offer_value = release.at == 0 ? 0 : scaled(c->offer_value != 0 ? c->offer_value : offer_value(w, t, s.player, c->buyer), release);
    o.options.emplace();
    for (const Item item : {Item::appearance, Item::goal, Item::win, Item::clean_sheet})
      if (const OfferRow* r = s.row(item); r && r->at > 0) {
        const size_t k = bonus_kind(item);
        const int32_t value = c->options[k] != 0 ? c->options[k] : renewal_option_value(int(k), kMenuBonus, w.players[s.player].wage);
        (*o.options)[k] = std::max(scaled(value, *r), r->at);
      }
  }
  return o;
}

int32_t offer_cash(const World& w, const MlTables& t, const OfferSheet& s) {
  const int32_t fee = offer_terms(w, t, s).fee.value_or(0);
  return s.exchange == kNoExchange ? fee : std::max(0, fee - record_value(w, t.development.rating, s.exchange));
}

bool offer_over_budget(const World& w, const MlTables& t, const OfferSheet& s) {
  if (s.mode == Mode::buy && w.finance.transfer < offer_cash(w, t, s)) return true;
  int64_t wage = offer_terms(w, t, s).wage.value_or(0);
  if (s.exchange != kNoExchange) wage -= w.players[s.exchange].wage;
  return wage_headroom(w) < wage;
}

}  // namespace pes::ml
