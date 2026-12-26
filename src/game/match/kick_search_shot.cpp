// The families of the search for kicks through the air, shots and clearances.
#include <algorithm>

#include "match/kick_search.h"
#include "match/player_move_rules.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {

bool KickSearch::lofted() {
  if (k.ball_passes) return false;
  if (k.bend == 3 && !k.ball_moves && fits(31, k.foot, Try::other_pace)) return true;

  // Whether he may take the other foot for a kick that his good one does better.
  bool any_foot = false;
  if (!((k.foot == KickFoot::left && k.turn < -15.0f) || (k.foot == KickFoot::right && k.turn > 15.0f)))
    any_foot = (k.right_footed ? k.turn <= 15.0f : k.turn >= -15.0f) || random.chance(static_cast<int32_t>(static_cast<float>(view.weak_foot_use) / 3.0f * 100.0f + 0.5f));
  const bool into_box = s.action != kShot && in_box(k.aim);
  const bool deep = one_of(static_cast<int32_t>(k.wish), {4, 6, 11});  // with_backspin, less wishes 5 and 8
  const bool strong_allowed = allows(strong()), side_allowed = allows(towards());
  const KickFoot side = towards();
  const bool turns_free = free_turn(60.0f) && side_allowed, side_of_ball = side == only(k.ball_way_side > 0.0f);

  if (!k.in_run && k.length < 10.0f && strong_allowed) {
    if (deep && (!k.ball_moves || way() > 145.0f) && fits(107, strong())) return true;
    if (way() > 145.0f && turn() > 90.0f) {
      int32_t why = 0;
      if (alone(why, [&] { return fits((strong() == KickFoot::right) == (k.turn > 0.0f) ? 58 : 78, strong()); }) || why == kTooSlow) return true;
    }
  }

  if (k.length < 16.0f) {
    if (any_foot && (side_foot_quick() || fits(108, k.foot))) return true;
    if (turns_free && k.ball_moves && (!from_side() || side_of_ball) && fits(37, side)) return true;
    if (view.abilities.has(Skill::ChipShotControl) && deep && fits(38, k.foot)) return true;
    if (fits(36, k.foot) || instep(k.foot, false, true)) return true;
  } else if (k.length <= 24.0f) {
    if (turn() > 90.0f && k.kmh < 22.0f && k.opponent_to_ball < 3.0f && k.foot != (k.turn < 0.0f ? KickFoot::right : KickFoot::left)) {
      KickSearch other(*this);
      other.k.in_run = false;
      if (other.fits(126, k.foot)) return true;
    }
    if (turns_free && k.ball_moves) {
      if (from_side()) {
        if (side_of_ball && fits(35, side)) return true;
      } else if (fits(35, side) || stretches(143, 138, side)) {
        return true;
      }
    }
    bool later = false;
    if (any_foot) {
      const bool curler = view.abilities.has(Skill::OutsideCurler);
      if (!curler || k.length < 20.0f) {
        if (curler && strong_allowed && (((k.wish == KickWish::chip_shot || (deep && into_box)) && fits(106, k.foot)) || fits(108, k.foot))) return true;
        if (k.length < 20.0f) {
          if (!k.weak_foot) later = true;
          else if (side_foot_quick()) return true;
        }
      }
    }
    if (fits(33, k.foot, Try::other_pace) || (later && side_foot_quick())) return true;
  }

  if (k.length <= 24.0f) return false;
  if (!k.ball_moves && side_allowed && !k.in_run && turn() > 120.0f && fits(29, side)) return true;
  if (turn() < 25.0f && strong_allowed && view.abilities.lofted_pass >= 85 && fits(32, strong(), Try::other_pace)) return true;
  if (fits(28, k.foot, Try::other_pace) || fits(66, k.foot, Try::other_pace)) return true;
  if (!turns_free) return false;
  if (!k.ball_moves) return k.in_run && k.kmh > 22.0f && fits(30, side);
  if (from_side()) return k.in_run && side_of_ball && fits(30, side);
  return fits(k.in_run ? 30 : 29, side);
}

bool KickSearch::pressed_lofted() {
  int32_t pressure = pressed();
  if (pressure == 0) {
    if (k.wish != KickWish::through_air || !KickRules(k, p, view, random).runs_offside(k.receiver)) return false;
    pressure = 1;
  }
  if (k.length < 15.0f) {
    if (fits(129, k.foot, Try::other_pace) || (k.kmh < 19.0f && fits(126, k.foot)) || fits(125, k.foot)) return true;
    if ((pressure >= 2 || turn() > 150.0f) && (fits(132, k.foot, Try::other_pace) || fits(133, k.foot, Try::other_pace))) return true;
  }
  if (k.length > 12.0f && k.length < 22.0f && fits(123, k.foot, Try::other_pace)) return true;
  return k.length > 14.0f && pressure >= 2 && fits(121, k.foot, Try::other_pace);
}

bool KickSearch::turning_lofted() {
  if (k.ball_passes) return false;
  const bool pressure = (k.ball_moves && k.ball_kmh_relative > 25.0f && k.ball_kmh_relative > k.kmh) || pressed() != 0;
  if (!pressure || (k.ball_moves && k.turn * k.ball_way_side != 0.0f && turn() > way())) return false;
  return k.length < 15.0f && fits(144, foot_at_ball(), Try::other_pace);
}

bool KickSearch::stretched_lofted() {
  const bool runs_away = k.ball_moves && k.ball_kmh_relative > (k.in_run ? 25.0f : 35.0f) && k.ball_kmh_relative > k.kmh && way() < 150.0f && !found.keeps_up;
  const int32_t pressure = runs_away ? 2 : pressed();
  if (pressure == 0 && found.keeps_up) return false;
  KickSearch other(*this);
  other.k.in_run = forward_kmh() > 5.0f;
  KickFoot foot = k.foot;
  if (k.ball_moves && way() <= 135.0f) {
    foot = only(k.ball_way_side <= 0.0f);
    if (!allows(foot)) return false;
  }
  if (k.length < 15.0f && other.fits(139, foot)) return true;
  return k.length > 14.0f && (k.pushed || pressure >= (k.ball_moves ? 1 : 2)) && other.fits(137, foot);
}

bool KickSearch::clearance() {
  if (k.ignores_opponents && (fits(127, k.foot, Try::other_pace) || fits(121, k.foot, Try::other_pace))) return true;
  if ((k.opponent_to_ball < 1.7f || k.others_touch_in < frames(20.0f)) &&
      (fits(108, k.foot, Try::other_pace) || fits(132, k.foot, Try::other_pace) || fits(133, k.foot, Try::other_pace)))
    return true;

  // The kick by the speed at which the ball will come. What has been tried decides what is left for the end.
  enum class Tried : uint8_t { quick, instep, far } tried = Tried::far;
  const Vec3 off = s.ball.step(frames(18.0f) + 1, rate()) - last_step;
  const float comes = kmh(std::sqrt(off.x * off.x + off.y * off.y + off.z * off.z));
  if ((static_cast<int32_t>(since_touch()) < whole_rate() / 2 && s.match.touch_kind == 5) || comes > 70.0f) {
    if (short_kick(k.foot, true)) return true;
    tried = Tried::quick;
  } else if (comes <= 50.0f) {
    if (comes > 35.0f || k.opponent_distance < 2.0f || k.opponent_to_ball < 2.5f) {
      if (fits(39, k.foot, Try::other_pace) || fits(46, k.foot, Try::other_pace)) return true;
    } else if (fits(65, k.foot, Try::other_pace)) {
      return true;
    }
  } else {
    if (instep(k.foot, false, false) || (found.reason == kTooFast && short_kick(k.foot, true))) return true;
    tried = Tried::instep;
  }
  const auto touches = s.animation.info.touches.of(p.clip);
  if (s.action == 7 && !touches.empty() && s.clip_frames < anim::match_frames(touches[0].frame, 1.0f, rate()) && (k.ball_kmh_at_touch > 40.0f || k.opponent_to_ball < 2.0f)) {
    if (short_kick(k.foot, true)) return true;
    tried = Tried::quick;
  }

  const int32_t pressure = ball_shoots_past() ? 2 : pressed();
  if (pressure > 0) {
    if (k.kmh < 16.0f && fits(124, k.foot)) return true;
    if (tried != Tried::far ? fits(129, k.foot, Try::other_pace) : fits(125, k.foot)) return true;
    if (k.kmh >= 22.0f && k.opponent_to_ball > 4.0f && fits(123, k.foot)) return true;
    if (pressure >= 2 && (fits(121, k.foot, Try::other_pace) || fits(127, k.foot, Try::other_pace) || (turn() < 60.0f && fits(130, k.foot, Try::other_pace)))) return true;
  }
  if (fits(137, k.foot)) return true;
  if (tried == Tried::instep && (fits(144, foot_at_ball(), Try::other_pace) || fits(145, foot_at_ball(), Try::other_pace))) return true;
  if (tried == Tried::quick && fits(147, foot_at_ball(), Try::other_pace)) return true;
  return (pressure >= 2 || k.ball_moves) && (acrobatic_clearance() || heel());
}

bool KickSearch::acrobatic_clearance() {
  if (!view.abilities.has(Skill::AcrobaticClear)) return false;
  if (turn() > 100.0f && (k.ball_kmh_relative_at_touch <= 25.0f || std::fabs(math::turn(math::direction_degrees(s.ball.step(1, rate())), k.direction)) >= 100.0f) &&
      (fits(67, k.foot, Try::both) || fits(68, k.foot, Try::both)))
    return true;
  if (standing_free() && turn() < 30.0f && k.ball_kmh_at_touch > 65.0f && fits(131, k.foot, Try::both)) return true;
  return view.abilities.has(Skill::HeelTrick) && fits(134, k.foot);
}

bool KickSearch::acrobatic_shot() {
  if (std::fabs(k.to_ball_side) > 157.5f && way() < 22.5f && turn() < 90.0f) return false;
  const float metres = std::sqrt(view.goal_squared);
  const bool acrobatic = view.abilities.has(Skill::AcrobaticFinishing);
  const bool across = way() >= 80.0f || std::fabs(math::turn(k.ball_way, k.direction)) >= 90.0f;
  const bool overhead = across && (metres >= 15.0f || turn() >= (acrobatic ? 90.0f : 120.0f));
  if (overhead && metres < (turn() <= 80.0f ? 20.0f : 45.0f) && fits(67, k.foot, Try::both)) return true;
  if (metres < 45.0f && fits(68, k.foot, Try::both)) return true;
  if (!(k.shot_kmh < 65.0f)) return false;
  if (view.abilities.has(Skill::HeelTrick)) {
    if (!acrobatic) return false;
    if (fits(134, k.foot, Try::other_pace)) return true;
  }
  return acrobatic && standing_free() && turn() < 30.0f && fits(131, k.foot, Try::both);
}

bool KickSearch::from_far_side() {
  const bool open = k.turn > 15.0f && k.turn < 50.0f ? k.foot != KickFoot::right && !k.right_footed : k.turn < -15.0f && k.turn > -50.0f && k.foot != KickFoot::left && k.right_footed;
  return open && fits(99, k.foot, Try::other_pace);
}

// To the corner that he does not look at.
bool KickSearch::no_look_shot() {
  if (k.ball_moves || !view.abilities.has(Skill::NoLookPass) || !on_pitch(view.other_keeper)) return false;
  const float to = direction(p.position, k.aim);
  for (const MoveOpponent& o : s.opponents) {
    if (!on_pitch(o.player) || o.player == view.other_keeper) continue;
    if (o.distance_squared > ((k.distance * k.distance) * 1.1f) * 1.1f) break;
    if (o.distance_squared < 16.0f || std::fabs(math::turn(to, math::wrapped_degrees(o.way))) < 45.0f) return false;
  }
  if (turn() >= 60.0f || std::fabs(k.aim.z) <= s.match.pitch.goal.half_width * 0.5f) return false;
  const Vec3& keeper = s.players[static_cast<size_t>(view.other_keeper)].position;
  const float ahead = seen_by(p, keeper, 0.0f, rate()).z;
  if (ahead <= 5.0f || ahead >= 12.0f) return false;
  const Vec3 goal{(k.aim.x >= 0.0f ? 1.0f : -1.0f) * s.match.pitch.goal.line, 0.0f, 0.0f};
  const bool left = math::turn(direction(p.position, keeper), to) <= 0.0f;
  return left == (math::turn(direction(p.position, goal), to) <= 0.0f) && left == (math::turn(math::wrapped_degrees(90.0f * attacks()), p.facing) >= 0.0f) && fits(110, only(left), Try::other_pace);
}

// Round the goalkeeper into a corner.
bool KickSearch::controlled_shot() {
  if (k.ball_passes) return false;
  if (bends_in()) {
    constexpr float kGoalLine = 52.6f;  // the original's own number here, not the pitch's
    const bool left = math::turn(direction(p.position, {k.aim.x > 0.0f ? kGoalLine : -kGoalLine, 0.0f, 0.0f}), direction(p.position, k.aim)) > 0.0f;
    const bool any_foot = !in_kick() && view.weak_foot_use == 3;
    if (view.abilities.has(Skill::OutsideCurler) && left == k.right_footed && k.shot_kmh < 85.0f && (any_foot || allows(strong())) && fits(k.shot_kmh <= 70.0f ? 104 : 103, strong(), Try::other_pace)) return true;
    const bool turned_away = left == k.right_footed && (left ? k.turn > 20.0f : k.turn < -20.0f);
    if ((any_foot || allows(only(left))) && !turned_away) {
      if (view.abilities.has(Skill::LongRangeDrive) && k.shot_kmh > 88.0f && fits(101, only(left), Try::other_pace)) return true;
      if (fits(k.shot_kmh <= 70.0f ? 102 : 100, only(left), Try::other_pace)) return true;
    }
    if ((found.reason == kTooSlow || found.reason == kSidewaysTooSlow) && !k.ball_moves) return false;
  }
  if (no_look_shot()) return true;
  if (k.shot_kmh >= 80.0f ? fits(28, k.foot, Try::other_pace) : from_far_side() || fits(97, k.foot, Try::other_pace)) return true;
  return (k.shot_kmh > 77.0f && fits(66, k.foot, Try::other_pace)) || (k.shot_kmh < 82.0f && fits(46, k.foot, Try::other_pace));
}

bool KickSearch::plain_shot() {
  if (k.ball_passes) return false;
  if (!k.runs_up && ((k.opponent_to_ball < 2.0f && std::fabs(k.opponent_turn) > 100.0f && k.in_run) || k.ball_kmh_relative > 40.0f) && fits(137, k.foot)) return true;
  const PitchMeasures& pitch = s.match.pitch;
  const float x = std::fabs(p.position.x);
  if (!k.ball_moves && k.kmh < 5.0f && x > pitch.penalty_area_x - 5.0f && pitch.penalty_area_x + 3.0f > x && pitch.goal_area_half_width > std::fabs(p.position.z) && view.own_tap_in && fits(81, k.foot)) return true;

  const auto placed = [&] { return k.ball_moves && !k.in_run && k.way_free && fits(71, k.foot, Try::other_pace); };
  const auto close = [&] { return k.distance < 7.0f ? side_foot(k.foot, true, true) : side_foot_quick(); };
  const bool under_way = k.opponent_to_ball < 3.0f && k.ball_moves && way() < 100.0f;
  if (k.shot_kmh > 85.0f) {
    if (k.shot_kmh > 105.0f && turn() > 100.0f && k.in_run && fits(73, k.foot)) return true;
    if (fits(65, k.foot, Try::other_pace)) return true;
    if (k.opponent_to_ball > 4.0f && (k.ball_moves || k.kmh > 22.0f) && allows(strong()) && fits(72, strong(), Try::other_pace)) return true;
    return placed();
  }
  if (k.shot_kmh > 70.0f) {
    if (turn() > 100.0f && backwards(false, turn() > 150.0f && k.shot_kmh < 77.0f, !k.ball_moves)) return true;
    if (under_way && k.shot_kmh < 80.0f && close()) return true;
    if (from_far_side() || no_look_shot() || placed()) return true;
    if (fits(k.kmh < 22.0f && random.chance(50) ? 28 : 97, k.foot, Try::other_pace)) return true;
    return fits(k.shot_kmh <= 80.0f ? 46 : 66, k.foot, Try::other_pace);
  }
  if (turn() > 100.0f && backwards(true, turn() > 150.0f, !k.ball_moves)) return true;
  if ((under_way && close()) || from_far_side() || instep(k.foot, true, false)) return true;
  if (!(k.shot_kmh < 55.0f)) return false;
  if (turn() > 100.0f && backwards(true, turn() > 150.0f, !k.ball_moves)) return true;
  return !under_way && side_foot(k.foot, true, true);
}

bool KickSearch::pressed_shot() {
  const bool past = ball_shoots_past();
  const int32_t pressure = past ? 2 : pressed();
  const Try how = past ? Try::both : Try::other_pace;
  if (k.shot_kmh > 85.0f) {
    if (pressure >= 2 && k.ball_moves && fits(121, k.foot, how)) return true;
  } else if (k.shot_kmh <= 70.0f) {
    if (pressure != 0) {
      const auto ahead = [&] { return turn() < 30.0f && k.ball_moves && fits(130, k.foot, how); };
      if (k.shot_kmh <= 55.0f) {
        if ((turn() < 60.0f && fits(130, k.foot, Try::other_pace)) || ahead() || fits(129, k.foot, Try::other_pace)) return true;
      } else {
        if (k.opponent_to_ball < 1.5f && (fits(129, k.foot, Try::other_pace) || ahead())) return true;
        if ((k.kmh < 16.0f && pressure >= 2 && fits(124, k.foot)) || fits(125, k.foot)) return true;
      }
    }
    if (pressure >= 2 && (fits(121, k.foot, how) || fits(127, k.foot, how))) return true;
  } else {
    if (pressure != 0 && ((k.shot_kmh < 75.0f && k.opponent_to_ball < 1.5f && fits(129, k.foot, Try::other_pace)) || (k.kmh < 16.0f && pressure >= 2 && fits(124, k.foot)) || fits(125, k.foot))) return true;
    if (pressure >= 2 && k.ball_moves && (fits(121, k.foot, how) || (turn() < 30.0f && fits(127, k.foot, how)))) return true;
  }
  return k.shot_kmh < 65.0f && turn() > 150.0f && (fits(132, k.foot, how) || fits(133, k.foot, how));
}

bool KickSearch::turning_shot() {
  if (k.ball_passes || (!k.ball_moves && pressed() == 0) || k.shot_kmh > 70.0f) return false;
  return (k.shot_kmh <= 55.0f && fits(147, k.foot, Try::other_pace)) || fits(144, foot_at_ball(), Try::other_pace);
}

bool KickSearch::stretched_shot() {
  const int32_t pressure = pressed();
  if (pressure == 0 && found.keeps_up) return false;
  KickSearch other(*this);
  other.k.in_run = forward_kmh() > (view.pitch->players[static_cast<size_t>(s.player)].gait == 5 ? 7.5f : 5.0f);
  const KickFoot foot = k.ball_moves && way() <= 135.0f ? only(k.ball_way_side <= 0.0f) : k.foot;
  if (!allows(foot)) return heel();
  if ((k.shot_kmh <= 55.0f && other.fits(141, foot)) || (k.shot_kmh <= 70.0f && other.fits(139, foot))) return true;
  return (pressure == 2 && other.fits(137, foot)) || heel();
}

}  // namespace pes::match
