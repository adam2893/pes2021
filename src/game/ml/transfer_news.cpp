#include "ml/transfer_news.h"

#include <algorithm>

#include "competition/club_ranking.h"

namespace pes::ml {

void note_transfer(World& w, const World::TransferNews& move) {
  if (w.dev[move.player].f[0x30] < kNewsReputation) return;
  w.transfer_news.push_back(move);
  if (w.transfer_news.size() > kMostTransferNews) w.transfer_news.erase(w.transfer_news.begin(), w.transfer_news.end() - long(kMostTransferNews));
}

NewsKind kind_of(const World::TransferNews& n) {   // 0x140B196C0
  if (n.loan) return NewsKind::loan;
  if (n.state_before == 2 || n.state_before == 3 || (n.from == 0xFFFFFFFFu && n.fee == 0)) return NewsKind::contract;
  return NewsKind::transfer;
}

std::vector<World::TransferNews> transfer_news(const World& w, NewsOrder order) {
  std::vector<World::TransferNews> out = w.transfer_news;
  if (order == NewsOrder::newest_first) std::reverse(out.begin(), out.end());
  else competition::msvc_sort(out, [](const auto& a, const auto& b) { return a.fee > b.fee; });
  return out;
}

}  // namespace pes::ml
