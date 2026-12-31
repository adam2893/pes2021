// What the user may set in an offer: the values the original's offer screen writes into the draft (0x140B9DA20). An unset value keeps the draft's own.
// A transfer has the club's part and the player's; a loan the fee, its end and the option to buy; a renewal the player's part alone.
#pragma once
#include <array>
#include <cstdint>
#include <optional>

namespace pes::ml {

constexpr uint32_t kNoExchange = 0xFFFFFFFFu;

struct OfferTerms {
  // With the other club. The fee is the gross one: a transfer takes at most the release fee, less the exchange player's value and not below 0.
  std::optional<int32_t> fee;
  std::optional<int> resale;                      // his old club's share of the next sale, per cent; 0 = none
  std::optional<uint32_t> exchange;               // the record index of a player of the user club, who goes to the seller; kNoExchange: nobody
  std::optional<uint32_t> loan_end;               // a later round of a loan
  std::optional<bool> buyout;                     // the option to buy a loaned player, its price and his salary then
  std::optional<int32_t> buyout_value;
  std::optional<int32_t> buyout_wage;
  // With the player.
  std::optional<int32_t> wage;
  std::optional<uint32_t> end;
  std::optional<int32_t> offer_value;             // the release fee; 0 = none
  std::optional<std::array<int32_t, 4>> options;  // the bonus values by option kind (0 appearance, 1 win, 2 goal, 3 clean sheet); 0 = none

  bool of_player() const { return wage || end || offer_value || options; }
  bool of_buyout() const { return buyout.value_or(false) || buyout_value || buyout_wage; }
};

}  // namespace pes::ml
