// What the original's menu of a player in the negotiations holds, and who stands in its three lists. Read from the Windows binary (FINDINGS 2026-12-30, the
// menu of a player in the negotiations): the lists 0x140EEA000, the menu 0x140B538E0. Nothing here changes the career.
#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "ml/ml_tables.h"
#include "ml/user_commands.h"

namespace pes::ml::view {

enum class NegotiationList : uint8_t { my_team, other_teams, youth };

// The players of a list, each once, in the order it begins with. My Team: by the places of the squad, without those on loan with the club, then its own
// that are lent out. Other Teams: who is talked about, without moves that are done, and the borrowed players, by their numbers. Youth: by their numbers.
std::vector<uint32_t> negotiation_players(const World& w, NegotiationList list);

enum class PlayerAction : uint8_t {
  renew, accept_renewal, renegotiate_renewal, end_renewal, refuse_renewal, keep_renewal_offer,
  start_talks, accept, renegotiate, end_talks, keep_offer, exercise_option, receive_fee, sign_youth,
  list, unlist, loan_list, unloan_list, transfer_policy, release, team_role,
  borrow_year, borrow_half, nickname, compare, end_comparison
};

struct PlayerActions { std::vector<PlayerAction> renewal, transfer, management; };   // the groups of the menu, in its order; an empty one is left out

// The lists of players that only show them: the club's squad, who a scout or the search has found, and the manager's "Listed Players".
enum class PlayerListKind : uint8_t { squad, found, listed, nation };   // nation: the squad of his national team, where he can only compare
// The menu of a player there, which has no groups (0x140EA0FD0 with the entries that 0x140C73EA0 takes out again).
std::vector<PlayerAction> list_actions(const World& w, PlayerListKind kind, uint32_t player);
// "Listed Players", by their numbers (0x141520CB0, kind 5).
std::vector<uint32_t> listed_players(const World& w);

// Nothing: the career does not know enough to tell (a World taken from a memory dump, or one without a calendar).
std::optional<PlayerActions> player_actions(const World& w, const MlTables& t, NegotiationList list, uint32_t player);

// The slot of the talks about a player in the tracker's list (0 purchases, 1 sales, 2 renewals).
std::optional<size_t> talks_slot(const World& w, size_t list, uint32_t player);

// The command behind accept, accept_renewal, exercise_option, sign_youth and release, and the offer that renew, start_talks and the two loans begin with, without its terms.
// Nothing for the others and when there is nothing to accept.
std::optional<UserCommand> action_command(const World& w, PlayerAction action, NegotiationList list, uint32_t player);

}  // namespace pes::ml::view
