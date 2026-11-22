#include "ml/season_creation.h"

#include <algorithm>

namespace pes::ml {

std::vector<int> creation_build_regs(const World& w, const MlTables& t, const std::vector<int>& keys) {
  std::vector<int> regs;
  for (const auto& [r, key] : t.include_table)
    if (std::find(keys.begin(), keys.end(), key) != keys.end() && w.reg_words.count(r) && std::find(regs.begin(), regs.end(), r) == regs.end())
      regs.push_back(r);
  return regs;
}

}  // namespace pes::ml
