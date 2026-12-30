// The offer the user is writing: the rows of the original's offer screen, how far each goes, and the terms they stand for. Nothing here changes the career;
// the terms go into UserCommand or ReOffer.
// Evidence: FINDINGS 2026-12-30 (the offer conditions): the row table 0x1426B3000 and the class 0x140B9DA20 to 0x140BA57C0. fidelity: static, two captures.
#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "ml/user_commands.h"
#include "ml/user_offer.h"

namespace pes::ml {

enum class OfferItem : uint8_t {
  fee, resale, exchange, loan_length, buyout, buyout_fee, buyout_wage,           // with the other club
  wage, years, release_fee, appearance, goal, win, clean_sheet,                  // with the player
  sale_fee                                                                       // of a player of the user club
};

struct OfferRow {
  enum class Kind : uint8_t { choice, bar, box };
  OfferItem item = OfferItem::fee;
  Kind kind = Kind::bar;
  int at = 0, opening = 0, last = 0;   // 0 to `last`; of a bar with an option 0 = none
  bool enabled = true;                 // the price and the salary of an option to buy, with the option
};

struct OfferSheet {
  enum class Mode : uint8_t { buy, sell, renew };
  Mode mode = Mode::buy;
  bool later = false;                  // another round of open talks
  OfferDraft draft;
  uint32_t player = 0;
  std::vector<OfferRow> rows;          // the club's part, then the player's
  uint32_t exchange = kNoExchange;     // the player given in exchange; its row is on with him
  uint32_t opening_exchange = kNoExchange;
  int32_t cap = 0;                     // the release fee a buyer pays at most; 0 = none
  uint32_t loan_end_changed = kDateInvalid;   // where a loan ends with its length changed

  bool loan() const { return draft.club && !is_invalid_date(draft.club->loan_date); }
  const OfferRow* row(OfferItem item) const;
  OfferRow* row(OfferItem item);
  bool changed() const;                // against the opening: a later round needs one
};

// The sheet of a new offer (kCmdOffer* or kCmdRenewalOffer; its player, buyer and seller), or of the next round of a slot (ReOffer's list and slot).
// nullopt + `why`: the World does not hold what the draft needs.
std::optional<OfferSheet> open_offer(const World& w, const MlTables& t, const UserCommand& cmd, std::string& why);
std::optional<OfferSheet> open_reoffer(const World& w, const MlTables& t, size_t list, size_t slot, std::string& why);

// Moves a row (a box: 0 or 1). False: it stands there already, or is not to be moved.
bool set_row(OfferSheet& s, OfferItem item, int at);
void set_exchange(OfferSheet& s, uint32_t player);   // or kNoExchange
void undo_row(OfferSheet& s, OfferItem item);        // as it was at the opening

// What the rows stand for: every term of the draft's contracts, as the screen's commit writes them.
OfferTerms offer_terms(const World& w, const MlTables& t, const OfferSheet& s);
// The cash the other club gets: the fee, at most the release fee, less the exchange player's value (what the screen shows).
int32_t offer_cash(const World& w, const MlTables& t, const OfferSheet& s);
// Whether the budgets would not bear it (0x140BA1490): the screen says so with its question.
bool offer_over_budget(const World& w, const MlTables& t, const OfferSheet& s);

}  // namespace pes::ml
