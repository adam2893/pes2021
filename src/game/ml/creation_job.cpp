#include "ml/creation_job.h"

#include "competition/club_ranking.h"
#include "ml/finance.h"

namespace pes::ml {

CreationJob run_creation_job(const CoachPool& pool, uint32_t user_coach, int rank_pos, uint32_t fans, pes::competition::Xorshift128& rng) {
  CreationJob out;
  // 1. Finance_InitClub: season_a varied by one Below(21) (the draw is made before the figure is computed), season_b unvaried.
  const int draw = int(rng.below(21));
  out.season_a = season_vary(season_a(rank_pos), draw);
  out.season_b = season_b(fans, rank_pos);

  // 2. FUN_140FA9350.
  std::vector<CoachFile> list;
  for (const CoachFile& c : pool.records)
    if (c.id != user_coach && !pool.legends.count(c.id)) list.push_back(c);
  const size_t need = 3 + (user_coach == 0 ? 1 : 0);
  if (list.size() < need) return out;
  pes::competition::msvc_sort(list, [](const CoachFile& x, const CoachFile& y) { return x.age > y.age; });  // FUN_140FA91A0: oldest first
  if (user_coach != 0) { out.picks.a[0] = user_coach; out.picks.b[0] = user_coach; }
  size_t left = need;  // the count the second table's picks need (one less after each of them)
  auto take = [&](uint32_t& slot) { slot = list.front().id; list.erase(list.begin()); };
  take(out.picks.a[2]);
  if (left <= list.size()) { take(out.picks.b[2]); --left; }
  take(out.picks.a[5]);
  if (left <= list.size()) { take(out.picks.b[5]); --left; }
  // FUN_140FA8EA0: std::shuffle over the records with the generator as a 32-bit engine: Random_ShuffleMsvc's rule on the same order.
  std::vector<uint32_t> ids;
  for (const CoachFile& c : list) ids.push_back(c.id);
  out.shuffled = ids.size();
  pes::competition::shuffle_msvc(ids, rng);
  if (!ids.empty()) {
    out.picks.a[6] = ids.front();
    ids.erase(ids.begin());
    if (left <= ids.size() && !ids.empty()) out.picks.b[6] = ids.front();
  }
  return out;
}

void reset_club_finance(World::Finance& f, const CreationJob& job, uint32_t today) {
  f.loaded = true;
  f.transfer = f.wage = f.transfer_snapshot = f.headroom = 0;
  f.items = {};
  f.expense = 0;
  f.entries.assign(300, World::Finance::Entry{});  // reg 0xFFFF (free), the sums and the processed byte 0
  f.season_a = job.season_a;
  f.season_b = job.season_b;
  f.season_date = today;
  f.dest = {1, 1, 1, 1, 0, 0};
  f.expense_dest = 1;
  f.attendance = 0;
  f.step_add = 0;
  f.month_settled = false;
  f.month_income = f.month_wages = 0;
  // Finance_ClearClubBlock also clears the A7 path E fields (session 106, decompile, probable): last fee (+0x16ECBF8) and wage
  // commitment (+0x16ECC0C) 0, the 100 ledger entries free (ref invalid, the rest 0, +0x30 date invalid), the 34 pending signings free.
  f.last_fee = 0;
  f.wage_commit = 0;
  f.ledger.clear();
  f.clear_severances();
  f.last_severance = 0;
  f.fan_income = int32_t(f.fans);
  f.merchandise.clear();
  f.notice = {};
  f.settled = {};
  f.first_month_told = false;
  for (auto& p : f.pending) p = World::Finance::Pending{};
}

void reset_owner_objectives(OwnerObjectives& obj) {
  for (size_t id = 0; id < 89; ++id) {
    auto& r = obj[id];
    const uint32_t keep = r.id_bits & ~0x1FCu;  // shortcut: the definition's bit fields (code-built table, unread) are kept as they were
    r = OwnerObjective{};
    r.id_bits = keep | uint32_t(id) << 2;
    r.flag = id == 0 ? 0 : id <= 40 ? 1 : id <= 54 ? 2 : 0;
  }
}

}  // namespace pes::ml
