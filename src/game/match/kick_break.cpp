#include "match/kick_break.h"

#include <cmath>

#include "match/action_groups.h"
#include "match/body_height.h"
#include "match/player_move_rules.h"
#include "match/save_order.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {

constexpr int32_t kTrap = 7, kTackle = 13, kSkillMove = 18;   // actions
constexpr int32_t kLimb8 = 8;                              // a joint (the chest)
constexpr int32_t kBallHitHim = 13;                        // MoveMatch::touch_kind
constexpr float kPushedAway = 0.25f, kNearBall = 4.0f;     // square metres
constexpr float kInTheWay = 0.36f, kOnHisLeg = 0.46f;      // metres: how deep the bodies are in each other
constexpr float kRoundFoot = 0.2f, kAhead = 0.3f;          // metres
constexpr float kAtBall = 0.04725052f, kNearHim = 9.0f;    // square metres
constexpr float kNotFarther = 2.5f;                        // times the square of the kicker's distance

class Judge {
 public:
  explicit Judge(const KickBreakSituation& situation)
      : given_(situation), s(situation.around), k(situation.kick), p(situation.motion), o(situation.others), type_(k.type < 0 ? 39 : k.type), height_(k.type < 0 ? 0 : k.height) {}
  KickBreak judge();

 private:
  const KickBreakSituation& given_;
  const MoveSituation& s;
  const KickMemory& k;
  const PlayerMovement& p;
  const KickSpoilers& o;
  const int32_t type_, height_;
  bool gives_up_ = false, misses_ = false;   // what may become of this kick
  bool soon_ = false;                        // he may give it up although his swing has begun

  int32_t frames(float of_60) const { return frames_of(of_60, s.match.rate); }
  int32_t left() const { return given_.touch - s.clip_frames; }
  float size() const { return s.height / 180.0f; }
  int32_t technique() const { return kick_type(type_).technique; }
  int32_t group() const { return kick_type(type_).contact_group; }
  bool header() const { return given_.has_movement && kick_type(k.type).technique <= 1; }
  Vec3 ball_in(int32_t match_frames) const { return s.ball.point(match_frames).position; }

  KickBreak rather_gives_up() const { return gives_up_ ? KickBreak::gives_up : misses_ ? KickBreak::misses : KickBreak::none; }
  KickBreak rather_misses() const { return misses_ ? KickBreak::misses : gives_up_ ? KickBreak::gives_up : KickBreak::none; }
  void see_what_may_become();
  bool ball_has_changed() const;
  bool foot_goes_through(int32_t opponent) const;
  bool leg_is_held() const;
  bool touch_in_jump() const;
  bool is_first(int32_t player) const;
};

void Judge::see_what_may_become() {
  const float body = size();
  misses_ = !header() && technique() != 7 && !(type_ == 73 && height_ >= 2) && !(type_ >= 135 && type_ <= 137) && type_ != 126 && height_ <= 4 && !o.in_the_air &&
            body_part(s.head.y, body) > 5 && body_part(o.pelvis.y, body) > 2;
  if (misses_) gives_up_ = (k.step != step_of(KickWish::clearance) && s.action != kShot) || group() == 0 || technique() == 9;
  else gives_up_ = header() && !o.in_the_air && body < s.head.y && body * 0.5f < o.pelvis.y;
  if (gives_up_) {
    if (group() > 1 || height_ > 4) gives_up_ = soon_ = header();
    else soon_ = frames(2) <= left() && left() <= frames(4);
  }
  misses_ = misses_ && (group() == 1 || group() == 2) && technique() >= 2 && technique() <= 4 && frames(3) <= left() && left() <= frames(7);
}

// Since the kick began somebody else has played the ball, or it has hit somebody.
bool Judge::ball_has_changed() const {
  const auto whole = [&](float seconds) { return static_cast<int32_t>(s.match.rate * seconds + 0.5f); };
  const int32_t since = s.match.frame - s.match.touch_frame;
  return type_ != 148 && type_ != 149 && since > 0 && since <= s.clip_frames + whole(k.run_up_seconds) - whole(k.plan.skipped) && left() > 0 &&
         (s.match.touch_player != s.player || s.match.touch_kind == kBallHitHim);
}

// On the way to the ball his foot meets the feet of an opponent, ahead of him.
bool Judge::foot_goes_through(int32_t opponent) const {
  const auto on_ground = [](const Vec3& at) { return Vec3{at.x, 0, at.z}; };
  const MoveNeighbour& him = s.players[static_cast<size_t>(opponent)];
  const KickSpoiler& his = o.players[static_cast<size_t>(opponent)];
  const auto beside = [&](const Vec3& foot, float aside) {
    Vec3 at = foot + him.step;
    go(at, wrapped_sum(him.facing, aside), kRoundFoot);
    return on_ground(at);
  };
  const std::array<Vec3, 4> round{beside(his.left_foot, 30.0f), beside(his.left_foot, 150.0f), beside(his.right_foot, -150.0f), beside(his.right_foot, -30.0f)};
  const Vec3 ball = on_ground(ball_in(left() + 1)), foot = on_ground(*o.limb_at + (p.position - p.position_before));
  for (size_t i = 0; i < round.size(); ++i) {
    const Vec3 &one = round[i], &next = round[(i + 1) % round.size()];
    if (!cross(ball, foot, one, next)) continue;
    const Vec3 at = plus(ball, *meeting(ball, foot, one, next), foot - ball);
    if (math::turned(at - p.position, p.facing * -1.0f).z > kAhead) return true;
  }
  return false;
}

bool Judge::leg_is_held() const {
  const ContactMemory& met = o.contact;
  return met.pushed != 0 && on_pitch(met.other) && met.depth > kOnHisLeg && (met.legs & (p.mirrored ? 2 : 4)) != 0 && std::abs(left()) <= frames(6) && height_ >= 2 && height_ <= 4 &&
         (group() == 2 || technique() == 4) && std::fabs(math::turn(p.facing, o.to_other)) < 120.0f;
}

bool Judge::touch_in_jump() const {
  const auto frame_of = [&](int32_t of_30) { return anim::match_frames(of_30, 1.0f, s.match.rate); };
  const auto jumps = s.animation.info.jumps.of(p.clip);
  const int32_t touch = frame_of(s.animation.info.touches.at(p.clip).frame);
  return !jumps.empty() && frame_of(jumps[0].from) < touch && touch < frame_of(jumps[0].to);
}

// He plays the ball where it is now, and will do so before the kicker.
bool Judge::is_first(int32_t player) const {
  const size_t i = static_cast<size_t>(player);
  const KickSpoiler& his = o.players[i];
  const int32_t action = s.players[i].action, to_touch = his.touch - his.frame;
  if (player == s.player || his.touch == 0 || to_touch <= 0 || his.too_late || s.kept.squared[i] > s.kept.squared[static_cast<size_t>(s.player)] * kNotFarther) return false;
  const Vec3 ball = ball_in(to_touch + 1);
  const bool tackles = action == kTackle || action == 11 || action == 12;
  if (tackles ? !(level_squared(ball, his.aim) <= kAtBall) : level_squared(ball, p.position) > kNearHim) return false;
  if (s.match.frame - s.match.touch_frame + 1 <= his.frame) return false;   // somebody has touched it since he began
  if (saves_or_picks_up(action)) return to_touch <= left() + 1;
  if (action == kTrap && (std::fabs(math::turn(s.players[i].facing, s.attack_side * 90.0f * -1.0f)) < 90.0f || (his.limb == kLimb8 && touch_in_jump()))) return to_touch + 1 <= left();
  return to_touch + frames(to_touch >= frames(6) ? 10.0f : to_touch >= frames(3) ? 7.0f : 4.0f) <= left();
}

KickBreak Judge::judge() {
  see_what_may_become();
  if (!gives_up_ && !misses_) return KickBreak::none;
  if (misses_ && square(o.contact.carried.z) + square(o.contact.carried.x) >= kPushedAway) return KickBreak::gives_up;
  const ContactMemory& met = o.contact;
  if (ball_has_changed()) return rather_misses();
  if ((misses_ || soon_) && !header() && level_squared(ball_in(1), p.position) < kNearBall && left() >= 0) {
    if (const int32_t opponent = nearest_opponent(s, p.facing, 0, 0, 360, true); on_pitch(opponent) && o.limb_at && foot_goes_through(opponent))
      return (gives_up_ && soon_) || (met.pushed != 0 && on_pitch(met.other) && met.depth > kInTheWay) ? KickBreak::gives_up : KickBreak::misses;
  }
  if (leg_is_held()) return rather_gives_up();
  for (int32_t player = 0; player < static_cast<int32_t>(s.players.size()); ++player) {
    if (o.players[static_cast<size_t>(player)].in_hands) return rather_gives_up();
    if (!is_first(player)) continue;
    const int32_t action = s.players[static_cast<size_t>(player)].action;
    if (s.match.goalkeepers[0] == player || s.match.goalkeepers[1] == player) return action == static_cast<int32_t>(SaveKind::blocks) || action == static_cast<int32_t>(SaveKind::deflects) ? KickBreak::none : rather_gives_up();
    if (!(runs_with_ball(action) || kicks_in_play(action) || action == kTrap || action == kSkillMove || (action >= 11 && action <= 13))) return KickBreak::none;
    return gives_up_ && touch_in_jump() ? KickBreak::gives_up : misses_ ? KickBreak::misses : KickBreak::none;
  }
  return KickBreak::none;
}

}  // namespace

KickBreak kick_break(const KickBreakSituation& situation) { return Judge(situation).judge(); }

}  // namespace pes::match
