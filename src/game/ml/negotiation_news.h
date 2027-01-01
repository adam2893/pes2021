// The coach's mail 27, "Negotiations with ...": what became of a player's talks, in up to three sentences (UI-9). The original's SdReportComponent
// (constructor 0x140F22450) keeps the tracker slots a negotiation was put into (UserClubTracker_AddNegotiation 0x140F093E0 with 0x140F06470), and at the end of
// the day's components (0x140F24350) runs its 19 rules over each of them once (0x140F22600). fidelity: static, probable (decompile, the numbers compared in the
// rules from the assembly); mailbox_test compares the sentences with captured mails.
#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "competition/league_order.h"
#include "ml/messages.h"
#include "ml/ml_day.h"
#include "ml/user_tracker.h"

namespace pes::ml {

struct MlTables;

// The talks in one of the tracker's slots, as the rules of the mail and of the comments (ml/director_comments.h) see them.
struct Talks {
  size_t list = 0;
  const TrackerSlot& slot;
  const Contract *club = nullptr, *club_before = nullptr, *own = nullptr, *own_before = nullptr;  // the club's and the player's contract of the last two rounds
  uint32_t player = 0xFFFFFFFFu, buyer = 0xFFFFFFFFu, seller = 0xFFFFFFFFu;
  TalksState state = TalksState::none;
  bool loan() const { return club && !is_invalid_date(club->loan_date); }
};

std::optional<Talks> talks_of(const World& w, size_t list, const TrackerSlot& slot);   // 0x140F23080

// The day's news go to World::talks_news, which the mails of the next stop tell. Only where a person plays (MlOptions::person_plays).
// `rng`: a copy. The chance of a bid for a player with a pending event may take a draw in the original (ComAgent_AcceptChance, when it reads the slot); the port
// makes it from the copy, so that the careers stay as they are until the next migration of the references (docs/s1b-obligations.md, S1b-M8).
void negotiation_news_day(World& w, const MlTables& t, uint32_t today, pes::competition::Xorshift128 rng, std::vector<std::string>& issues);

}  // namespace pes::ml
