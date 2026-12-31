#include "scout/scout_step.h"

#include <algorithm>
#include <string>

#include "match/match_day.h"
#include "ml/career_values.h"
#include "ml/player_event.h"
#include "ml/regulation_queries.h"
#include "team/rating.h"

namespace pes::scout {
namespace {

using pes::competition::Xorshift128;
constexpr uint32_t kNoTeam = 0xFFFFFFFFu;
constexpr uint32_t kAnyPosition = 0xD;
constexpr uint32_t kNoValue = 0xFFFFFFFFu;  // DAT_14351AE28, the "no value" constant (as in player_search.cpp: probable)

// The game's list scans compare a ref by its low 16 bits and high dword; a ref with a zero high dword equals any entry with one.
bool ref_eq(uint64_t a, uint64_t b) {
  if ((a >> 32) == 0) return (b >> 32) == 0;
  return (a & 0xFFFF) == (b & 0xFFFF) && (a >> 32) == (b >> 32);
}
bool contains_ref(const std::vector<uint64_t>& v, uint64_t r) {
  return std::any_of(v.begin(), v.end(), [&](uint64_t x) { return ref_eq(r, x); });
}

}  // namespace

// FUN_1414CDBE0: the country id a filter row's value names (0xFFFF = none), 25 {value, key} pairs read from the function's immediates.
int16_t area_country(uint32_t key) {
  static constexpr uint32_t kPairs[25][2] = {
      {0xCC, 2},  {0xEC, 4},  {0xD7, 5},  {0xE4, 6},  {0xD0, 3},  {0xE0, 7},  {0xC5, 8},  {0xE6, 9},   {0xEE, 10},
      {0xBE, 0x1B}, {0xE8, 0xF}, {0xE2, 0xE}, {0xCB, 0xC}, {0xE3, 0xB}, {0xED, 0xD}, {0x92, 0x10}, {0x90, 0x11}, {0x93, 0x12},
      {0x7C, 0x14}, {0x94, 0x13}, {7, 0x15},  {0x24, 0x1C}, {0xFFFE, 0x16}, {0xFFFD, 0x17}, {0xFFFC, 0x18}};
  for (const auto& p : kPairs)
    if (p[1] == key) return int16_t(p[0]);
  return int16_t(0xFFFF);
}

namespace {

struct Step {
  const ml::World& w;
  const ml::MlTables& t;
  const ScoutTables& st;
  const ClubPlan& plan;
  const ml::Team& user;
  ScoutStepReport& rep;
  Xorshift128& rng;
  ScoutBlock& block;

  std::array<int32_t, pes::team::kGetters> getters(uint32_t idx) const {
    std::array<int32_t, pes::team::kGetters> g;
    std::copy_n(w.dev[idx].f.begin(), g.size(), g.begin());
    return g;
  }
  int rating(uint32_t idx, uint32_t pos) const { return pes::team::position_rating(getters(idx), t.development.rating, int(pos), 2) & 0xFF; }
  int playable(uint32_t idx, uint32_t pos) const { return pes::team::position_flag(getters(idx), int(pos)); }  // Lineup_CriterionC1
  uint32_t index_of(uint64_t ref) const { return uint32_t(ref & 0xFFFF); }

  // ScoutComponent_IsTracked
  bool tracked(uint64_t ref) const {
    if (!ref_valid(ref)) return false;
    return std::any_of(block.tracked.begin(), block.tracked.end(), [&](const ScoutEntry& e) { return ref_eq(ref, e.ref); });
  }

  // Player_BelongsToUserClub: state nibble 3; the reserve-link branch needs Team +0x62C, which is invalid on every vanilla team.
  bool belongs_to_user(uint32_t idx) const {
    return ref_valid(native_ref(w, idx)) && (w.players[idx].w13c & 0xF) == 3;
  }

  // FUN_140F1C7F0
  static int valid_refs(const ScoutRecord& r) {
    return int(std::count_if(r.slots.begin(), r.slots.end(), [](const ScoutEntry& e) { return ref_valid(e.ref); }));
  }

  // Finance_WageHeadroom (0x141567EF0): the shared implementation (ml::wage_headroom, the World's pending signings).
  int32_t wage_headroom() const { return ml::wage_headroom(w); }

  // FUN_1415705C0 with the position-flag switch off and the limit 2: 1 + the squad players (not the candidate) playable at `code` and rated
  // above him, stopping at 3.
  uint32_t rank_in_user_squad(uint32_t cand, uint32_t code) const {
    const uint64_t cref = native_ref(w, cand);
    if (!ref_valid(cref)) return 5;
    const int mine = rating(cand, code);
    uint32_t count = 1;
    for (const uint32_t e : user.roster) {
      if (e >= w.players.size()) continue;
      const uint64_t eref = native_ref(w, e);
      if (!ref_valid(eref)) continue;
      if (ref_eq(cref, eref)) continue;
      if (playable(e, code) == 0) continue;
      if (rating(e, code) > mine) ++count;
      if (count > 2) return count;
    }
    return count;
  }

  // Finance_Player_Value(ref, 0) at the player's own club (ml::record_value).
  int32_t player_value(uint32_t idx) const { return ml::record_value(w, t.development.rating, idx); }

  uint8_t region_of(uint32_t country) const {
    const auto it = st.country_region.find(country);
    return it == st.country_region.end() ? st.first_country_region : it->second;
  }

  // FUN_140F1C5B0 / FUN_1414CDBE0 / FUN_140F1C5E0 and the checks of the step's filter branch (rec flags low byte != 0).
  bool filter_match(uint32_t idx, uint32_t key) {
    const ml::Player& p = w.players[idx];
    const std::array<uint32_t, 4>* row = nullptr;
    if (st.filter_loaded)
      for (const auto& r : st.filter_rows)
        if (r[0] == key) { row = &r; break; }
    if (!row) { rep.issues.push_back("filter row for key " + std::to_string(key) + " not found (the game's lookup returns garbage)"); return false; }
    const uint32_t area = (*row)[1];
    const int16_t country = area_country(area);
    const uint32_t regions[2] = {(*row)[2], (*row)[3]};
    auto in_regions = [&](uint32_t r) { return regions[0] == r || regions[1] == r; };
    if (p.team0 == kNoTeam) {
      if (country == -1) return in_regions(region_of(p.f144 & 0xFFFF));
      return int16_t(p.f144 & 0xFFFF) == country;
    }
    const ml::Team* tm = w.team_of(p.team0);
    if (!tm) { rep.issues.push_back("player's team record not found"); return false; }
    const uint32_t region = region_of(uint32_t(tm->country));
    const int reg = ml::first_league_regulation(w, p.team0);
    const auto* rw = ml::reg_of(w, reg);
    const uint32_t league_area = rw ? uint32_t(ml::area_of(*rw)) : 0;  // GetOrBlank: a blank row holds zeros
    if (area != 0) return area == league_area;
    return in_regions(region);
  }

  // FUN_140F1CB00 (mode byte 1): the user club's preferences accept the player when his region (+0x144) is one of the squad mix's three,
  // his slot-0 team id is one of the club's league handle slots' (+0x678; ids compared >> 14, so a club-less player matches an invalid
  // slot), or his team's league regulation's competition kind (row +0x80; none without a league) is one of the club's +0x66C values; a
  // club with no preference at all (first mix region, first slot and first value unset) accepts anyone.
  bool preferred(uint32_t idx) const {
    const ml::Player& p = w.players[idx];
    for (const uint16_t r : user.mix_region) if (uint16_t(p.f144) == r) return true;
    for (const uint32_t h : user.search.league_slot) if ((p.team0 >> 14) == (h >> 14)) return true;
    const auto* rw = ml::reg_of(w, ml::first_league_regulation(w, p.team0));
    const uint32_t kind = rw ? uint32_t(rw->kind) : kNoValue;
    for (const uint32_t v : user.search.league_value) if (kind == v) return true;
    return user.mix_region[0] == 0xFFFF && user.search.league_slot[0] == kNoTeam && user.search.league_value[0] == kNoValue;
  }

  // FUN_14158AD70: the number of skill fields (PlayerDev_SkillFieldId 0..0x28) equal to 1.
  int skills(uint32_t idx) const {
    int n = 0;
    for (size_t j = 0; j < 0x29; ++j) n += w.dev[idx].f[size_t(t.development.dev.skill_ids[j]) % w.dev[idx].f.size()] == 1;
    return n;
  }
  // The number of positions 0..12 the player is playable at.
  int positions(uint32_t idx) const {
    int n = 0;
    for (uint32_t j = 0; j < 13; ++j) n += playable(idx, j) != 0;
    return n;
  }

  // FUN_140F1B310: appends to the tracked table (the oldest entries drop past 32).
  void track(const ScoutEntry& e) {
    if (!ref_valid(e.ref)) return;
    std::vector<uint64_t> refs;
    for (const auto& x : block.tracked) if (ref_valid(x.ref)) refs.push_back(x.ref);
    refs.push_back(e.ref);
    if (refs.size() > 32) refs.erase(refs.begin());
    for (size_t i = 0; i < refs.size(); ++i) {
      ScoutEntry& d = block.tracked[i];
      d.ref = refs[i];
      d.code = kAnyPosition;
      d.grade = 0;
      d.date = ml::kDateInvalid;
      d.club = kNoTeam;
      d.flag = 0;
    }
  }

  // FUN_140F1E2F0: each result goes to the next free slot of the record; results past the 16 slots are dropped.
  static void write_back(ScoutRecord& rec, const std::vector<ScoutEntry>& results) {
    size_t r = 0;
    for (size_t s = 0; s < 16 && r < results.size(); ++s) {
      if (ref_valid(rec.slots[s].ref)) continue;
      const ScoutEntry& src = results[r++];
      ScoutEntry& d = rec.slots[s];
      d.ref = src.ref; d.code = src.code; d.grade = src.grade; d.date = src.date; d.club = src.club; d.flag = src.flag;
    }
  }
};

// The trace holds each draw's bound: 0 for Random_Xorshift128_Next, n for Random_Xorshift128_Below(n).
void count_draws(const std::vector<uint32_t>& trace, ScoutStepReport& rep) {
  rep.next_calls = size_t(std::count(trace.begin(), trace.end(), 0u));
  rep.below_calls = trace.size() - rep.next_calls;
}

}  // namespace

ScoutStepReport scout_step(const ml::World& w, ScoutBlock& block, size_t index, const ScoutStepInput& in, Xorshift128& rng) {
  ScoutStepReport rep;
  if (!in.tables || !in.scout || !in.plan) { rep.issues.push_back("scout_step: tables, scout tables and plan are required"); return rep; }
  const ml::MlTables& t = *in.tables;
  if (index >= 3) { rep.issues.push_back("record index out of range (the game reads a null record)"); return rep; }
  const bool pick = in.mode != 0;  // the game tests the mode byte against 0 only
  if (!t.development.rating.complete() || !t.development.dev.complete() || w.dev.size() != w.players.size()) { rep.issues.push_back("rating or development tables incomplete"); return rep; }
  if (w.players.size() > 0x7530) { rep.issues.push_back("more than 0x7530 player records (the game maps the rest to a dummy record)"); return rep; }
  const ml::Team* user = w.user_team();
  if (!user) return rep;  // EditData_FindTeamByKind(3) invalid: the step returns at once
  rep.ran = true;

  // Next counting: the generator's trace is borrowed for the step.
  std::vector<uint32_t> own_trace;
  std::vector<uint32_t>* outer = rng.trace;
  rng.trace = &own_trace;

  Step s{w, t, *in.scout, *in.plan, *user, rep, rng, block};
  ScoutRecord& rec = block.records[index];
  const uint32_t today = w.date;
  const uint32_t uh = user->handle;
  const uint32_t parent = user->parent;

  // 3. The exclusion list X: every valid ref of the three records, in order.
  std::vector<uint64_t> X;
  for (const ScoutRecord& r : block.records)
    for (const ScoutEntry& e : r.slots)
      if (ref_valid(e.ref)) X.push_back(e.ref);

  rep.excluded = X.size();
  // 6. k, how many codes to scout.
  uint32_t k;
  if (X.size() >= 10) k = 1;
  else if (X.size() < 5) k = 3;
  else k = 2 - (rng.below(2) != 0 ? 1u : 0u);  // 0x140F1EABA

  // 7. The code list C. The user's lineup (FUN_14156D9E0's first 11 entries): the formation slots' players and slot positions.
  struct Line { uint64_t ref; uint32_t pos; };
  std::vector<Line> lineup;
  for (size_t sl = 0; sl < 11; ++sl) {
    const uint32_t ri = user->slots[sl];
    const uint64_t ref = ri < user->roster.size() ? native_ref(w, user->roster[ri]) : kInvalidRef;
    lineup.push_back({ref, user->tactics.blocks[0].position(0, sl)});
  }
  std::vector<uint32_t> C;
  auto add_distinct = [&](uint32_t c) {
    if (std::find(C.begin(), C.end(), c) == C.end()) C.push_back(c);
  };
  auto fill_class = [&]() { C.assign(k, rec.position); };
  if (rec.kind == 0) {
    struct Sc { uint64_t ref; uint32_t rating, pos; };
    std::vector<Sc> sc;
    for (const Line& l : lineup)
      if (ref_valid(l.ref)) sc.push_back({l.ref, uint32_t(s.rating(s.index_of(l.ref), l.pos)), l.pos});
    std::stable_sort(sc.begin(), sc.end(), [](const Sc& a, const Sc& b) { return a.rating < b.rating; });  // FUN_140F18D90: insertion sort on +0x10
    for (const Sc& e : sc) {
      add_distinct(e.pos);
      if (C.size() >= k) break;
    }
  } else if (rec.kind == 1 && rec.position == kAnyPosition) {
    std::vector<uint64_t> refs;
    for (const Line& l : lineup) if (ref_valid(l.ref)) refs.push_back(l.ref);
    pes::competition::shuffle_msvc(refs, rng);  // Std_ShuffleU64
    for (const uint64_t r : refs) {
      add_distinct(uint32_t(w.dev[s.index_of(r)].f[0]));
      if (C.size() >= k) break;
    }
  } else if (rec.position == kAnyPosition) {
    std::vector<uint32_t> list;
    switch (rec.kind) {
      case 2: list = {0xC, 0xB, 0xA, 9}; break;
      case 3: list = {8, 5, 4, 7, 6}; break;
      case 4: list = {1, 3, 2}; break;
      case 5: list = {0}; break;
      default: break;
    }
    pes::competition::shuffle_msvc(list, rng);
    for (uint32_t i = 0; i < k; ++i) C.push_back(i < list.size() ? list[i] : kAnyPosition);
  } else {
    fill_class();
  }
  rep.codes = C;
  rep.k = k;

  // 8. Wage headroom (only the 0x300 limits read it).
  const bool limits = (rec.flags & 0x300) != 0;
  if (limits && !w.finance.loaded) rep.issues.push_back("user finance block not loaded (value and wage limits)");
  const int32_t headroom = limits ? s.wage_headroom() : 0;

  // 9. The candidate pass.
  std::vector<uint64_t> L;
  const uint32_t filter_key = rec.flags & 0xFF;
  for (uint32_t i = 0; i < w.players.size(); ++i) {
    const ml::Player& p = w.players[i];
    if ((p.w13c >> 26 & 1) || (p.w13c & 0xF) == 6) continue;
    if (s.belongs_to_user(i)) continue;
    if (p.team0 == uh || (p.f14a & 1)) continue;
    const uint64_t ref = native_ref(w, i);
    if (s.tracked(ref)) continue;
    // ScoutComponent_SinceTeamDate returns the whole years since +0x168 or 1, never 0 (disassembly: every path ends in a nonzero eax), so
    // the "+0x160 is the user club" test always passes. The development phase must not be 0x12 or 1.
    if (w.dev[i].phase == 0x12 || w.dev[i].phase == 1) continue;
    if (parent != kNoTeam && p.team0 == parent) continue;
    const int tier = tier_of(w, t, s.plan, i);
    rep.tiers.push_back({i, tier});
    if (tier == 1 && !pick) continue;  // mode byte 1 keeps tier-1 players
    if (!(tier < 4 && (p.w13c & 0x30) == 0)) continue;
    if (contains_ref(X, ref)) continue;
    ++rep.code_shuffles;
    pes::competition::shuffle_msvc(C, rng);  // thunk_FUN_14475A050: C is shuffled in place for every player that gets here
    uint32_t chosen = kAnyPosition;
    for (const uint32_t c : C)
      if (s.playable(i, c) > 1) { chosen = c; break; }
    if (chosen == kAnyPosition) continue;
    if (filter_key != 0 && !s.filter_match(i, filter_key)) continue;
    if (s.rank_in_user_squad(i, chosen) >= 3) continue;
    if (limits && !(s.player_value(i) <= w.finance.transfer && p.wage <= headroom)) continue;
    L.push_back(ref);
    rep.candidates.push_back(i);
  }

  // 10. L is shuffled.
  pes::competition::shuffle_msvc(L, rng);

  // 11. Per code, the first player of L that passes (modes 3 and 4 collect candidates and draw among them).
  std::vector<ScoutEntry> R;
  std::vector<uint64_t> chosen_refs, M3, M4;
  const uint32_t related[3] = {user->search.related[0], user->search.related[1], user->search.related[2]};
  // grade: 6..8 on the mode-byte-1 path; stack garbage elsewhere (0 in the captures), including the mode 3/4 pool draws in either mode.
  auto make_entry = [&](uint64_t ref, uint32_t code, uint32_t grade = 0) {
    ScoutEntry e;
    e.ref = ref;
    e.code = code;
    e.grade = grade;
    e.date = today;
    e.club = w.players[s.index_of(ref)].team0;
    e.flag = 1;
    return e;
  };
  for (const uint32_t code : C) {
    bool accepted_other = false, accepted = false;
    for (const uint64_t ref : L) {
      if (!ref_valid(ref)) continue;
      const uint32_t i = s.index_of(ref);
      const ml::Player& p = w.players[i];
      bool related_club = false;  // FUN_140F1CA70
      for (const uint32_t r : related) if ((p.team0 >> 14) == (r >> 14)) related_club = true;
      if (related_club) continue;
      if (contains_ref(chosen_refs, ref)) continue;
      if (s.playable(i, code) == 0) continue;
      uint32_t grade = 0;
      if (pick) {  // 0x140F1F9B9..: preference, then the grade; a player failing either is skipped
        ++rep.preference_calls;
        if (!s.preferred(i)) continue;
        if (w.dev[i].phase != 0) grade = 6;
        else if (s.skills(i) >= 3) grade = 7;
        else if (s.positions(i) >= 4) grade = 8;
        else continue;
      }
      const int rate = s.rating(i, kAnyPosition);
      bool take = false;
      switch (rec.mode) {
        case 1:  // the user club's best rating at the code (or its mean, if higher) must be beaten (component +0xE8, scout_update_ratings)
          if (code > kAnyPosition) { rep.issues.push_back("record mode 1 with a code past 0xD (the game reads past the table)"); break; }
          take = std::max(block.ratings[code], block.ratings[14]) < uint32_t(rate);
          break;
        case 2:
          take = ml::age_curve_class(t.transfers.pe, w.dev[i].f[0], p.age, p.age_adj) == 0;
          break;
        case 3: {
          const int n = s.positions(i);
          if (n > 3) take = true;
          else if (n > 2) M3.push_back(ref);
          break;
        }
        case 4: {
          const int n = s.skills(i);
          if (n > 2) take = true;
          else if (n != 0) M4.push_back(ref);
          break;
        }
        default:
          take = true;
          accepted_other = true;
          break;
      }
      if (take) {
        R.push_back(make_entry(ref, code, grade));
        chosen_refs.push_back(ref);
        accepted = true;
        break;
      }
      if (accepted_other) break;
    }
    if (accepted || accepted_other) continue;
    std::vector<uint64_t>* pool = rec.mode == 4 ? &M4 : rec.mode == 3 ? &M3 : nullptr;
    if (pool && !pool->empty()) {
      pes::competition::shuffle_msvc(*pool, rng);
      R.push_back(make_entry(pool->front(), code));
      chosen_refs.push_back(pool->front());
      pool->clear();
    }
  }
  // The "other mode" branch accepted a player and left the loop with cVar6 set; it adds the entry before the break above.
  // (R and chosen_refs were appended in the take path, since accepted_other implies take.)

  // Write-back.
  rep.results = R;
  if (R.empty()) {
    if (!pick && (rec.flags >> 10 & 1) == 0 && Step::valid_refs(rec) == 0) {
      rep.wake_date = ml::date_from_day_number(ml::day_number(today) + 1);  // EditData +0x1674D94 = FUN_140B00150(today, 1)
      rec.flags |= 0xC00;
    }
  } else if (pick) {
    // FUN_140F19E60 shuffles R (the same draws as Std_ShuffleU64); the first result becomes the record's player and the only one kept.
    pes::competition::shuffle_msvc(R, rng);
    rec.ref = R.front().ref;
    s.track(R.front());
    R.resize(1);
    Step::write_back(rec, R);
    block.found.push_back(R.front());
    rec.flags &= ~0xC00u;
    rep.found = 1;
  } else {
    for (const ScoutEntry& e : R) s.track(e);
    Step::write_back(rec, R);
    block.found.insert(block.found.end(), R.begin(), R.end());
    rec.flags &= ~0xC00u;
    rep.found = R.size();
  }
  rec.last_day = today;

  rng.trace = outer;
  count_draws(own_trace, rep);
  if (outer) outer->insert(outer->end(), own_trace.begin(), own_trace.end());
  return rep;
}

void scout_update_ratings(const ml::World& w, const ml::MlTables& t, ScoutBlock& block) {
  const ml::Team* u = w.user_team();
  if (!u || u->roster.empty()) return;
  const auto slots = pes::match::auto_lineup_slots(ml::sim_team(w, *u), t.development.rating, 0x17, 2);  // copy of the team, mode 2, match 0xFFFF
  auto& r = block.ratings;
  const auto rating = [&](uint32_t player, int pos) {
    std::array<int32_t, pes::team::kGetters> g;
    std::copy_n(w.dev[player].f.begin(), g.size(), g.begin());
    return uint32_t(pes::team::position_rating(g, t.development.rating, pos, 2) & 0xFF);
  };
  std::vector<int> seen;
  for (size_t k = 0; k < 11; ++k) {
    const int pos = u->tactics.blocks[0].position(0, k);  // TacticBlock_GetSlotPosition
    if (pos == 13) continue;
    const int i = slots[k];
    if (i < 0 || size_t(i) >= u->roster.size() || u->roster[size_t(i)] >= w.players.size()) continue;
    if (pos < 0 || pos > 12) continue;
    const uint32_t v = rating(u->roster[size_t(i)], pos);
    if (std::find(seen.begin(), seen.end(), pos) == seen.end()) {
      seen.push_back(pos);
      r[size_t(pos)] = v;
    } else {
      r[size_t(pos)] = std::max(r[size_t(pos)], v);
    }
    r[13] = std::max(r[13], v);
  }
  // Players the user club has signed whose deal still waits for its date raise every position.
  for (const std::vector<uint16_t>& deal : w.deals.queued)
    for (const uint16_t id : deal) {
      const ml::Contract* c = ml::find_contract(w.deals.station, id);
      if (!c || c->kind != ml::kContractPlayer || c->buyer != u->handle || c->subject >= w.players.size()) continue;
      for (int pos = 0; pos < 13; ++pos) {
        const uint32_t v = rating(uint32_t(c->subject), pos);
        r[size_t(pos)] = std::max(r[size_t(pos)], v);
        r[13] = std::max(r[13], v);
      }
    }
  uint32_t sum = 0, n = 0;
  for (size_t p = 0; p < 13; ++p) if (r[p] != 0) { sum += r[p]; ++n; }
  if (sum != 0 && n != 0) r[14] = sum / n;
}

namespace {
// Squad refs compare on the record index (low 16 bits) and the id (high dword); bytes 2-3 are not compared.
bool same_ref(uint64_t a, uint64_t b) { return uint16_t(a) == uint16_t(b) && (a >> 32) == (b >> 32); }

// BA30's slot wipe; the record's own ref goes too when it is the wiped player.
void wipe(ScoutRecord& rec, ScoutEntry& e) {
  const uint64_t ref = e.ref;
  e.ref = kInvalidRef;
  e.code = kAnyPosition;
  e.grade = 0;
  e.date = ml::kDateInvalid;
  e.club = kNoTeam;
  e.flag = 0;
  if (same_ref(rec.ref, ref)) rec.ref = kInvalidRef;
}

// FUN_140F1A390's comparator: the found date, year (low u16), then month, then day.
uint32_t date_key(uint32_t d) { return (d & 0xFFFF) << 16 | (d >> 16 & 0xFF) << 8 | d >> 24; }
}  // namespace

void scout_upkeep(const ml::World& w, ScoutBlock& block, const std::vector<uint64_t>& negotiating) {
  for (ScoutRecord& rec : block.records) {
    for (ScoutEntry& e : rec.slots) {
      if (!ref_valid(e.ref)) continue;
      const size_t idx = uint16_t(e.ref);
      const bool gone = idx >= w.players.size() || (w.players[idx].w13c >> 26 & 1) || w.players[idx].team0 != e.club;
      const bool talks = std::any_of(negotiating.begin(), negotiating.end(), [&](uint64_t r) { return same_ref(r, e.ref); });
      if (gone || talks) wipe(rec, e);
    }
    std::vector<ScoutEntry> kept;
    for (const ScoutEntry& e : rec.slots) if (ref_valid(e.ref)) kept.push_back(e);
    if (kept.size() <= 7) continue;
    // At most 16 entries: the game's std::sort is its insertion sort there, which is stable.
    std::stable_sort(kept.begin(), kept.end(), [](const ScoutEntry& a, const ScoutEntry& b) { return date_key(a.date) < date_key(b.date); });
    for (ScoutEntry& e : rec.slots)
      for (size_t i = 0; i < 3; ++i)
        if (ref_valid(e.ref) && same_ref(e.ref, kept[i].ref)) { wipe(rec, e); break; }
  }
}

}  // namespace pes::scout
