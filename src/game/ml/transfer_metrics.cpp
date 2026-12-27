#include "ml/transfer_metrics.h"

#include <algorithm>
#include <cstdio>
#include <map>
#include <set>

#include "scout/club_plan.h"
#include "team/rating.h"
#include "transfer/squad_need.h"

namespace pes::ml::transfer_metrics {
namespace {

constexpr const char* kKinds[] = {"perm", "new_loan", "loan_return", "free_signing", "release"};

int rating_of(const World& w, uint32_t idx, const DevelopmentTables& t) {
  std::array<int32_t, pes::team::kGetters> g;
  std::copy_n(w.dev[idx].f.begin(), g.size(), g.begin());
  return pes::team::player_rating(g, t.rating);
}

// Club index per record (first club that holds him) and each club's team rating.
struct View {
  std::vector<int32_t> club_of;
  std::vector<int> team_rating;  // per team index, 0 when not a club
};
View view(const World& w, const DevelopmentTables& t) {
  View v;
  v.club_of.assign(w.players.size(), -1);
  v.team_rating.assign(w.teams.size(), 0);
  for (size_t k = 0; k < w.teams.size(); ++k) {
    const Team& tm = w.teams[k];
    if (!is_club_team(tm)) continue;
    std::vector<uint8_t> r;
    for (uint32_t idx : tm.roster) {
      if (idx >= w.players.size() || idx >= w.dev.size()) continue;
      if (v.club_of[idx] < 0) v.club_of[idx] = int32_t(k);
      r.push_back(uint8_t(rating_of(w, idx, t)));
    }
    v.team_rating[k] = pes::team::team_rating(r);
  }
  return v;
}

double pct(std::vector<int> v, double q) {
  if (v.empty()) return 0;
  std::sort(v.begin(), v.end());
  return v[size_t(q * double(v.size() - 1))];
}

const char* age_band(int age) { return age < 21 ? "age_u21" : age < 25 ? "age_21_24" : age < 30 ? "age_25_29" : "age_30p"; }

}  // namespace

double get(const Rows& rows, const std::string& key, double missing) {
  for (const auto& [k, v] : rows) if (k == key) return v;
  return missing;
}

Rows moves(const World& a, const World& b, const DevelopmentTables& t) {
  Rows out;
  const View va = view(a, t), vb = view(b, t);
  struct Acc { size_t n = 0, month1 = 0, owner_synced = 0, owner_changed = 0, loaned_to_owner = 0, was_on_loan = 0; std::map<std::string, size_t> age; std::map<int, size_t> tier; std::vector<int> rating_vs_buyer, buyer_vs_seller; std::set<int32_t> buyers, sellers; };
  std::map<std::string, Acc> acc;
  size_t reset = 0, regen_placed = 0, regen_synced = 0, regen_same_pos = 0, regen_month1 = 0;
  const size_t n = std::min(a.players.size(), b.players.size());
  for (size_t i = 0; i < n; ++i) {
    if (!a.dev[i].present || !b.dev[i].present) continue;
    if (b.players[i].age < a.players[i].age) {  // a retiree's record, reset to a young player: kept at a club or free (the switch-day placement)
      ++reset;
      regen_month1 += vb.club_of[i] >= 0 && b.players[i].contract_month == 1;
      regen_same_pos += a.dev[i].f[0] == b.dev[i].f[0];  // the reset keeps the record's registered position (probe 42, 45)
      regen_placed += vb.club_of[i] >= 0;
      regen_synced += vb.club_of[i] >= 0 && b.players[i].club164 == b.teams[size_t(vb.club_of[i])].handle;
      continue;
    }
    const int32_t x = va.club_of[i], y = vb.club_of[i];
    const Player &pa = a.players[i], &pb = b.players[i];
    const char* kind = nullptr;
    if (x >= 0 && y >= 0 && x != y) {
      if (pa.loan_end && !pb.loan_end && (pa.loan_owner & 0x3FFF) == uint32_t(y)) kind = "loan_return";
      else kind = pb.loan_end && (pb.loan_end != pa.loan_end || !pa.loan_end) ? "new_loan" : "perm";
    } else if (x < 0 && y >= 0) kind = "free_signing";
    else if (x >= 0 && y < 0) kind = "release";
    if (!kind) continue;
    Acc& c = acc[kind];
    ++c.n;
    ++c.age[age_band(pb.age)];
    c.owner_changed += pa.club164 != pb.club164;
    c.month1 += pb.contract_month == 1;
    if (y >= 0 && pb.loan_end) c.loaned_to_owner += pb.loan_owner == b.teams[size_t(y)].handle;
    c.was_on_loan += pa.loan_end != 0;
    if (y >= 0) c.owner_synced += pb.club164 == b.teams[size_t(y)].handle;  // +0x164 names the club he now belongs to
    if (y >= 0) {  // the buyer's tier and the rating gaps are measured on the world before (the buyer's squad as he found it)
      ++c.tier[b.teams[size_t(y)].tier];
      c.buyers.insert(y);
      if (rating_of(b, uint32_t(i), t) > 0) c.rating_vs_buyer.push_back(rating_of(b, uint32_t(i), t) - va.team_rating[size_t(y)]);
    }
    if (x >= 0) {
      c.sellers.insert(x);
      if (y >= 0) c.buyer_vs_seller.push_back(va.team_rating[size_t(y)] - va.team_rating[size_t(x)]);
    }
  }
  for (const char* k : kKinds) {
    const Acc& c = acc[k];
    const std::string p = k;
    out.push_back({p, double(c.n)});
    out.push_back({p + ".club164_is_buyer", double(c.owner_synced)});
    out.push_back({p + ".club164_changed", double(c.owner_changed)});
    out.push_back({p + ".contract_month1", double(c.month1)});  // winter contracts (end 31 January) among the movers
    out.push_back({p + ".loan_owner_is_buyer", double(c.loaned_to_owner)});  // a loan to the club that owns the player
    out.push_back({p + ".was_on_loan", double(c.was_on_loan)});
    for (const char* ab : {"age_u21", "age_21_24", "age_25_29", "age_30p"}) out.push_back({p + "." + ab, double(c.age.count(ab) ? c.age.at(ab) : 0)});
    for (const auto& [tier, cnt] : c.tier) out.push_back({p + ".buyer_tier_" + std::to_string(tier), double(cnt)});
    out.push_back({p + ".buyers", double(c.buyers.size())});
    out.push_back({p + ".sellers", double(c.sellers.size())});
    if (!c.rating_vs_buyer.empty())
      for (double q : {0.1, 0.5, 0.9}) out.push_back({p + ".rating_vs_buyer_p" + std::to_string(int(q * 100)), pct(c.rating_vs_buyer, q)});
    if (!c.buyer_vs_seller.empty()) out.push_back({p + ".buyer_vs_seller_p50", pct(c.buyer_vs_seller, 0.5)});
  }
  out.push_back({"reset", double(reset)});
  out.push_back({"reset_at_club", double(regen_placed)});
  out.push_back({"reset_at_club.club164_is_club", double(regen_synced)});
  out.push_back({"reset.same_regpos", double(regen_same_pos)});
  out.push_back({"reset_at_club.contract_month1", double(regen_month1)});
  return out;
}

Rows profile(const World& w, const DevelopmentTables& t) {
  Rows out;
  const View v = view(w, t);
  std::set<uint32_t> active;
  for (const Match& m : w.matches)
    for (uint32_t h : {m.home, m.away})
      if (const Team* tm = w.team_of(h)) if (is_club_team(*tm)) active.insert(h);
  std::vector<int> squad;
  size_t lt18 = 0, lt23 = 0, gt34 = 0, gk_lt = 0, df_lt = 0, mf_lt = 0, fw_lt = 0, gk0 = 0;
  std::array<std::vector<int>, 4> grp;
  std::map<int, size_t> tiers;
  std::map<int, std::vector<int>> tier_squad;
  for (const Team& tm : w.teams) {
    if (!is_club_team(tm) || !active.count(tm.handle)) continue;
    ++tiers[tm.tier];
    tier_squad[tm.tier].push_back(int(tm.roster.size()));
    std::array<int, 4> g{};
    for (uint32_t idx : tm.roster) if (idx < w.dev.size()) ++g[size_t(pes::transfer::pos_group(w.dev[idx].f[0]))];
    squad.push_back(int(tm.roster.size()));
    lt18 += tm.roster.size() < size_t(pes::transfer::kSquadFloor);
    lt23 += tm.roster.size() < 23;
    gt34 += tm.roster.size() > 34;
    gk0 += g[0] == 0;
    gk_lt += g[0] < pes::transfer::kMinGoalkeepers;
    df_lt += g[1] < pes::transfer::kMinDefenders;
    mf_lt += g[2] < pes::transfer::kMinMidfielders;
    fw_lt += g[3] < pes::transfer::kMinForwards;
    for (size_t k = 0; k < 4; ++k) grp[k].push_back(g[k]);
  }
  out.push_back({"clubs", double(squad.size())});
  for (const auto& [tier, cnt] : tiers) {
    out.push_back({"clubs_tier_" + std::to_string(tier), double(cnt)});
    out.push_back({"squad_p50_tier_" + std::to_string(tier), pct(tier_squad[tier], 0.5)});
    out.push_back({"squad_p10_tier_" + std::to_string(tier), pct(tier_squad[tier], 0.1)});
    out.push_back({"squad_p90_tier_" + std::to_string(tier), pct(tier_squad[tier], 0.9)});
  }
  for (double q : {0.0, 0.1, 0.5, 0.9, 1.0}) out.push_back({"squad_p" + std::to_string(int(q * 100)), pct(squad, q)});
  out.push_back({"squad_lt18", double(lt18)});
  out.push_back({"squad_lt23", double(lt23)});
  out.push_back({"squad_gt34", double(gt34)});
  out.push_back({"clubs_gk0", double(gk0)});
  for (int k = 1; k <= 5; ++k) out.push_back({"clubs_gk_eq" + std::to_string(k), double(std::count(grp[0].begin(), grp[0].end(), k))});
  out.push_back({"clubs_gk_ge6", double(std::count_if(grp[0].begin(), grp[0].end(), [](int g) { return g >= 6; }))});
  out.push_back({"clubs_gk_lt3", double(gk_lt)});
  out.push_back({"clubs_df_lt4", double(df_lt)});
  out.push_back({"clubs_mf_lt5", double(mf_lt)});
  out.push_back({"clubs_fw_lt3", double(fw_lt)});
  for (size_t k = 0; k < 4; ++k) out.push_back({std::string("median_") + (k == 0 ? "gk" : k == 1 ? "df" : k == 2 ? "mf" : "fw"), pct(grp[k], 0.5)});
  size_t rostered = 0, pool = 0, on_loan = 0, overdue = 0;
  std::map<std::string, size_t> pool_age;
  std::map<uint32_t, size_t> loan_ends;
  std::map<int, size_t> pool_state;  // +0x13C & 0xF of the free pool: 0 placed-before, 1 / 2 free regen, 4 left a club (retires at the next switch)
  std::vector<int> pool_rating;
  const auto date_key = [](uint32_t d) { return (d & 0xFFFF) << 16 | (d >> 16 & 0xFF) << 8 | d >> 24; };
  for (size_t i = 0; i < w.players.size() && i < w.dev.size(); ++i) {
    if (!w.dev[i].present) continue;
    const Player& p = w.players[i];
    if (v.club_of[i] >= 0) ++rostered;
    else if (const int state = int(p.w13c & 0xF); state != 3) {  // state 3 = the youth pool, not a free agent
      ++pool;
      ++pool_age[age_band(p.age)];
      ++pool_state[state];
      pool_rating.push_back(rating_of(w, uint32_t(i), t));
    }
    if (p.loan_end) {
      ++on_loan;
      ++loan_ends[(p.loan_end & 0xFFFF) * 100 + (p.loan_end >> 16 & 0xFF)];
      overdue += date_key(p.loan_end) < date_key(w.date);
    }
  }
  size_t nat = 0, nat_ge11 = 0, nat_players = 0;  // national sides (team +0x420 bits 26..28 == 1): the game's squads for them
  for (const Team& tm : w.teams) if (tm.national) { ++nat; nat_ge11 += tm.roster.size() >= 11; nat_players += tm.roster.size(); }
  out.push_back({"national_sides", double(nat)});
  out.push_back({"national_sides_ge11", double(nat_ge11)});
  out.push_back({"national_roster_total", double(nat_players)});
  size_t month1 = 0, flagged_club = 0;
  for (size_t i = 0; i < w.players.size() && i < w.dev.size(); ++i)
    if (w.dev[i].present && v.club_of[i] >= 0) { month1 += w.players[i].contract_month == 1; flagged_club += w.players[i].w13c >> 26 & 1; }
  out.push_back({"club_players_month1", double(month1)});   // contracts that end 31 January
  out.push_back({"club_players_flagged", double(flagged_club)});  // +0x13C bit 26: retire at the next step
  out.push_back({"rostered", double(rostered)});
  out.push_back({"free_pool", double(pool)});
  for (const char* ab : {"age_u21", "age_21_24", "age_25_29", "age_30p"}) out.push_back({std::string("free_pool.") + ab, double(pool_age.count(ab) ? pool_age.at(ab) : 0)});
  for (const auto& [st, cnt] : pool_state) out.push_back({"free_pool.state_" + std::to_string(st), double(cnt)});
  out.push_back({"free_pool.rating_p50", pct(pool_rating, 0.5)});
  out.push_back({"free_pool.rating_p90", pct(pool_rating, 0.9)});
  out.push_back({"on_loan", double(on_loan)});
  for (const auto& [ym, cnt] : loan_ends) out.push_back({"loan_end_" + std::to_string(ym), double(cnt)});
  out.push_back({"loan_overdue", double(overdue)});
  return out;
}

void print(const std::string& label, const Rows& rows, bool one_line) {
  if (one_line) {
    std::printf("%s\t", label.c_str());
    for (const char* k : kKinds) std::printf("%s=%g ", k, get(rows, k));
    std::printf("reset=%g reset_at_club=%g\n", get(rows, "reset"), get(rows, "reset_at_club"));
    return;
  }
  for (const auto& [k, v] : rows) std::printf("%s\t%s\t%g\n", label.c_str(), k.c_str(), v);
}

Rows pool_detail(const World& w, const MlTables& t) {
  Rows out;
  const View v = view(w, t.development);
  std::vector<int> club_r;
  for (size_t k = 0; k < w.teams.size(); ++k) if (is_club_team(w.teams[k]) && !w.teams[k].roster.empty()) club_r.push_back(v.team_rating[k]);
  const int c10 = int(pct(club_r, 0.1)), c50 = int(pct(club_r, 0.5)), c90 = int(pct(club_r, 0.9));
  std::map<std::string, size_t> n;
  std::map<std::string, std::vector<int>> rating;
  for (size_t i = 0; i < w.players.size() && i < w.dev.size(); ++i) {
    if (!w.dev[i].present || v.club_of[i] >= 0) continue;
    const Player& p = w.players[i];
    const int state = int(p.w13c & 0xF);
    if (state == 3) continue;  // the youth pool
    const std::string band = age_band(p.age);
    const int r = rating_of(w, uint32_t(i), t.development);
    rating[band].push_back(r);
    if (p.age < 21) {
      ++n["u21.age_" + std::to_string(p.age < 16 ? 15 : int(p.age))];
      ++n["u21.state_" + std::to_string(state)];
    }
    n[band + ".ge_club_p10_m3"] += r >= c10 - 3 ? 1 : 0;
    n[band + ".ge_club_p50_m3"] += r >= c50 - 3 ? 1 : 0;
  }
  for (const auto& [k, c] : n) out.push_back({k, double(c)});
  for (const auto& [band, rs] : rating)
    for (double q : {0.1, 0.5, 0.9}) out.push_back({band + ".rating_p" + std::to_string(int(q * 100)), pct(rs, q)});
  size_t clubs = 0, clubs_young_above = 0, young_above = 0;  // the club plan's own kYoungAbove flag (process 12's gate), exact
  for (size_t k = 0; k < w.teams.size(); ++k) {
    if (!is_club_team(w.teams[k]) || w.teams[k].roster.empty()) continue;
    ++clubs;
    size_t n = 0;
    for (const pes::scout::PlanEntry& e : pes::scout::build_club_plan(w, t, k).squad) n += (e.flags & pes::scout::kYoungAbove) != 0;
    clubs_young_above += n != 0;
    young_above += n;
  }
  // Club-less records per age year 16..20: the registered-position rating (code 0xD, as the plan and the search index use) and the best
  // rating over the 13 positions (process 12's window is per position), p50, and how many reach 65 (process 12's floor 0x41).
  std::map<int, std::vector<int>> reg_r, best_r;
  for (size_t i = 0; i < w.players.size() && i < w.dev.size(); ++i) {
    if (!w.dev[i].present || v.club_of[i] >= 0 || (w.players[i].w13c & 0xF) == 3) continue;
    const int a = int(w.players[i].age);
    if (a < 16 || a > 20) continue;
    std::array<int32_t, pes::team::kGetters> g;
    std::copy_n(w.dev[i].f.begin(), g.size(), g.begin());
    int best = 0;
    for (int pos = 0; pos < 13; ++pos) best = std::max(best, pes::team::position_rating(g, t.development.rating, pos, 2) & 0xFF);
    reg_r[a].push_back(pes::team::position_rating(g, t.development.rating, 0xD, 2) & 0xFF);
    best_r[a].push_back(best);
  }
  for (const auto& [a, rs] : reg_r) {
    const std::string k = "age" + std::to_string(a);
    out.push_back({k + ".reg_rating_p50", pct(rs, 0.5)});
    out.push_back({k + ".best_rating_p50", pct(best_r[a], 0.5)});
    out.push_back({k + ".best_ge65", double(std::count_if(best_r[a].begin(), best_r[a].end(), [](int r) { return r >= 65; }))});
  }
  out.push_back({"clubs", double(clubs)});
  out.push_back({"clubs_with_young_above", double(clubs_young_above)});
  out.push_back({"club_young_above_players", double(young_above)});
  out.push_back({"club_rating_p10", double(c10)});
  out.push_back({"club_rating_p50", double(c50)});
  out.push_back({"club_rating_p90", double(c90)});
  return out;
}

Rows index_detail(const World& w, const DevelopmentTables& t) {
  Rows out;
  if (!w.agents.index.built) return out;
  const View v = view(w, t);
  std::vector<int> bucket(w.players.size(), -1);
  std::vector<uint32_t> flags(w.players.size(), 0);
  for (size_t b = 0; b < w.agents.index.buckets.size(); ++b)
    for (const SearchIndexEntry& e : w.agents.index.buckets[b])
      if (e.player < bucket.size()) { bucket[e.player] = int(b); flags[e.player] = e.flags; }
  std::map<std::string, size_t> n;
  for (size_t i = 0; i < w.players.size() && i < w.dev.size(); ++i) {
    if (!w.dev[i].present || v.club_of[i] >= 0) continue;
    const Player& p = w.players[i];
    const int state = int(p.w13c & 0xF);
    if (state == 3) continue;
    const std::string k = std::string(p.age < 21 ? "u21" : "21p") + ".state_" + std::to_string(state);
    std::array<int32_t, pes::team::kGetters> g;
    std::copy_n(w.dev[i].f.begin(), g.size(), g.begin());
    const int r = (pes::team::position_rating(g, t.rating, 0xD, 2) & 0xFF) - 0x28;
    ++n[k + ".n"];
    if (bucket[i] < 0) ++n[k + ".no_entry"];
    else if (flags[i] == 0) ++n[k + ".flags0"];
    else if (bucket[i] > r + 3 || bucket[i] < r - 3) ++n[k + (bucket[i] > r ? ".stale_high" : ".stale_low")];
    else ++n[k + ".live"];
  }
  for (const auto& [k, c] : n) out.push_back({k, double(c)});
  return out;
}

}  // namespace pes::ml::transfer_metrics
