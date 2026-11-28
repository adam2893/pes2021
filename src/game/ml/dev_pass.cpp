#include "ml/dev_pass.h"

#include <algorithm>
#include <climits>
#include <vector>

#include "competition/league_order.h"
#include "ml/squad_meter.h"

// Each float operation is its own statement, as the game's single-precision code rounds after every operation (no fused multiply-add).
#pragma STDC FP_CONTRACT OFF

namespace pes::ml {
namespace {

constexpr int kPhases = 23;
constexpr uint32_t kNoMin = 0xFFFFFFFFu;

// cvttss2si: truncation, with the "integer indefinite" value for NaN and out-of-range inputs.
int32_t cvtt32(float f) { return f >= -2147483648.0f && f < 2147483648.0f ? int32_t(f) : INT32_MIN; }
int64_t cvtt64(float f) { return f >= -9223372036854775808.0f && f < 9223372036854775808.0f ? int64_t(f) : INT64_MIN; }
float round_away(float f) {  // the game's "f >= 0 ? f + 0.5 : f - 0.5" before a truncating conversion (a NaN takes the second arm)
  if (f >= 0.0f) { const float r = f + 0.5f; return r; }
  const float r = f - 0.5f;
  return r;
}

pes::ml::DevBytes bytes_of(const pes::team::DevSamplePlayer& d) {
  return {d.phase, d.pairs, uint8_t(d.progress)};
}

// FUN_1414DB7D0: subtract `v` from the score of the pair whose first category is `cat`, or add it when `cat` is the second; -100..100.
void add_category_score(pes::ml::DevBytes& b, const pes::team::DevTables& t, int cat, int8_t v) {
  for (size_t k = 0; k < 4; ++k) {
    const int s = t.pairs[2 * k] == cat ? b.pair[k] - v : t.pairs[2 * k + 1] == cat ? b.pair[k] + v : INT_MAX;
    if (s == INT_MAX) continue;
    b.pair[k] = int8_t(std::clamp(s, -100, 100));
    return;
  }
}

// PlayerDev_ComputeRecord with its third argument 1: the record bytes (pairs from dev_record, phase 0, the progress byte).
pes::ml::DevBytes compute_record(const World& w, const pes::team::DevTables& t, uint32_t idx, uint32_t all_max, uint32_t all_min,
                                 uint32_t team_max, uint32_t team_min) {
  const auto& d = w.dev[idx];
  pes::ml::DevBytes b;
  const auto r = pes::team::dev_record(d, t);
  for (size_t k = 0; k < 4; ++k) b.pair[k] = int8_t(r[k]);
  const size_t skill = t.skill_ids.size() > 0x26 ? size_t(t.skill_ids[0x26]) : d.f.size();
  b.progress = compute_progress(w.players[idx].f13c, all_max, all_min, team_max, team_min, d.f[0x30],
                                skill < d.f.size() && d.f[skill] == 1, w.players[idx].age);
  return b;
}

}  // namespace

uint8_t compute_progress(uint32_t fame, uint32_t all_max, uint32_t all_min, uint32_t team_max, uint32_t team_min, int f30, bool skill,
                         int age) {
  const float a = 192.0f / float(all_max - all_min);  // 0x1429863B0
  const float g = a * float(fame - all_min);
  int8_t c;
  if (team_max == 0 || team_min == kNoMin) {
    c = int8_t(cvtt64(g));
  } else {
    const float b = 192.0f / float(team_max - team_min);
    const float tm = b * float(fame - team_min);
    const float s = tm + g;
    const float h = s * 0.5f;  // 0x142565600
    c = int8_t(cvtt32(round_away(h)));
  }
  uint8_t p = uint8_t(c);
  const float x = float(p) * float(uint32_t(f30));
  const float y = x / 6.0f;  // 0x14259BDEC
  const int32_t r1 = cvtt32(round_away(y));
  const float z = float(r1 & 0xFF) * 0.9f;  // 0x14258C260
  p = uint8_t(cvtt32(round_away(z)));
  if (skill) p = uint8_t(p + 10);
  return uint8_t(p + age - 15);
}

uint8_t phase_progress_mark(const pes::team::DevTables& t, int phase, int level) {
  if (phase >= kPhases) return 0;
  switch (phase_category(t, phase)) {
    case 1: return level == 2 ? 0x20 : level == 3 ? 0x30 : 0;
    case 2: return 0x40;
    case 3: return level == 2 ? 0x60 : level == 3 ? 0x80 : 0x40;
    case 5: if (level == 2) return 0xC0; if (level == 3) return 0xE0; return 0xA0;  // falls into case 4
    case 4: return 0xA0;
    case 6: case 7: return 0xFF;
    default: return 0;
  }
}

size_t apply_sample_marks(World& w, const pes::team::DevTables& t) {
  size_t n = 0;
  for (size_t i = 0; i < w.dev.size() && i < w.players.size(); ++i) {
    auto& d = w.dev[i];
    if (!d.present || d.user_club || d.state == 3 || d.state == 5 || d.phase == 0x12 || d.phase == 0x13) continue;
    const int mark = d.phase_mark & 0x7F;
    if ((mark != 0x12 && mark != 0x13) || (d.f[0x2D] & 0xFF) < 30) continue;
    if (mark == 0x12 && w.players[i].team0 != w.players[i].club164) continue;
    d.phase = mark;
    d.progress = phase_progress_mark(t, mark, 0);
    d.bucket = 0;
    ++n;
  }
  return n;
}

void phase_after_step(pes::team::DevSamplePlayer& d, const pes::team::DevTables& t) {
  DevBytes b = bytes_of(d);
  const int n = next_phase(b, t);
  if (n >= 1 && n <= 0x16) {
    d.phase = n;
    b.phase = n;
    d.bucket = dev_bucket(b, t);
  } else if (d.phase >= 1 && d.phase <= 0x16 && phase_bucket_flag(t, d.phase)) {
    d.bucket = dev_bucket(b, t);
  }
}

void set_special_phase(pes::team::DevSamplePlayer& d, const pes::team::DevTables& t, int phase, int level, bool copy, bool minus1) {
  const int ph = phase;
  if (ph < 0 || ph >= kPhases) return;
  DevBytes b = bytes_of(d);
  for (int j = 0; j < 4; ++j) {
    const int cat = phase_pair_category(t, ph, j);
    if (!phase_pair_flag(t, ph, j)) {
      if (cat != 8) { b.pair[size_t(j)] = 0; add_category_score(b, t, cat, int8_t(phase_threshold(t, ph, 1))); }
    } else if (cat == 8) {
      int8_t v = int8_t(phase_threshold(t, ph, 0));
      if (b.pair[size_t(j)] < 0) v = int8_t(-v);
      b.pair[size_t(j)] = v;
    } else {
      b.pair[size_t(j)] = 0;
      add_category_score(b, t, cat, int8_t(phase_threshold(t, ph, 0)));
    }
  }
  b.progress = uint8_t(phase_progress_mark(t, ph, level) - (minus1 ? 1 : 0));
  d.pairs = b.pair;
  d.progress = b.progress;
  if (!copy) return;  // the phase byte and the bucket are written only with the copy flag
  int next = ph, lvl = level;
  if (minus1) {  // the re-pick: the first candidate of the highest category on the record with phase 0, level 3; none: phase 0, level 0
    DevBytes c = b;
    c.phase = 0;
    const auto cands = phase_candidates(c, t);
    lvl = 0;
    next = 0;
    if (!cands.empty()) {
      int top = 0;
      next = ph;
      for (int x : cands) {
        const int cat = phase_category(t, x);
        if (top < cat) { top = cat; next = x; }
      }
      lvl = 3;
    }
  }
  d.phase = next;
  d.bucket = phase_bucket_flag(t, next) ? lvl : 0;
}

void set_own_phase_special(pes::team::DevSamplePlayer& d, const pes::team::DevTables& t) { set_special_phase(d, t, d.phase, 1, true, true); }

void assign_team_phase(World& w, const MlTables& t, const pes::team::DevTables& dev, uint32_t idx, uint32_t team) {
  auto& d = w.dev[idx];
  const bool has_team = team != pes::competition::kInvalidTeamHandle;
  if (d.phase == 0x13) {
    d.progress = phase_progress_mark(dev, 0x13, 0);
    d.phase_mark = 0x13;
    d.bucket = 0;
    return;
  }
  if (has_team && is_club_icon(t, team, w.players[idx].id30)) {
    d.progress = phase_progress_mark(dev, 0x12, 0);
    d.phase = 0x12;
    d.phase_mark = 0x12;
    d.bucket = 0;
    return;
  }
  DevBytes b = bytes_of(d);
  d.phase = next_phase(b, dev);
  b.phase = d.phase;
  d.bucket = dev_bucket(b, dev);
  if (d.phase == 0 && has_team && (w.players[idx].home_club >> 14) == (team >> 14)) {
    d.phase_mark = 1;
    d.phase = 1;
    b.phase = 1;
    d.bucket = dev_bucket(b, dev);
  }
}

int first_strict_max(const std::vector<int>& values, const std::vector<bool>& eligible) {
  int best = 0, at = -1;
  for (size_t i = 0; i < values.size() && i < eligible.size(); ++i)
    if (eligible[i] && best < values[i]) { best = values[i]; at = int(i); }
  return at;
}

int phase16_pick(const std::vector<int>& ages, pes::competition::Xorshift128& rng) {
  const uint32_t n = uint32_t(ages.size());
  for (uint32_t k = 0; k < n; ++k) {
    const uint32_t i = rng.below(n);
    if (ages[i] > 0x15) return int(i);
  }
  return -1;
}

void creation_dev_pass(World& w, const MlTables& t, const pes::team::DevTables& dev, const pes::team::RatingTables& rating,
                       bool original_lineup, pes::competition::Xorshift128* rng) {
  uint32_t all_max = 0, all_min = kNoMin;
  for (const Player& p : w.players) { all_max = std::max(all_max, p.f13c); all_min = std::min(all_min, p.f13c); }
  const uint32_t no_ref = UINT32_MAX;

  for (const Team& team : w.teams) {
    if (team.kind == 0x7B || team.non_club) continue;
    std::vector<uint32_t> best_rating, best_fame;
    int top_rating = 0;
    uint32_t top_fame = 0, low_fame = kNoMin;
    // Original Lineup candidates (the user team's, lines read 2026-11-27): under 22 (field 0x2D below 0x16), the first with the strictly
    // highest rating (0x14) and the first with the strictly highest field 0x24 + field 0x22 (0x15), both starting from 0
    std::vector<int> r14, v15;
    std::vector<bool> young;
    for (uint32_t idx : team.roster) {
      std::array<int32_t, pes::team::kGetters> g;
      std::copy_n(w.dev[idx].f.begin(), g.size(), g.begin());
      const int r = pes::team::position_rating(g, rating, 0xD, 2) & 0xFF;
      r14.push_back(r);
      v15.push_back((w.dev[idx].f[0x24] & 0xFF) + (w.dev[idx].f[0x22] & 0xFF));
      young.push_back((w.dev[idx].f[0x2D] & 0xFF) < 0x16);
      if (r > top_rating) { best_rating.assign(1, idx); top_rating = r; }
      else if (r == top_rating) best_rating.push_back(idx);
      const uint32_t f = w.players[idx].f13c;
      if (f > top_fame) { best_fame.assign(1, idx); top_fame = f; }
      else if (f == top_fame) best_fame.push_back(idx);
      low_fame = std::min(low_fame, f);
    }
    const int c14 = first_strict_max(r14, young), c15 = first_strict_max(v15, young);
    const uint32_t cand14 = c14 < 0 ? no_ref : team.roster[size_t(c14)], cand15 = c15 < 0 ? no_ref : team.roster[size_t(c15)];
    const uint32_t captain = team.captain < team.roster.size() ? team.roster[team.captain] : no_ref;
    std::vector<uint32_t> phase0;  // the user team's players left in phase 0 (the 0x16 pick's list)
    for (uint32_t idx : team.roster) {
      const DevBytes b = compute_record(w, dev, idx, all_max, all_min, top_fame, low_fame);
      auto& d = w.dev[idx];
      d.pairs = b.pair;
      uint8_t p = b.progress;
      if (std::find(best_rating.begin(), best_rating.end(), idx) != best_rating.end()) p = uint8_t(p + 10);
      if (std::find(best_fame.begin(), best_fame.end(), idx) != best_fame.end()) p = uint8_t(p + 10);
      if (idx == captain) p = uint8_t(p + 10);
      d.progress = p;
      assign_team_phase(w, t, dev, idx, team.handle);
      if (team.user && original_lineup) {  // PlayerDev_SetSpecialPhase(record, 0x14 or 0x15, level 0, copy 1, no mark-1)
        if (idx == cand14) set_special_phase(d, dev, 0x14, 0, true, false);
        else if (idx == cand15) set_special_phase(d, dev, 0x15, 0, true, false);
      }
      if (team.user && d.phase == 0) phase0.push_back(idx);
    }
    if (!team.user) continue;
    // Original Lineup, the 0x16 pick (gate 0x14132A8B4): Below(n) over the user players still in phase 0, until one is 22 or older; at
    // most n draws, the bound never reduced
    if (original_lineup && rng && !phase0.empty()) {
      std::vector<int> ages;
      for (uint32_t idx : phase0) ages.push_back(w.dev[idx].f[0x2D] & 0xFF);
      if (const int k = phase16_pick(ages, *rng); k >= 0) set_special_phase(w.dev[phase0[size_t(k)]], dev, 0x16, 0, true, false);
    }
    std::vector<uint32_t> pick;  // the user's team: the players of the highest category among 3, 5 and 6
    int pick_cat = 0;
    for (uint32_t idx : team.roster) {
      const int ph = w.dev[idx].phase;
      if (ph == 0) continue;
      const int cat = phase_category(dev, ph);
      if (cat != 3 && cat != 5 && cat != 6) continue;
      if (!pick.empty()) {
        if (cat < pick_cat) continue;
        if (cat > pick_cat) pick.clear();
      }
      pick.push_back(idx);
      pick_cat = cat;
    }
    if (pick.empty()) continue;
    uint32_t low = pick.front();
    for (uint32_t idx : pick) if (w.dev[idx].progress < w.dev[low].progress) low = idx;
    set_own_phase_special(w.dev[low], dev);
  }

  for (uint32_t idx = 0; idx < w.players.size(); ++idx) {
    if (w.players[idx].id30 == 0) continue;  // no valid ref
    const int s = w.dev[idx].state;
    if (s <= 6 && (0x69 >> s & 1)) continue;  // states 0, 3, 5, 6
    const DevBytes b = compute_record(w, dev, idx, all_max, all_min, 0, kNoMin);
    auto& d = w.dev[idx];
    d.phase = 0;
    d.pairs = b.pair;
    d.progress = b.progress;
    assign_team_phase(w, t, dev, idx, pes::competition::kInvalidTeamHandle);
  }
}

void creation_morale(World& w) {
  for (size_t i = 0; i < w.players.size(); ++i) {
    Player& p = w.players[i];
    const int m = w.dev[i].phase == 0x12 ? 80 : ((p.home_club ^ p.team0) & 0xFFFFC000u) == 0 ? 60 : p.post_draw ? 55 : 40;
    p.morale = m;
    p.w13c = (p.w13c & ~(0x7Fu << 18)) | uint32_t(m) << 18;
  }
}

}  // namespace pes::ml
