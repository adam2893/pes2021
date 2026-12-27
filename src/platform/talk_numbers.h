// The numbers under which the career program shows talks (b1, s1, r1). Talks keep theirs from the look that first shows them until they end, and it goes to no
// others while any of the same kind are open: a list position would name other talks once a neighbour ends, and "accept" cannot be taken back.
// A loaded career is numbered afresh.
#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <tuple>
#include <vector>

#include "ml/career_view.h"

namespace pes::platform {

class TalkNumbers {
 public:
  // `all`: every open talk, each kind in the order of its list.
  void update(const std::vector<pes::ml::view::TalkView>& all) {
    std::map<Key, int> kept;
    std::array<bool, 3> open{};
    const std::vector<Key> keys = keys_of(all);
    for (const Key& k : keys) {
      open[size_t(std::get<0>(k))] = true;
      if (const auto it = numbers_.find(k); it != numbers_.end()) kept.insert(*it);
    }
    for (size_t kind = 0; kind < open.size(); ++kind) if (!open[kind]) last_[kind] = 0;
    for (const Key& k : keys) if (!kept.count(k)) kept[k] = ++last_[size_t(std::get<0>(k))];
    numbers_ = std::move(kept);
    in_order_.clear();
    for (const Key& k : keys) in_order_.push_back(numbers_.at(k));
  }
  // The number of the i-th of the talks last given to update.
  int of(size_t i) const { return in_order_.at(i); }

 private:
  // Kind, player, for an offer to the manager the club that made it, and which of several such talks (only in careers saved before one player had
  // one set of talks). Not the seller of a purchase: his part leaves the talks before they end.
  using Key = std::tuple<pes::ml::view::TalkKind, uint32_t, uint32_t, int>;
  static std::vector<Key> keys_of(const std::vector<pes::ml::view::TalkView>& all) {
    std::vector<Key> out;
    std::map<Key, int> same;
    for (const auto& t : all) {
      uint32_t club = pes::ml::view::kNoTeam;
      if (t.kind == pes::ml::view::TalkKind::Sale) for (const auto& x : t.terms) if (!x.personal) club = x.other;
      Key k{t.kind, t.player.value_or(0xFFFFFFFFu), club, 0};
      std::get<3>(k) = same[k]++;
      out.push_back(k);
    }
    return out;
  }
  std::map<Key, int> numbers_;
  std::vector<int> in_order_;
  std::array<int, 3> last_{};
};

}  // namespace pes::platform
