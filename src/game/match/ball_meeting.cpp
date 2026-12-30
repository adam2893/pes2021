#include "match/ball_meeting.h"

#include <algorithm>
#include <cmath>

#include "match/action_groups.h"
#include "match/kick_motion.h"
#include "match/next_play.h"
#include "match/pitch_lines.h"
#include "match/player_move_rules.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {
using math::ramp_down;
using math::ramp_up;

constexpr int32_t kTraps = 7, kCrosses = 14, kSkill = 18;                       // actions
constexpr int32_t kGoesForBall = 5, kWaits = 16, kDelays = 51, kPresses = 52, kPressesAsKeeper = 62;   // works
constexpr int32_t kHighPassTouch = 3, kDribbleTouch = 6, kThrowIn = 2;
constexpr int32_t kFrames = BallPath::kPoints, kLatestStart = 242;
constexpr std::array<float, 5> kHundredMetres{72.0f, 72.0f, 32.7f, 22.5f, 12.9f};   // seconds, at each pace
constexpr bool has_ball(int32_t action) { return runs_with_ball(action) || action == kTraps; }
constexpr bool takes_away(int32_t action) { return (action >= 11 && action <= 13) || saves_or_picks_up(action); }   // 0x140A6E0D0
constexpr bool passed(int32_t touch) { return (touch >= 1 && touch <= 3) || touch == 16; }
// By a man who had no ball, or off somebody who only stood in its way. 0x140A6CE10
constexpr bool stray(int32_t touch, bool owned) { return ((touch == kDribbleTouch || touch == kTraps) && !owned) || (touch >= 9 && touch <= 14); }

// Up to where he can play a ball that comes so, metres. 0x140A4EB80
enum Height { low = 0, lower_half = 1, hip = 2, chest = 3, head = 4, over_head = 5, jump_1 = 6, jump_2 = 7, hands = 8 };
float up_to(const BoardPlayer& o, int32_t height) {
  constexpr std::array<float, 9> kOfHeight{0.3f, 0.6f, 1.15f, 1.46f, 1.8f, 2.135f, 0.0f, 0.0f, 2.36f};
  return height == jump_1 || height == jump_2 ? o.reach() : static_cast<float>(o.height_cm) / 180.0f * kOfHeight[static_cast<size_t>(height)];
}

class Meeting {
 public:
  Meeting(const BallMeetingView& view, RunTimes& runs, int32_t pace) : v_(view), b_(view.board), runs_(runs), pace_(pace), rate_(b_.rate), side_(static_cast<size_t>(side_of(v_.player))), he_(b_.players[static_cast<size_t>(v_.player)]) {}

  BallMeeting result(int32_t not_before) {
    flight_ = way_ = math::direction_degrees(b_.ball.velocity), from_ = b_.ball.point(0).position;
    const bool carried = follows_carrier();
    if (!carried)
      if (const auto own = at_his_touch()) return *own;
    BallMeeting m = search(carried, not_before);
    m.with_opponent = carried, m.sees_skill = sees_skill_, m.how = how_;
    return m;
  }

 private:
  const BoardPlayer& of(int32_t player) const { return b_.players[static_cast<size_t>(player)]; }
  float opponents_way() const { return math::direction_degrees({-v_.attack_side[side_], 0.0f, 0.0f}); }   // up the pitch, for them
  float to_ball() const { return math::wrapped_degrees(direction(b_.ball.point(0).position, he_.place) + 180.0f); }
  Vec3 own_goal() const { return {-v_.attack_side[side_] * b_.pitch.goal.line, 0.0f, 0.0f}; }

  // 0x140677580
  std::optional<BallMeeting> at_his_touch() const {
    if (he_.action == kCrosses || he_.touch == 0 || (on_his_feet(he_.action) && he_.action != kTraps)) return {};
    const int32_t rest = he_.touch - he_.played;
    if (he_.played < he_.touch && v_.since < he_.played) return {};
    if (level(b_.ball.velocity, {}) == 0.0f || rest > static_cast<int32_t>(rate_) || rest <= 0) return {};
    const Vec3& there = b_.ball.point(rest + 1).position;
    if (level(he_.place, there) >= 2.5f) return {};
    return BallMeeting{.found = true, .frames = rest, .place = there};
  }

  // An opponent has the ball: where he takes it, and how fast. 0x140676F40
  bool follows_carrier() {
    if (!is_player(v_.holder) || side_of(v_.holder) == side_of(v_.player)) return false;
    const BoardPlayer& o = of(v_.holder);
    const bool plays_it = has_ball(o.action) || (v_.plays_next == v_.holder && angle(o.facing, opponents_way()) < 65.0f);
    if (o.gait != kGaitStands && plays_it && (!takes_away(o.action) || !stray(v_.touch_kind, is_player(b_.owner))) && o.touch != 0 && o.touch >= o.played) {
      if (!goes_on(o)) return false;
    } else if (o.action == kSkill && level(he_.place, from_) < 5.0f) {
      if (!sees_through(o)) return false;
    } else if (is_open_play_kick(o.action) && level(o.place, from_) < 10.0f && v_.how_before != BallSource::on_its_own) {
      way_ = o.ball_way, how_ = BallSource::kicked_past;
    } else {
      return false;
    }
    const float kmh = kmh_from(std::sqrt((o.expected.y * o.expected.y + o.expected.x * o.expected.x) + o.expected.z * o.expected.z), rate_);
    if (o.touch > o.played) from_ = b_.ball.point(o.touch - o.played).position;
    speed_ = o.gait == kGaitSlows ? 0.0f : per_frame(speed_of(o, kmh), rate_);
    return true;
  }
  float speed_of(const BoardPlayer& o, float kmh) const {
    const int32_t pace = v_.pace == 0 ? 2 : o.touch == 0 && kmh > 20.0f ? 4 : v_.pace;
    float speed = pace == 3 ? 16.0f : pace == 4 ? 20.8f : 11.0f;
    if (speed * 0.5f > kmh) speed = speed + 5.0f;
    if (sees_skill_) speed = 12.75f;
    else if (how_ == BallSource::kicked_past) speed = 16.0f;
    if (o.action != kTraps) return speed;
    const auto touch = static_cast<float>(o.touch);
    return (ramp_up(static_cast<float>(o.played), touch * 0.2f, touch * 0.6f) * 60.0f) * (speed - 1.25f) / 100.0f + 1.25f;
  }

  // From which part of the way to his next touch on one can tell that he goes on with the ball. 0x140679470
  bool goes_on(const BoardPlayer& o) {
    const bool so_far = v_.how_before == BallSource::with_runner;
    if (!(so_far && v_.since > 5)) {
      if (he_.work == kPresses) return false;
      const float own = kmh_from(std::sqrt((he_.expected.x * he_.expected.x + he_.expected.y * he_.expected.y) + he_.expected.z * he_.expected.z), rate_);
      const float ill_paced = own <= 5.0f ? 1.0f : own < 10.0f ? (own - 10.0f) / -5.0f : ramp_up(own, 18.0f, 23.0f);
      int32_t percent = 50;
      if (he_.work == kDelays) {
        int32_t least = 35;
        if (o.gait == 3 || o.gait == 4) least = 35 - static_cast<int32_t>(ramp_up(kmh_from(level(o.expected, {}), rate_), 9.0f, 14.0f) * -10.0f);
        percent = static_cast<int32_t>(static_cast<float>(100 - least) * ramp_up(angle(flight_, o.ball_way), 100.0f, 135.0f)) + least;
      }
      const Vec3& ball = b_.ball.point(0).position;
      const float up = v_.attack_side[side_], off = angle(opponents_way(), o.ball_way);
      if (up * he_.place.x > up * ball.x && off > 87.5f) percent = std::max(percent, 80);
      const float close = ramp_down(level(he_.place, ball), ill_paced * 2.5f + 2.5f, ill_paced * 7.0f + 5.0f);
      percent = static_cast<int32_t>((static_cast<float>(percent) - 100.0f) * -0.2f * ill_paced * close) + percent;
      const float back = ramp_up(off, 115.0f, 135.0f) * 100.0f;
      const float most = !v_.closes_down || angle(o.ball_way, direction(ball, he_.place)) > 80.0f ? 100.0f : 75.0f;
      if (static_cast<float>(percent) < most) percent = static_cast<int32_t>((most - static_cast<float>(percent)) * back / 100.0f + static_cast<float>(percent));
      if (percent * o.touch / 100 > o.played) return false;
    }
    way_ = o.ball_way, how_ = BallSource::with_runner;   // also when he is not followed after all
    if (angle(o.ball_way, flight_) > 30.0f && !so_far && !v_.closes_down) return false;
    return o.gait != 2 && v_.has_way;
  }

  // He sees through a skill move when he already goes to the side that it leads to. 0x140679D00
  bool sees_through(const BoardPlayer& o) {
    if (v_.goes_on <= 0.0f) return false;
    if (v_.skill_shown ? o.played < o.touch - 8 : o.played > o.touch || !v_.skill_turn) return false;
    const float way = v_.skill_shown ? o.ball_way : wrapped_sum(o.facing, *v_.skill_turn), to_him = direction(he_.place, o.place), off = math::turn(to_him, v_.goes_on);
    if (!(std::fabs(off) > 30.0f && std::fabs(off) < 150.0f) || (math::turn(math::wrapped_degrees(to_him), way) >= 0.0f) != (off >= 0.0f)) return false;
    way_ = way, how_ = v_.skill_shown ? BallSource::with_late_skill : BallSource::with_skill;
    return sees_skill_ = true;
  }

  // 0x140678F10; the original also notes how he comes to the ball, which nothing reads
  void prepare() {
    keeps_ball_ = v_.side_has == side_of(v_.player);
    if (he_.work == kGoesForBall) {
      const int32_t at = frames_to_pass(b_.ball, he_.aim);
      in_its_way_ = in_lane(he_.place, b_.ball.point(at).position, math::direction_degrees(b_.ball.step(at, rate_)), 0.5f, 10.0f, 10.0f);
    }
    heads_it_ = v_.plan == 18 || v_.plan == 21 || v_.plan == 22 || v_.plan == 24;
    lets_drop_ = v_.plan == 25;
    if (v_.pass_kind == 3 || v_.pass_kind == 4) (keeps_ball_ ? lets_drop_ : heads_it_) = true;
  }

  BallMeeting search(bool carried, int32_t not_before) {
    prepare();
    const BallPath& path = b_.ball;
    const float stoops = up_to(he_, low) + 0.05f, jumps = up_to(he_, jump_2), highest = static_cast<float>(he_.height_cm) * 0.01f + 1.0f;
    const float sprint = 100.0f / (rate_ * kHundredMetres[static_cast<size_t>(pace_)]);
    Vec3 heading;
    if (carried) go(heading, way_, 1.0f);
    int32_t last = std::clamp(v_.reacts_in + 1, 1, kLatestStart);

    const int32_t receiver = !is_player(v_.holder) && passed(v_.touch_kind) ? v_.receiver : kNoPlayer;
    const bool meant = receiver == v_.player;
    Vec3 before = v_.before;
    bool sticks = true, contests = true;       // to where he met it last time; and he goes at the ball as at an opponent's
    if (v_.first[side_] == v_.player || v_.sent_to_ball) {
    } else if (marker_of(receiver) == v_.player) {
      contests = false;
    } else if (meant) {
      before = path.point(frames_to_pass(path, path.note.second)).position;
    } else {
      sticks = he_.work == kDelays || he_.work == kPresses || he_.work == kPressesAsKeeper;
    }
    contests = contests && sticks;

    // A ball of his own side that he goes for himself: an opponent may be there first, and it may be worth to jump for it.
    const bool races = keeps_ball_ && (he_.work == kGoesForBall || meant);
    int32_t rival = 100000;
    if (races) {
      const int32_t from = side_ == 0 ? 11 : 0;
      for (int32_t p = from; p < from + 11; ++p) {
        const int32_t frames = v_.soon[static_cast<size_t>(p)];
        rival = std::min(rival, frames);
        if (of(p).work == kGoesForBall) { rival = frames; break; }
      }
    }

    BallMeeting m;
    struct { int32_t ahead = -10000; float height = -1.0f; bool in_front = false; Vec3 place; } header;   // the best place so far to jump for it, at the frame `chosen`
    int32_t frame = std::max(last, not_before), spare = 0, chosen = -1;
    bool head_on = true, done = false;
    float speed = speed_;
    Vec3 there = path.point(0).position;
    for (; frame < kFrames; ++frame) {
      if (carried) {
        const auto n = static_cast<float>(frame);
        there = {from_.x + heading.x * speed * n, from_.y + heading.y * speed * n, from_.z + heading.z * speed * n};
        speed = speed * 0.9975f;
      } else {
        there = path.point(frame).position;
      }
      if (v_.touch_restart != kThrowIn && (std::fabs(there.x) > b_.pitch.goal.line || std::fabs(there.z) > b_.pitch.half_width + 10.0f)) {
        m.found = done = true, m.frames = frame - 1, m.place = there;   // gone: he runs to where it goes out
        if (header.height >= 0.0f) m.frames = chosen, m.place = header.place;
        break;
      }
      const float to_there = direction(he_.place, there);
      if (there.y > highest) continue;
      const float far = level_squared(he_.place, there), reach = static_cast<float>(frame) * sprint + 1.5f + 3.0f;
      if (far >= reach * reach) continue;
      if (frame > 1 && level_squared(there, he_.aim) >= 1.0f && !(sticks && bounces(frame))) {
        const int32_t w = he_.work;
        const bool settled = w == kGoesForBall || w == kWaits || w == kDelays || w == kPresses || w == kPressesAsKeeper || sticks;
        if ((!settled || (level_squared(there, before) >= 1.0f && far >= 1.0f)) && !looks_again(head_on, frame, last, spare, sticks)) continue;
      }
      last = frame;
      if (head_on) head_on = angle(to_there, way_) > 140.0f;
      if (!in_time(there, to_there, far, frame, contests, spare)) continue;

      float up;
      if (races && frame < rival && spare <= static_cast<int32_t>(rate_ + 0.5f)) {
        up = up_to(he_, low);
      } else {
        int32_t height = comes_at(there, to_there, path.step(frame, rate_));
        const Vec3 goal{b_.pitch.goal.line, 0.0f, 0.0f}, other{-b_.pitch.goal.line, 0.0f, 0.0f};
        if ((level_squared(there, goal) < 225.0f || level_squared(there, other) < 225.0f) && height < jump_1) height = jump_1;
        up = up_to(he_, height);
      }
      if (races && v_.touch_kind == kHighPassTouch && (v_.pass_kind == 3 || v_.pass_kind == 4) && path.note.second.y > up) up = path.note.second.y <= jumps ? std::fmax(0.0f, path.note.second.y) : jumps;
      if (stoops >= there.y || up >= there.y) m.found = true;
      const bool in_front = races && shoots_from(there, frame);
      const int32_t close = static_cast<int32_t>(rate_ * 0.1f + 0.5f), ahead = rival - frame;
      if (m.found) {
        if (chosen < 0) chosen = frame, m.place = there;
        else if (frame >= rival || (ahead <= close && header.ahead > ahead) || (!in_front && header.in_front)) m.place = header.place;
      }
      if (races && jumps >= there.y && (in_front || !header.in_front) && (header.height < 0.0f || ahead > close || ahead >= header.ahead)) header = {ahead, there.y, in_front, there}, chosen = frame;
      if (m.found) {   // when it is this place and not the header's, the original forgets to set it, which shows only when an opponent has the ball
        m.frames = chosen, done = true;
        break;
      }
    }
    if (!done) m.frames = chosen < 0 || carried ? kFrames - 1 : chosen, m.place = there;
    if (!carried) m.place = path.point(m.frames).position;
    return m;
  }
  // Who looks after the man that the ball is meant for. As in the original, without such a man it is the first of the second side who looks after nobody. 0x140A62850
  int32_t marker_of(int32_t receiver) const {
    const int32_t from = is_player(receiver) && side_of(receiver) == 1 ? 0 : 11;
    for (int32_t p = from; p < from + 11; ++p)
      if (v_.looks_after[static_cast<size_t>(p)] == receiver) return p;
    return kNoPlayer;
  }
  // It has fallen fast until the frame before and comes up in this one.
  bool bounces(int32_t frame) const {
    return -(11000.0f / (rate_ * 3600.0f)) > b_.ball.step(frame - 1, rate_).y && b_.ball.step(frame, rate_).y > 0.0f;
  }
  // He does not look at every place: how many frames there are between two that he does. 0x140679170
  bool looks_again(bool head_on, int32_t frame, int32_t last, int32_t spare, bool sticks) const {
    const int32_t late = std::max(spare, -static_cast<int32_t>(rate_ * 0.625f + 0.5f));
    if (!head_on && sticks && std::abs(late) < static_cast<int32_t>(rate_ * 0.1f + 0.5f)) return true;
    if (frame + (head_on ? late / 5 : sticks ? late / 4 : late) - last < 0) return false;
    return frame - last >= static_cast<int32_t>(rate_ * (head_on ? 0.0625f : sticks ? 0.0833f : 0.1042f) + 0.5f);
  }
  // He is there before the ball. `spare`: frames that he has left. 0x140676B50
  bool in_time(const Vec3& there, float to_there, float far, int32_t frame, bool contests, int32_t& spare) {
    const bool goes = he_.work == kGoesForBall;
    if (!goes && 2.25f > far && angle(he_.facing, flight_) > 157.0f && angle(he_.facing, to_ball()) < 70.0f && static_cast<float>(he_.height_cm) / 100.0f > there.y) return true;
    float leg = ramp_down(there.y, 0.4f, 1.0f) * 0.4f + 0.3f;
    if (!goes && contests) leg = leg + 0.2f;
    if (4.0f > far) leg = leg * ramp_up(angle(flight_, to_there), 10.0f, 45.0f);
    Vec3 stands = there;
    if (far > leg * leg) go(stands, math::wrapped_degrees(to_there + 180.0f), leg);
    int32_t runs = 0;
    if (const auto seconds = runs_.seconds_to(stands, pace_)) {
      runs = static_cast<int32_t>(rate_ * *seconds);
      if (runs < 0) runs = 1;
    }
    const float z = there.z - (he_.place.z + v_.stop_offset.z), x = there.x - (he_.place.x + v_.stop_offset.x);
    if (z * z + x * x < 0.09f) runs = 0;
    spare = frame - runs;
    return (he_.before_touch() || frame >= 60 * (contests ? v_.trap_frames : v_.tackle_frames) / 100) && spare >= 0;
  }
  // How high it may be. 0x140678990
  int32_t comes_at(const Vec3& there, float to_there, const Vec3& step) const {
    if (v_.hands) return hands;
    const Vec3& ball = b_.ball.point(0).position;
    const bool free = std::ranges::none_of(b_.opponents_of(v_.player), [&](const BoardPlayer& p) { return level_squared(p.place, there) < 81.0f; });
    int32_t height;
    if (he_.work == kGoesForBall && v_.waits_low) height = lower_half;
    else if (angle(direction(ball, there), to_there) < 40.0f && angle(to_ball(), to_there) < 90.0f) height = lower_half;   // it goes away from him
    else height = in_its_way_ && !free && angle(he_.facing, flight_) > 165.0f ? head : chest;
    const int32_t rival = v_.first[1 - side_];
    if (v_.first[side_] == v_.player && he_.work == kGoesForBall && is_player(rival) && level_squared(he_.aim, he_.place) < 7.8399997f && level(he_.place, of(rival).place) < 3.0f &&
        angle(he_.facing, of(rival).facing) < 90.0f) return over_head;
    if (heads_it_) return !free ? jump_1 : std::min(height, static_cast<int32_t>(hip));
    if (lets_drop_) {
      bool keeper_near = true;   // or far from the goal
      if (b_.pitch.goal.line - b_.pitch.penalty_mark_x <= level_squared(there, own_goal())) {   // the original compares metres with a square
        const int32_t keeper = v_.goalkeepers[1 - side_];
        keeper_near = is_player(keeper) && level_squared(there, of(keeper).place) <= 100.0f;
      }
      return free || !keeper_near ? std::min(height, static_cast<int32_t>(hip)) : jump_1;
    }
    if (free && in_its_way_) height = low;
    return step.y > 0.0f ? height + 1 : height;
  }
  // A place in front of the goal where he may finish with his first touch. 0x1406792A0
  bool shoots_from(const Vec3& there, int32_t frame) const {
    const GoalFrame& goal = b_.pitch.goal;
    const float up = v_.attack_side[side_], aside = std::fabs(there.z);
    if (goal.half_width - 0.6f > aside && up * there.x > goal.line - 2.0f) return true;
    if (aside > goal.half_width || b_.pitch.goal_area_x > up * there.x) return false;
    const float off = angle(math::direction_degrees({up, 0.0f, 0.0f}), flight_);
    if (!(off <= 100.0f || up * there.x < up * he_.place.x)) return true;
    return !(per_frame(40.0f, rate_) > speed_at(frame) || off < 50.0f || off > 125.0f);
  }
  float speed_at(int32_t frame) const {   // of the ball, metres per frame. 0x140A57650
    const int32_t n = std::min(frame, kFrames - 2);
    if (n == 0) return std::sqrt((square(b_.ball.velocity.y) + square(b_.ball.velocity.x)) + square(b_.ball.velocity.z)) / rate_;
    return level(b_.ball.point(n + 1).position, b_.ball.point(n).position);
  }

  const BallMeetingView& v_;
  const MatchBoard& b_;
  RunTimes& runs_;
  const int32_t pace_;
  const float rate_;
  const size_t side_;
  const BoardPlayer& he_;
  float flight_ = 0;                       // direction of the ball
  // The way that an opponent takes the ball, from where and how fast (metres per frame).
  float way_ = 0, speed_ = 0;
  Vec3 from_;
  BallSource how_ = BallSource::on_its_own;
  bool sees_skill_ = false;
  // How he means to play it.
  bool keeps_ball_ = false, in_its_way_ = false, heads_it_ = false, lets_drop_ = false;
};

}  // namespace

BallMeeting meets(const BallMeetingView& v, RunTimes& runs, int32_t pace, int32_t not_before) { return Meeting(v, runs, pace).result(not_before); }

}  // namespace pes::match
