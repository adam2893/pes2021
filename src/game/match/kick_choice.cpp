#include "match/kick_choice.h"
#include "match/keeper_kicks.h"

#include <algorithm>
#include <string>

#include "math/angle.h"
#include "math/ramp.h"

namespace pes::match {

namespace {
constexpr int32_t kOwnTouchRecord = 7;
using math::Vec3;

// Without a receiver on the pitch the height is that of player 0, as in the original.
KickSetting solving(const KickScene& s, int32_t receiver) {
  const KickSpeedSetting& speed = s.error.kick.speed;
  const float height = static_cast<float>(s.pitch.players[on_pitch(receiver) ? static_cast<size_t>(receiver) : 0].height) / 100.0f;
  return {speed.path, s.ball, speed.world, height, s.kicker.abilities.has(Skill::LowLoftedPass), s.kicker.abilities.has(Skill::WeightedPass)};
}

// The player plays the ball to where his own movement meets it again.
KickRecord to_next_touch(const KickScene& s) {
  const NextTouch& next = *s.next_touch;
  const Vec3 place = math::turned(next.way, math::wrapped_degrees(math::turn(math::wrapped_degrees(next.turn), s.kicker.facing))) + s.kicker.position;
  const int32_t frames = std::max(1, static_cast<int32_t>(static_cast<float>(next.frames) / next.pace + 0.5f));
  KickRecord record;
  record.contested = true;
  record.kind = kOwnTouchRecord;
  record.receiver = s.player;
  record.note.aim = place;
  if (place.y >= 2.0f * kBallRadius) {
    record.method = KickMethod::BounceInTime;
    record.bounce_frames = frames, record.bounces = 0, record.rising_arrival = true;
  } else {
    record.method = KickMethod::ReachInTime;
    record.rise = 5.0f, record.frames = frames;
  }
  return record;
}

ChosenKick pass_on_ground(const KickScene& s, MatchRandom& random) {
  const KickSpinSetting& kick = s.error.kick;
  switch (s.aim_kind) {
    case kAimThroughPass:
      return {through_pass(s.kicker, {.kick = kick, .pitch = s.pitch, .tuning = s.tuning.through, .ground = s.tuning.ground, .lofted = s.tuning.lofted, .command = s.command,
                                     .kicker = s.player, .by_user = s.error.by_user}, random)};
    case kAimPush: return {{push(s.kicker.position, s.command, kick.speed.world.steps_per_second), s.kicker.with_the_ball}};
    default:
      return {ground_pass(s.kicker, {.kick = kick, .pitch = s.pitch, .goal = s.goal, .tuning = s.tuning.ground, .command = s.command, .kicker = s.player,
                                    .help = {s.error.by_user, s.help_level}, .to_nearest_mate = s.to_nearest_mate, .set_play = s.set_play,
                                    .receiver_distance_squared = s.receiver_distance_squared}, random), true};
  }
}

KickChoice pass_in_air(const KickScene& s, MatchRandom& random) {
  const KickSpinSetting& kick = s.error.kick;
  switch (s.aim_kind) {
    case kAimCross:
    case kAimLowCross: return cross(s.kicker, s.pitch.players[static_cast<size_t>(s.player)].position, kick, s.command, s.tuning.cross, random);
    case kAimClearance: return clearance(s.kicker, kick, s.command, solving(s, s.command.wish.receiver), random);
    default:
      return lofted_pass(s.kicker, {.kick = kick, .pitch = s.pitch, .tuning = s.tuning.lofted, .set_piece = s.set_piece, .command = s.command, .kicker = s.player,
                                    .help = {s.error.by_user, s.help_level}, .least_power = s.least_power, .to_goalkeeper = s.error.to_goalkeeper, .set_play = s.set_play}, random);
  }
}

KickChoice shot(const KickScene& s, MatchRandom& random) {
  const KickSpinSetting& kick = s.error.kick;
  if (s.aim_kind == kAimFreeKick) return {launch_set_piece(s.command, true, s.set_piece), s.kicker.with_the_ball};
  // The original also has a shot at a team mate (0x140818F40). It asks for a receiver in the record before the choice, which is always empty then.
  const ShotSetting setting{.kick = kick, .ball = s.ball, .goal = s.goal, .tuning = s.tuning.shot, .set_piece = s.set_piece, .command = s.command, .style = s.style,
                            .keeper_distance = s.keeper_distance, .distance_to_goal = s.distance_to_goal, .opponents = s.opponents, .may_move_aim = s.may_move_aim,
                            .distance_rule = s.set_play, .keeps_level_speed = s.kicker.state == 4};
  return (s.command.through_air() ? chip_shot : shoot)(s.kicker, setting, random);
}

ChosenKick by_action(const KickScene& s, MatchRandom& random) {
  const Kicker& k = s.kicker;
  const KickCommand& command = s.command;
  const float rate = s.error.kick.speed.world.steps_per_second;
  const auto planned = [&k](const KickRecord& record) { return ChosenKick{{record, k.with_the_ball}}; };
  switch (k.action) {
    case kAirPass:
    case kQuickAirPass: return {pass_in_air(s, random)};
    case kGroundPass:
    case kFreeKickPass:
    case kSecondFreeKickPass:
    case kQuickPass:
    case kCornerPass:
    case kGoalKickPass: return pass_on_ground(s, random);
    case kShot:
    case kQuickShot: return {shot(s, random)};
    case kFreeKickCross:
    case kSecondFreeKickCross:
    case kCorner: return command.power > 0.0f ? planned(launch_set_piece(command, false, s.set_piece)) : ChosenKick{pass_in_air(s, random)};
    case kFreeKickShot:
    case kSecondFreeKickShot:
      return planned(!s.taker_by_user && command.wish.note.aim.y > 0.0f ? free_kick_at_height(command, s.set_piece) : launch_set_piece(command, true, s.set_piece));
    case kKickOff: return planned(kick_off(command));
    case kThrowIn:
    case kLongThrowIn: return planned(throw_in(s.pitch, s.player, command, k.abilities.has(Skill::LongThrow), s.tuning.throw_in, rate));
    case kQuickRestartReady: return planned(keep_still(command, s.error.kick.speed.path.point(0).position));
    case kPenalty: {
      KickRecord record;
      penalty(record, command, k.abilities.kicking_power, s.error.kick.speed.path.point(0).position, s.goal.height, s.tuning.penalty, rate);
      return planned(record);
    }
    case kPunt: return planned(s.from_hands.to_foot ? from_hand_to_foot(s.player, s.from_hands.to_foot->place, s.from_hands.to_foot->frames) : punt(s));
    case kKeeperThrow: return planned(keeper_throw(s));
    case kDropsBall: return planned(drops_ball(s));
    case kGoalKick: return planned(goal_kick(command, s.tuning.goal_kick_own_power, s.set_piece));
    default: throw UnsupportedKick("kick of action " + std::to_string(k.action) + " is not ported");
  }
}
}  // namespace

ChosenKick choose_kick(const KickScene& s, MatchRandom& random) {
  ChosenKick out = s.next_touch ? ChosenKick{{to_next_touch(s), s.kicker.with_the_ball}} : by_action(s, random);
  KickRecord& record = out.kick.record;
  record.touches = true;
  record.aim_kind = s.aim_kind;
  record.action = s.kicker.action;
  if (s.kicker.action == kQuickRestartReady) record.of_action = s.of_action;
  if (s.aim_kind == kAim27 && s.kick_type) record.kick_type = *s.kick_type;
  out.with_left_next = draw_next_foot(s.weak_foot_use, s.kicker.abilities.left_footed, random);
  return out;
}

bool draw_next_foot(uint8_t weak_foot_use, bool left_footed, MatchRandom& random) {
  const float weak = (math::ramp_up(static_cast<float>(weak_foot_use), 0.0f, 3.0f) * 0.5f) * 50.0f;
  return weak > static_cast<float>(random.either_way(50)) ? !left_footed : left_footed;
}

PlayedKick play_kick(const KickScene& s, const KickChoice& choice, const Touch& touch, const LosesBalance& balance, MatchRandom& random) {
  PlayedKick out{choice.record, choice.with_the_ball};
  KickRecord& record = out.record;
  Kick kick = solve_kick(record, solving(s, record.receiver));
  const KickSpeedSetting& speed = s.error.kick.speed;
  switch (s.staged ? 0 : s.kicker.action) {
    case kAirPass:
    case kGroundPass:
    case kShot:
    case kPunt: {
      Kicker kicker = s.kicker;
      kicker.with_the_ball = choice.with_the_ball;
      out.foot = kick_with_foot(kicker, {kick.velocity, kick.spin, record.note.aim, record.no_spin_kind != KickRecord::kUsualSpin}, s.error, touch, balance, random);
      kick = {out.foot->kick.velocity, out.foot->kick.spin};
      if (out.foot->spoiled) {
        if (!out.foot->kick.no_spin) record.no_spin_kind = KickRecord::kUsualSpin;
        record.note.deviation = out.foot->kick.deviation;
      }
      if (out.foot->pass) record.shot_kind = *out.foot->pass;
      out.with_the_ball = out.with_the_ball || out.foot->kick.with_the_ball;
      break;
    }
    case kFreeKickCross:
    case kSecondFreeKickCross:
    case kCorner:
    case kFreeKickShot:
    case kSecondFreeKickShot: {
      const SetPieceTaker& taker = s.set_piece.taker;
      const bool direct = s.kicker.action == kFreeKickShot || s.kicker.action == kSecondFreeKickShot;
      add_set_piece_error(kick.velocity, kick.spin, s.command,
                          {.size = direct ? SetPieceError::Shot : SetPieceError::Cross, .place_kicking = taker.place_kicking, .left_footed = taker.left_footed, .path = speed.path,
                           .constants = s.ball, .world = speed.world, .goal = s.goal}, random);
      break;
    }
    default: break;  // the other restarts go exactly as planned
  }
  record = as_given(record, kick);
  return out;
}

}  // namespace pes::match
