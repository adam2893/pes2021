// "Transfer Market News": the last hundred moves of players who are known well enough (0x140F12FF0 writes them, 0x140B19E90 shows them).
// Shown only: no rule of a career reads the list. FINDINGS 2026-12-31 (the pages of "Database").
#pragma once
#include <cstdint>
#include <vector>

#include "ml/ml_day.h"

namespace pes::ml {

inline constexpr size_t kMostTransferNews = 100;
inline constexpr int kNewsReputation = 3;   // of a player: nothing is written of those below

// Appends one move and drops the oldest beyond the hundred.
void note_transfer(World& w, const World::TransferNews& move);

enum class NewsOrder { newest_first, dearest_first };
enum class NewsKind { transfer, loan, contract };   // contract: he had no club, or his contract was about to end
NewsKind kind_of(const World::TransferNews& n);
// The list as the page shows it. Moves for the same fee stand as the original's sort leaves them.
std::vector<World::TransferNews> transfer_news(const World& w, NewsOrder order);

}  // namespace pes::ml
