// Which rows of the table of movements with the ball fit what a player wants, best first.
// Source: PES2021.exe 1.01.00, 0x140806F00 with 0x140808790, 0x14081E960 and 0x1407F7370.
#include <algorithm>
#include <cmath>

#include "match/player_table_dribble_rules.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
using anim::DribbleClip;

namespace {
struct ClipRange { int16_t first, last; };
template <size_t N>
bool within(const ClipRange (&ranges)[N], int32_t clip) {
  const auto* r = std::upper_bound(std::begin(ranges), std::end(ranges), clip, [](int32_t v, const ClipRange& range) { return v < range.first; });
  return r != std::begin(ranges) && clip <= (r - 1)->last;
}
// Clips in which he reaches far for the ball (0x14081F3B0).
constexpr ClipRange kFar[] = {
    {534, 534}, {540, 540}, {549, 549}, {569, 569}, {572, 572}, {584, 584}, {589, 589}, {591, 591}, {602, 602}, {608, 609}, {613, 613}, {617, 617}, {621, 621},
    {628, 628}, {630, 631}, {635, 635}, {638, 639}, {642, 642}, {664, 664}, {666, 666}, {670, 671}, {673, 673}, {677, 677}, {681, 681}, {700, 700}, {703, 703},
    {705, 705}, {707, 707}, {712, 712}, {716, 716}, {722, 722}, {737, 737}, {749, 749}, {827, 827}, {864, 871}, {956, 956}, {958, 958}, {960, 960}, {962, 962},
    {1112, 1112}, {1114, 1114}, {3405, 3406}, {3413, 3413}, {3416, 3416}, {3420, 3420}, {3423, 3423}, {3425, 3425}, {3429, 3429}, {3435, 3435}, {3439, 3439},
    {3447, 3448}, {3454, 3455}, {3460, 3462}, {3470, 3471}, {3478, 3479}, {3483, 3483}, {3511, 3511}, {3520, 3520}, {3538, 3538}, {3542, 3542}, {3547, 3547},
    {3581, 3581}, {3588, 3588}, {3598, 3598}, {3665, 3665}, {3991, 3991}, {4025, 4026}, {4034, 4035}, {4084, 4084}, {4088, 4088}, {4299, 4299}};
// Clips that this dribble never takes: flicks (0x14081F240), some that only play with the ball at his feet (0x14081FAE0), others (0x14081F7E0, and the kinds 1 to 3,
// 5 and 6 of 0x14081E660).
constexpr ClipRange kNotListed[] = {
    {0, 16}, {526, 527}, {535, 539}, {542, 542}, {546, 546}, {548, 549}, {576, 576}, {580, 580}, {584, 585}, {592, 592}, {594, 594}, {596, 596}, {599, 599},
    {610, 612}, {618, 618}, {621, 622}, {625, 629}, {631, 634}, {637, 638}, {641, 641}, {650, 663}, {668, 668}, {672, 672}, {676, 676}, {680, 680}, {701, 701},
    {704, 712}, {715, 715}, {717, 720}, {722, 722}, {725, 749}, {753, 753}, {774, 775}, {784, 784}, {796, 796}, {812, 812}, {826, 826}, {858, 858}, {860, 861},
    {864, 872}, {932, 932}, {954, 969}, {989, 989}, {991, 1016}, {1018, 1029}, {1038, 1038}, {1055, 1055}, {1075, 1080}, {1108, 1120}, {1141, 1141},
    {1143, 1143}, {1153, 1170}, {1173, 1180}, {1183, 1183}, {1219, 1232}, {1904, 1904}, {3494, 3494}, {3517, 3517}, {3613, 3619}, {3851, 3855}, {3869, 3873},
    {3902, 3903}, {3957, 3960}, {3998, 3999}, {4002, 4002}, {4004, 4004}, {4023, 4026}, {4030, 4035}, {4081, 4081}, {4084, 4084}, {4086, 4086}, {4088, 4092},
    {4101, 4101}, {4123, 4123}, {4131, 4131}, {4285, 4285}, {4287, 4287}, {4299, 4299}, {4302, 4302}, {4310, 4312}, {4315, 4316}, {4355, 4355}};
// Clips that play the ball with the sole (0x14081ED30), and the ones that take it behind the standing leg (0x14081EC60, 0x14081ED20).
constexpr ClipRange kSole[] = {
    {545, 545}, {561, 561}, {563, 564}, {566, 566}, {568, 568}, {572, 572}, {574, 574}, {577, 577}, {579, 579}, {596, 596}, {598, 598}, {616, 616}, {623, 623},
    {649, 650}, {686, 686}, {688, 688}, {690, 690}, {692, 692}, {726, 726}, {750, 750}, {753, 753}, {755, 755}, {765, 765}, {775, 775}, {777, 777}, {787, 787},
    {796, 798}, {812, 812}, {814, 814}, {821, 821}, {824, 824}, {826, 826}, {830, 830}, {842, 842}, {844, 848}, {853, 853}, {865, 865}, {872, 872}, {934, 939},
    {971, 971}, {977, 977}, {981, 985}, {1000, 1000}, {1008, 1008}, {1017, 1017}, {1025, 1025}, {1027, 1027}, {1033, 1041}, {1093, 1097}, {1122, 1122},
    {1128, 1128}, {1130, 1130}, {1133, 1137}, {1155, 1155}, {1171, 1172}, {1179, 1179}, {1182, 1182}, {1184, 1189}, {1210, 1212}, {2446, 2446}, {3381, 3382},
    {3475, 3475}, {3483, 3483}, {3486, 3486}, {3488, 3488}, {3513, 3514}, {3534, 3537}, {3541, 3541}, {3550, 3550}, {3552, 3553}, {3560, 3560}, {3584, 3584},
    {3593, 3593}, {3614, 3614}, {3962, 3962}, {3998, 4002}, {4022, 4022}, {4027, 4027}, {4077, 4077}, {4079, 4079}, {4082, 4083}, {4087, 4088}, {4097, 4097},
    {4102, 4102}, {4104, 4104}, {4106, 4106}, {4108, 4108}, {4110, 4110}, {4112, 4116}, {4118, 4119}, {4121, 4121}, {4124, 4124}, {4126, 4126}, {4128, 4128},
    {4133, 4133}, {4135, 4135}, {4139, 4140}, {4315, 4315}};
constexpr ClipRange kBehindLeg[] = {
    {828, 828}, {831, 831}, {992, 992}, {995, 995}, {1002, 1002}, {1004, 1004}, {1023, 1023}, {1158, 1158}, {1160, 1160}, {1163, 1163}, {1165, 1165},
    {1231, 1232}};
constexpr int32_t kFeintsOnly[2] = {1144, 1149};  // kind 4 of 0x14081E660

// 0x142132000. The game sorts with its own quicksort (0x141E53540), which leaves rows of equal score in another order than a stable one would.
struct Entry { int32_t row; float score; };
bool behind(const Entry& a, const Entry& b) { return a.score > b.score; }
void sort_by_score(Entry* first, int32_t count) {
  while (count > 1) {
    int32_t low = 0, high = count - 1, middle = count >> 1;
    const auto not_behind = [&](int32_t a, int32_t b) { return !behind(first[a], first[b]); };
    for (;;) {
      if (not_behind(low, middle))
        while (low < middle && not_behind(low, middle)) ++low;
      if (not_behind(middle, high))
        while (middle < high && not_behind(middle, high)) --high;
      if (high <= low) break;
      const int32_t pivot = middle;
      if (low == pivot) middle = high;
      else if (high == pivot) middle = low;
      std::swap(first[low], first[high]);
    }
    if (middle > 1) sort_by_score(first, middle);
    if (middle + 2 >= count) return;
    first += middle + 1, count -= middle + 1;
  }
}
}  // namespace

float stance_angle(TableStance stance) {
  static constexpr float kAngles[13] = {0, 0, 0, 0, 45, 90, 135, 180, 0, -45, -90, -135, -180};
  return stance >= 0 && stance < 13 ? kAngles[stance] : 0.0f;
}
TableStance stance_for(float turn) {
  static constexpr float kBorders[11] = {-180, -157.5f, -112.5f, -67.5f, -22.5f, 0, 22.5f, 67.5f, 112.5f, 157.5f, 180};
  static constexpr TableStance kStances[10] = {7, 11, 10, 9, 3, 3, 4, 5, 6, 7};  // straight on and backwards have one side only
  for (size_t i = 0; i < 10; ++i)
    if (kBorders[i] <= turn && turn <= kBorders[i + 1]) return kStances[i];
  return 3;
}
TableStance mirrored_stance(TableStance stance) { return stance < 3 ? stance : stance >= 8 ? stance - 5 : stance + 5; }
int32_t sector_for(float turn) {
  if (std::fabs(turn) > 180.0f) turn = turn - (turn >= 0.0f ? 1.0f : -1.0f) * 360.0f;
  const auto border = [](int32_t i) { return i == 0 ? -180.0f : i == 9 ? 0.0f : i == 18 ? 180.0f : (static_cast<float>(i < 9 ? i : i - 1) - 0.5f) * 22.5f - 180.0f; };
  for (int32_t i = 0; i < 18; ++i)
    if (border(i) <= turn && turn <= border(i + 1)) return i;
  return 9;
}
bool plays_with_sole(int32_t clip) { return within(kSole, clip); }
bool reaches_far(int32_t clip) { return within(kFar, clip); }
bool plays_behind_leg(int32_t clip) { return within(kBehindLeg, clip); }

// The ball runs away from him, or he goes another way than the ball: he has to get to it first.
bool TableRules::near_ball(float off_ball) const {
  if (off_ball < 20.0f) return false;
  if (!w.slides) return in_action() && (m.wish.kind == 4 || w.kind != 4 ? m.to != 0 && off_ball >= 35.0f : true);
  const float own = kmh(), ball = ball_kmh_now();
  const float to_ball = math::wrapped_degrees(t.ball_to_him + 180.0f);
  const bool his = has_ball() || angle(to_ball, ball_way()) <= 90.0f;
  if (his && ball > 17.6f && ball > own + 4.0f) return true;
  if (ball <= 12.65f) return false;
  if (t.ball_distance >= 0.6f) {
    // An opponent about where the two will meet.
    const Vec3 then = ball_in(clip_frames(18));
    const float away = level(p.position, then), room = away * 70.0f / 100.0f + away + 1.0f, reach = std::max(room, 2.4f);
    const Vec3 meeting{(then.x - p.position.x) * 30.0f / 100.0f + p.position.x, 0.0f, (then.z - p.position.z) * 30.0f / 100.0f + p.position.z};
    const size_t others = s.around.player < 11 ? 11 : 0;
    for (size_t i = others; i < others + 11; ++i) {
      const Vec3& place = s.around.players[i].position;
      if (level_squared(meeting, place) > reach * reach) continue;
      const Vec3 off = math::turned(place - meeting, to_ball * -1.0f);
      if (room > std::fabs(off.z) && room > std::fabs(off.x)) return true;
    }
  }
  return his && ball > own + 0.5f && own < 11.0f;
}

// His direction when a clip of this row begins, so that it leads him where he wants.
float TableRules::facing_for(const DribbleClip& row, bool mirrored, float turn, float way) const {
  const float start = (mirrored ? -1.0f : 1.0f) * row.added_turn + p.facing;
  float facing = w.kind != 0 ? start + turn_between(way, w.way) : start + turn_between(start + turn, w.facing);
  if (row.touch != 0) {
    const float body = animation.info.touches.at(row.clip, row.touch - 1u).body_angle;
    facing = facing + (row.mirrored != mirrored ? -body : body);
  }
  return facing;
}

int32_t TableRules::add_rows(RowList& list, const RowKey& key) {
  // Stances of the other side stand in the table as the mirrored ones.
  TableStance from = key.from, to = key.to;
  int32_t sector = key.sector;
  Foot foot = key.foot;
  list.mirrored = from >= 8;
  if (list.mirrored) {
    from -= 5, to = mirrored_stance(to), sector = 17 - sector;
    foot = foot == Foot::one ? Foot::other : foot == Foot::other ? Foot::one : foot;
  }
  if (to == 7 || to == 12) to = foot == Foot::one ? 7 : foot == Foot::other ? 12 : to;

  std::array<std::span<const DribbleClip>, 4> groups;
  size_t count = 0;
  const auto look_up = [&](int32_t side) {
    for (const bool other : {false, true}) {
      if (foot == (other ? Foot::one : Foot::other)) continue;
      const auto group = animation.dribbles.group(from, to, other, side);
      if (!group.empty() && list.groups + static_cast<int32_t>(count) < list.most_groups) groups[count++] = group;
    }
  };
  look_up(sector);
  if (one_of(sector, {0, 8, 9, 17})) look_up(17 - sector);
  if (count == 0) return 0;

  Filter f = filter_for(key, column_angle(key.sector) + p.facing, list.mirrored);
  std::array<Entry, 100> scored;
  scored.fill({-1, 100000.0f});
  int32_t found = 0;
  const DribbleClip* all = animation.dribbles.all().data();
  for (size_t g = 0; g < count; ++g)
    for (const bool same_stance : {true, false})
      for (const DribbleClip& row : groups[g]) {
        if (found >= 100) break;
        if (((list.mirrored ? mirrored_stance(row.from) : row.from) == key.from) != same_stance) continue;
        if (const std::optional<float> v = score(f, row, same_stance)) scored[static_cast<size_t>(found++)] = {static_cast<int32_t>(&row - all), *v};
      }
  if (found >= 2) sort_by_score(scored.data(), 100);

  int32_t taken = 0;
  const DribbleClip* before = nullptr;
  for (int32_t i = 0; i < found && taken < 10; ++i) {
    const DribbleClip& row = all[scored[static_cast<size_t>(i)].row];
    if (key.to != 0 && !starts(row.pace) && f.nearest_ball >= 0.0f && row.ball_ahead - f.nearest_ball > 0.1f) continue;
    if (w.slides && row.to == 0 && row.word_5 < 0.0f && taken >= 2) continue;
    if (before != nullptr && before->clip == row.clip && before->mirrored == row.mirrored && angle(before->added_turn, row.added_turn) <= 0.00000011920929f) continue;
    list.rows[static_cast<size_t>(list.count++)] = scored[static_cast<size_t>(i)].row;
    ++taken, before = &row;
  }
  if (taken != 0) list.groups += static_cast<int32_t>(count);
  return taken;
}

TableRules::Filter TableRules::filter_for(const RowKey& key, float way, bool mirrored) const {
  Filter f{.key = key, .way = way, .mirrored = mirrored};
  f.kmh = kmh(), f.ball_kmh = ball_kmh_now(), f.ball_way = ball_way(), f.to_line = s.around.to_line;
  const float goes = std::fmod(stance_angle(key.from) + p.facing, 360.0f);
  f.turn_of_way = turn_between(goes, w.way), f.off_ball = turn_between(f.ball_way, w.way);
  f.backwards_now = backwards(key.from), f.backwards_after = backwards(key.to);
  if (!f.backwards_now) {
    if (in_action()) f.backwards_now = backwards(m.to);
    // The original takes the angle between two directions for a direction here; kept.
    else if (std::fabs(turn_between(f.off_ball, p.facing)) >= 135.0f && std::fabs(turn_between(f.off_ball, goes)) <= 20.0f) f.backwards_now = true;
  }

  // Rows out of standing: `may_start` when he may as well stand, `may_go_over` when a rule makes one of them fit a player who moves.
  bool from_start = false, over = false;
  if (key.from == 0) from_start = key.asked_from != 0;
  else if (key.to == 0 && key.asked_to != 0) (std::fabs(f.off_ball) > 20.0f ? from_start : over) = true;
  const bool started = starts(m.pace), second = plays_step_2();
  bool about_to = false;
  if (in_action()) {
    if (m.way_was_cut && w.faces) about_to = true;
    else if (std::fabs(turn_between(t.asked_way, w.way)) > 15.0f) about_to = false;
    else if (started) about_to = share_played() > 0.8f;
    else about_to = m.wish.kind != 0 && m.to == 0;
  }
  if (w.kind != 0) {
    if (in_action()) {
      if (played() <= touch_frame(p.clip, m.touch)) {
        if (!second && started) from_start = true;
        if (key.from != 0 && key.to == 0) over = true;
      } else if (!second && stops(m.pace) && std::fabs(turn_between(p.facing, math::direction_degrees(last_step()))) >= 80.0f) {
        from_start = true;
      }
      if (std::fabs(stance_angle(key.from)) >= 120.0f) over = true;
    }
    if (f.backwards_now) {
      if (key.to == 0) over = true;
    } else {
      if (in_action() && f.kmh > 11.0f && started) over = true;
      else if (f.kmh >= 6.0f || about_to) { if (w.slides && f.kmh < 13.200001f) over = true; }
      else from_start = true;
      if (!along(key.from) && key.to == 0 && std::fabs(column_angle(key.sector)) >= 100.0f) over = true;
    }
  }
  if (in_action() && m.step != TableStep::following && m.keeps_facing && m.from == 0 && !started && m.wish.kind != 0) from_start = over = false;
  f.may_start = from_start, f.may_go_over = over;

  f.moves_ahead = std::fabs(side_of_steps()) <= 15.0f;
  f.feints = m.feints || w.feints;
  if (std::fabs(f.off_ball) <= (in_action() && m.keeps_facing && m.to != 0 ? 30.0f : 12.5f)) {
    if (key.from == key.to) f.keeps_way = true;
    else if (in_action() && m.keeps_facing) f.keeps_way = (m.to != 0) == (key.to != 0);
  }
  f.against_ball = w.kind != 0 && std::fabs(f.off_ball) >= 160.0f;
  f.other_end = (key.to != 0) != (key.asked_to != 0);
  f.far = key.far;
  return f;
}

// How well a row fits, the less the better; nothing when it does not. 0x1407F7370 puts all of this into one loop.
std::optional<float> TableRules::score(Filter& f, const DribbleClip& row, bool same_stance) const {
  const RowKey& key = f.key;
  const bool mirrored = row.mirrored != f.mirrored, start = starts(row.pace), feint = row.use == DribbleClip::feint;
  const int32_t clip = row.clip, touches = static_cast<int32_t>(animation.info.touches.of(clip).size());
  if (w.slides && !f.backwards_after && row.touch != 0 && row.touch != touches - 1) return {};

  const float turn = turn_angle(clip, mirrored), added = std::fabs(row.added_turn);
  const TableStance row_from = f.mirrored ? mirrored_stance(row.from) : row.from;
  // He keeps his facing and stands from the start as he is to stand in the end.
  const bool stands_so = row.keeps_facing && row_from == key.to, goes_back = backwards(row.to);
  const bool turns_itself = !row.keeps_facing && (std::fabs(turn) > 5.0f || row.from != row.to);
  bool stop = stops(row.pace);
  if (key.from == key.to && key.from == 0 && (row.from != 0 || row.to != 0)) return {};
  if (f.against_ball && stands_so) return {};

  const float facing = facing_for(row, f.mirrored, turn, f.way);
  const float off_facing = std::fabs(turn_between(p.facing, facing));
  if (row.keeps_facing) {
    if (along(key.from) && key.to != 0 && added > 30.0f) return {};
    if (added > 50.0f) return {};
    if (stands_so && off_facing >= 50.0f && (plays_step_2() || f.kmh >= 14.4f)) return {};
  } else if (added > 50.0f && key.from == 0 && row.from != 0) {
    return {};
  }
  if (goes_back && std::fabs(f.turn_of_way) >= 120.0f && f.ball_kmh >= 14.25f) return {};
  const float own_added = f.mirrored ? row.added_turn * -1.0f : row.added_turn;
  if (std::fabs(own_added + turn) >= 240.0f) return {};
  if (key.left >= 0) {
    if (row_from != m.from && !(stops(m.pace) && w.kind != 0) && (m.to == 0 || key.to != 0) && (row.from != 0 || key.from == 0 || w.kind != 4)) return {};
    if (key.left <= frames(12.0f) && added >= 35.0f) return {};
  }
  if (added >= 25.0f && key.from == 0 && key.to == 0) return {};
  if (added >= 60.0f && start) return {};
  if (added < 5.0f && !start && std::fabs(stance_angle(key.from)) >= 80.0f && row.from == 0) return {};
  const float ends = std::fmod(facing + turn, 360.0f), off_end = std::fabs(turn_between(w.facing, ends));
  if (w.kind == 0 && off_end >= 60.0f) return {};

  // His pace and what the row is made for.
  bool slow_trap = false;
  if (row.pace == DribbleClip::stands) {
    if (w.kind != 0 || row.use != DribbleClip::trap || f.kmh >= 7.7f) return {};
    slow_trap = stop = true;
  }
  if (feint && !(f.feints && row.touch == touches - 1 && added < 30.0f)) return {};
  if (row.use == DribbleClip::trap && !slow_trap) return {};
  const bool sprint = one_of(row.pace, {DribbleClip::starts_sprint, DribbleClip::into_sprint, DribbleClip::sprints_on}) || one_of(clip, {571, 614, 617, 636, 750, 780, 822, 825, 4129});
  if (off_facing >= 100.0f) return {};
  if (!f.feints || !feint) {
    if (w.kind == 4) {
      if (row.keeps_facing && added > 0.00000011920929f) return {};
      if (sprint ? row.pace == DribbleClip::sprints_on && f.kmh < 16.036f : std::fabs(f.turn_of_way) <= 80.0f && !f.backwards_now) return {};
    } else if (sprint) {
      return {};
    }
  }
  if ((w.kind == 0) != stop) return {};
  if (w.kind == 0 && !has_ball() && f.kmh < 8.0f && row.pace != DribbleClip::stands) return {};

  const bool sole = plays_with_sole(clip);
  if (!f.backwards_after || !goes_back) {
    if (f.may_start) {
      if (!stands_so || key.from == 0 || row.from == 0) {
        if ((!start && clip != 4085) || added >= (f.backwards_after ? 100.0f : 50.0f)) return {};
        if (sole && !f.backwards_after && !f.far && std::fabs(column_angle(key.sector)) <= 120.0f) return {};
      }
    } else if (start) {
      if (!f.may_go_over) return {};
    } else if (!backwards(key.from) && backwards(row.from)) {
      return {};
    }
  }
  if ((reaches_far(clip) && !f.far) || within(kNotListed, clip)) return {};
  if (clip >= kFeintsOnly[0] && clip <= kFeintsOnly[1] && !f.feints) return {};
  if (f.feints && clip >= 1150 && clip <= 1152 && !(t.crosses_over && !one_of(m.trick, {5, 24}))) return {};  // 0x14081F790
  if (!stop && !w.slides && !f.backwards_after && (row.keeps_facing || std::fabs(turn) <= 5.0f) && std::fabs(f.off_ball) <= 20.0f && sole) return {};
  switch (clip) {
    case 547: case 739: case 761: case 850: case 4119:
      if (w.slides && (has_ball() || !start)) return {};
      break;
    case 609: case 630: case 642:
      if (!f.far) return {};
      break;
    case 647: case 648: case 758: case 759: case 847: case 848: case 4087: case 4127:
      if (!w.slides) return {};
      break;
    case 778: case 782: case 783:
      if (added >= 15.0f) return {};
      break;
    case 859:
      if (!w.by_skill) return {};
      break;
    case 4080: case 4084: case 4085: case 4086:
      if (!(clip == 4080 && w.slides) && added >= 30.0f) return {};
      break;
    case 4120:
      if (!w.slides || ball_in(1).y >= 0.5f) return {};
      break;
    default: break;
  }

  // How far the row's own turn may go.
  float most = goes_back ? 100.0f : 80.0f;
  if (!goes_back) {
    if (f.backwards_now && key.to == 0) {
      if (!start) return {};
      most = 50.0f;
    } else if (key.from == 0 && (row.from == 0 || row.keeps_facing)) {
      most = 50.0f;
    }
  }
  if (w.kind == 0) {
    if (row.pace == DribbleClip::stops_sprint && f.kmh < 19.6f) return {};
    if (key.from == 0 && row.from != 0) return {};
  }
  if (stands_so && (!f.backwards_now || row.to == 0 || std::fabs(f.off_ball) > 60.0f) && w.kind != 0 && !start && key.from == 0 && std::fabs(f.turn_of_way) > 60.0f) return {};
  if (std::fabs(turn) < 5.0f && row.from != 0 && row.to != 0 && row.keeps_facing) {
    const float widest = key.from != 0 && key.to != 0 ? 180.0f : w.slides ? 35.0f : 60.0f;
    if (std::fabs(f.off_ball) > widest) return {};
  }
  if (added >= most && !stands_so) return {};
  if (key.from != 0 && key.to == 0 && stands_so && !start) return {};
  if (!key.any_end && key.to != 0 && off_end >= 65.0f && !f.keeps_way) return {};
  if (w.kind != 0 && in_action() && (key.to == 0) != (row.number / 1000 % 100 == 0) && !turns_itself) return {};
  if (f.keeps_way && (!goes_back || std::fabs(f.turn_of_way) < 20.0f) && m.to == 0 && row.from != row.to) return {};
  if (std::fabs(turn) <= 5.0f && w.slides && (turns_itself || std::fabs(f.off_ball) >= 30.0f) && f.kmh <= 12.8f && !start && row.keeps_facing) return {};
  if (clip != 4085 && std::fabs(180.0f - std::fabs(turn)) <= 0.00000011920929f) {
    // Right around: to the side of the goal, or of the ball that is not his.
    float side = turn_between(p.facing, f.to_line);
    if (!has_ball())
      if (const float to_ball = turn_between(p.facing, math::wrapped_degrees(t.ball_to_him + 180.0f)); std::fabs(to_ball) >= 10.0f) side = to_ball;
    if ((turn >= 0.0f) != (side >= 0.0f)) return {};
  }

  // The first part of the score: how far the ball then is from where the clip has him.
  const Vec3 goes = math::turned(clip_way(animation, clip, mirrored, row.touch, body()), math::wrapped_degrees(facing));
  const Vec3 ball = ball_in(touch_frame(clip, row.touch));
  float v = level({goes.x + p.position.x, 0.0f, goes.z + p.position.z}, ball);
  if (key.to != 0 && key.from == key.to && (!stands_so || row.touch != 0)) v = v + 1.5f;
  if (w.kind == 4 && row.pace == DribbleClip::sprints_on) { if (f.may_start) v = v + 0.4f; }
  else if (w.kind == 4 && row.pace != DribbleClip::starts_sprint && row.pace != DribbleClip::into_sprint) v = v + 5.0f;
  if (!same_stance) {
    v = v + 0.15f;
    if (row.from != key.from) v = v + 0.2f;
  }
  if (f.kmh <= 11.0f && std::fabs(turn) <= 5.0f && w.slides && one_of(row.pace, {DribbleClip::runs_on, DribbleClip::sprints_on})) v = v + 5.0f;
  if (f.feints) {
    if (!feint) v = v + 10.0f;
    else if (touches > 2 && touches != row.touch + 1) v = v + 6.0f;
  }
  v = v + (added + added) / 22.5f;
  if (!f.may_start && start) {
    if (f.may_go_over) v = v + 3.0f;
    if (f.kmh >= 8.8f && std::fabs(f.off_ball) >= 120.0f) v = v + 3.0f;
  }
  if ((key.from == 5 || key.from == 10) && !f.backwards_after && std::fabs(f.turn_of_way) >= 110.0f && !within(kBehindLeg, clip)) v = v + 4.0f;
  if (w.slides) {
    v = v - row.word_5 * 10.0f;
    if (row.word_5 < 0.0f) v = v + 10.0f;
  } else if (f.other_end) {
    v = v + row.word_5 * 10.0f;
  }
  if (clip == 525) { if (w.slides) v = v + -0.5f; }
  else if (clip == 4123 && f.kmh <= 13.200001f) v = v + 3.0f;
  if (std::fabs(turn) >= 120.0f && row.from == row.to && row.from == 0 && (turn_between(p.facing, w.facing) >= 0.0f) != (turn >= 0.0f)) v = v + 2.0f;
  if (f.feints && in_other(18) && t.skill_leads_on) {
    const uint8_t own = animation.info.touches.at(clip, row.touch).part, part = mirrored ? anim::mirrored_part(own) : own;
    if ((t.touch_part <= 3) == (part < 4 || part > 6)) v = v + 3.0f;
  }
  if (sole) {
    v = v + 1.0f;
    if (!w.slides && key.to != 0 && !f.backwards_after) v = v + 4.0f;
  }
  if (key.asked_to != 0 && key.to == 0 && !start) v = v + 3.0f;
  if (backwards(row.from) && !backwards(key.from)) v = v + 10.0f;
  if (f.keeps_way) {
    v = v + (row.ball_ahead + row.ball_ahead);
    if (row.ball_ahead >= 0.45f) v = v + 1.25f;
    if (!start) f.nearest_ball = f.nearest_ball >= 0.0f ? std::min(row.ball_ahead, f.nearest_ball) : row.ball_ahead;
  } else if (key.to != 0) {
    if (f.moves_ahead) v = v + row.ball_ahead;
  } else if (key.asked_to != 0) {
    v = v + (row.word_5 + row.word_5);
  }
  return v;
}

int32_t TableRules::find_rows(TableStance from, TableStance to, int32_t sector, float faces_after, Foot foot, int32_t left) {
  first = {}, second = {.most_groups = 1, .second = true};
  const float side = column_angle(sector), turn = turn_between(p.facing, w.way);
  const float off_ball = std::fabs(turn_between(ball_way(), w.way));
  const bool near = near_ball(off_ball) && !(in_action() && reaches_far(animation.dribbles.all()[static_cast<size_t>(m.row)].clip));
  const bool turns_back = to == 7 || to == 12;
  const auto the_other = [](Foot v) { return v == Foot::any ? v : v == Foot::one ? Foot::other : Foot::one; };
  const bool may_swap = foot != Foot::any && left < 0;

  Foot plays = foot;
  if (in_action() && backwards(from) && foot != Foot::any) {
    plays = p.mirrored ? Foot::other : Foot::one;
  } else if (along(to) && (to != 0 || std::fabs(side) < 20.0f)) {
    plays = s.abilities.left_footed ? Foot::other : Foot::one;
    if (to != 0) to = plays == Foot::other ? 8 : 3;
  }
  if (backwards(from) && (to == 3 || to == 8)) to = 0;
  const TableStance starts_as = from == 3 || from == 8 ? 0 : from;
  RowKey key{.from = starts_as, .to = to, .asked_from = starts_as, .asked_to = to, .sector = sector, .any_end = w.slides, .foot = plays, .left = left};
  // Once for this foot and once more for the other one. The foot it ends with is the one the next search begins with.
  const auto by_either_foot = [&] {
    int32_t n = 0;
    for (int tries = 0; tries < 2; ++tries) {
      if (n = add_rows(first, key); n > 0 || key.foot == Foot::any || left >= 0) break;
      key.foot = the_other(key.foot);
    }
    return n;
  };
  const auto with_foot = [&](RowList& list, Foot by) { return key.foot = by, add_rows(list, key); };
  const auto by_foot_or_other = [&](RowList& list) {
    const int32_t n = with_foot(list, foot);
    return n == 0 && may_swap ? with_foot(list, the_other(foot)) : n;
  };

  int32_t count = by_either_foot();
  if (count == 0 && to != 0 && (!backwards(to) || (from == 0 && kmh() <= 6.0f && std::fabs(turn) >= 80.0f))) {
    const bool stays = !(w.slides || other_side(from, to));   // he already stands as he is to stand after it
    if (off_ball > 12.5f ? stays : in_action() && (plays_step_2() ? !m.follows_ball : left < 0)) {
      key.from = to, key.to = to, key.any_end = true;
      count = by_either_foot();
    }
  }

  // Half a turn over the back or over one side.
  bool more = w.slides && to != 0;
  if (std::fabs(side) <= 30.0f && std::fabs(turn_between(math::wrapped_degrees(side + p.facing), w.facing)) <= 60.0f) more = false;
  const bool wide = !(turns_back && count > 0) && std::fabs(stance_angle(to)) >= (has_ball() ? 135.0f : 150.0f);
  const float end = turn_between(w.way, w.facing);
  int32_t half_turns = 0;
  key.from = starts_as, key.any_end = true;
  if (!backwards(from) || turns_back) {
    if (count <= 3 && wide && std::fabs(faces_after) >= 140.0f) {
      key.to = to == 7 || to == 12 ? (end * -1.0f >= 0.0f ? 6 : 11) : to >= 8 ? 12 : 7;
      half_turns = by_foot_or_other(first);
      count += half_turns;
    } else if (backwards(to) && count > 0) {
      half_turns = count;
    }
  }

  // A turn to the side of the way first.
  const bool sideways = from == 5 || from == 10;
  if (!more) {
    if (one_of(from, {0, 3, 5, 8, 10})) {
      if (std::fabs(stance_angle(to)) >= 120.0f && !w.slides && (!sideways || std::fabs(turn_between(p.facing, w.facing)) < 120.0f)) more = true;
    } else if (std::fabs(end) >= 120.0f && std::fabs(stance_angle(to)) >= 120.0f) {
      more = true;
    }
    if (!more && std::fabs(faces_after) >= 45.0f) more = w.slides || !other_side(to, from);
  }
  if (count <= 3 && more && half_turns == 0 && !one_of(to, {0, 5, 10})) {
    TableStance over = 0;
    if (!w.slides || in_action() || off_ball < 20.0f) {
      over = (starts_as == 5 || starts_as == 10) && end < 150.0f ? starts_as : end > 0.0f ? 10 : 5;
    } else {
      over = turn > 0.0f ? 5 : 10;
      if (std::fabs(turn_between(std::fmod(w.way - stance_angle(over), 360.0f), w.facing)) >= 100.0f && (from != 0 || left > 0)) more = false;
    }
    if (more && w.slides && along(from)) {   // only with the goal he attacks in front of him
      const float to_goal = direction(ball_in(0), {s.around.attack_side * s.around.match.pitch.goal.line, 0.0f, 0.0f});
      if (std::fabs(turn_between(to_goal, std::fmod(w.way - stance_angle(over), 360.0f))) >= 80.0f) more = false;
    }
    if (more && !(backwards(to) && (starts_as == 5 || starts_as == 10) && starts_as == over)) {
      key.to = over, key.any_end = !w.slides;
      count += by_foot_or_other(first);
    }
  }

  // Out of any stance.
  int32_t out_of_any = 0;
  if (count == 0 && from != 0 && to != 0 && from != to) {
    key.from = 0, key.to = to, key.any_end = true;
    count = out_of_any = by_foot_or_other(first);
  }
  int32_t half = 0;
  for (int32_t i = 0; i < count; ++i) {
    const DribbleClip& row = animation.dribbles.all()[static_cast<size_t>(first.rows[static_cast<size_t>(i)])];
    if (!row.keeps_facing && row.from == 0 && row.to != 0 && std::fabs(turn_angle(row.clip, false)) >= 130.0f) ++half;
  }
  const int32_t good = count - half - out_of_any;
  if (good > 1 && !near) return count;
  if (w.kind != 0 && !near && (w.more_ways || (!w.slides && in_action()))) {
    const bool few = w.more_ways && from != 0 ? other_side(to, from) : good <= 0;
    if (!few) return count;
  }

  // The second list: along the way itself, also with clips that reach far.
  key.any_end = false, key.sector = sector_for(turn), key.far = near;
  int32_t alongs = 0;
  if (to != 0) {
    key.from = starts_as, key.to = 0;
    alongs = with_foot(second, foot);   // the original means to try the other foot, too, but asks for the same one again
    count += alongs;
  }
  if (!near ? count != 0 : alongs != 0 || along(from)) return count;
  if (from == 0) return count;
  key.from = key.to = 0;
  return count + by_foot_or_other(second);
}

}  // namespace pes::match
