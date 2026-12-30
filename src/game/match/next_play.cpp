#include "match/next_play.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "match/action_groups.h"
#include "match/pitch_lines.h"

namespace pes::match {
namespace {

constexpr int32_t kTraps = 7, kReacts = 21, kStagger = 15, kTechnique = 87, kGoesForBall = 5, kPresses = 52, kPressesAsKeeper = 62, kLast = BallPath::kPoints - 1;
constexpr int32_t kShotTouch = 5, kHeldTouch = 8;
constexpr bool out_of_it(int32_t action) { return action == kStagger || action == kTechnique; }
constexpr bool passed(int32_t touch) { return (touch >= 1 && touch <= 3) || touch == 16; }
bool in_play(int32_t action) { return runs_with_ball(action) || kicks_in_play(action) || action == kTraps; }

// Where he plays the ball if he is the first to do so.
std::optional<Vec3> plays_at(const MatchBoard& b, const NextPlayView& v, int32_t p, float way, float far) {
  constexpr float kFacesIt = 40.0f, kHalfLaneBehind = 0.4f;
  const BoardPlayer& o = b.players[static_cast<size_t>(p)];
  const Vec3& ball = b.ball.point(0).position;
  const bool first = p == v.last.first[static_cast<size_t>(side_of(p))];
  if (first && v.since > 3) {
    if ((o.action == kTraps || kicks_in_play(o.action)) && o.touch != 0 && o.touch >= o.played && !o.gave_up) return b.ball.point(std::min(o.touch - o.played, kLast)).position;
    if (on_his_feet(o.action) && o.goes_for_ball()) {
      const Vec3& there = b.ball.point(frames_to_pass(b.ball, p == v.last.player && level_squared(o.place, v.last.place) < 1.0f ? o.place : o.aim)).position;
      if (there.y < 3.0f) return there;
    }
  }
  if ((o.touch != 0 && o.gave_up) || static_cast<float>(v.since) <= b.rate * 0.2f) return {};
  const float half_lane = first ? 1.0f : 0.7f, length = first ? 100.0f : std::max(10.0f, far);
  if (!in_lane(o.place, ball, way, half_lane, length)) return {};
  const Vec3& there = b.ball.point(frames_to_pass(b.ball, o.place)).position;
  if (angle(o.facing, math::direction_degrees(b.ball.velocity)) <= kFacesIt && !in_lane(o.place, ball, way, kHalfLaneBehind, length)) return {};
  if (static_cast<float>(o.height_cm) / 100.0f + (o.work == kPressesAsKeeper ? 0.5f : 0.0f) <= there.y) return {};
  if (passed(v.touch_kind) && v.side_has == side_of(p) && !o.goes_for_ball()) return {};
  return there;
}

}  // namespace

NextPlay played_next(const MatchBoard& b, const NextPlayView& v) {
  constexpr float kHigh = 1.5f, kJumps = 3.0f, kSame = 1.0f;
  const BallPath& path = b.ball;
  const Vec3& ball = path.point(0).position;
  const Vec3& before = v.last.place;
  const float scale = b.rate / 54.0f, from = scale * 3.0f, to = scale * 10.0f, since = static_cast<float>(v.since);
  const float share = from >= since ? 0.0f : since < to ? (since - from) / (to - from) : 1.0f;

  NextPlay next;
  if (path.drops.position[0].y >= 0.0f && path.peak.y > kHigh) {
    next.place = path.drops.position[0];
  } else if (passed(v.touch_kind) && is_player(v.receiver) && v.pass_to.y >= 0.0f && angle(math::direction_degrees(path.velocity), direction(ball, v.pass_to)) < 90.0f) {
    next.place = v.pass_to;
  } else {
    next.place = path.point(static_cast<int>(to * share)).position;
    if (is_player(b.owner)) {
      const BoardPlayer& o = b.players[static_cast<size_t>(b.owner)];
      if (o.touch != 0 && o.played <= o.touch) {
        const float percent = (o.played <= 0 ? 0.0f : o.played < o.touch ? static_cast<float>(o.played) / static_cast<float>(o.touch) : 1.0f) * 100.0f;
        const Vec3& touched = path.point(std::min(o.touch - o.played, kLast)).position;
        next.place.x = between(next.place.x, touched.x, percent), next.place.z = between(next.place.z, touched.z, percent);
      }
    }
  }
  if (is_player(b.owner)) {
    // With a goalkeeper who holds it, everybody looks to the middle of his half.
    if (v.touch_kind == kHeldTouch && b.owner == v.goalkeepers[static_cast<size_t>(side_of(b.owner))]) next.place = {(side_of(b.owner) == 0 ? 1.0f : -1.0f) * -10.0f, 0.0f, 0.0f};
  } else if (v.touch_kind != kShotTouch) {
    const Vec3& later = path.point(static_cast<int>(b.rate)).position;
    const float way = direction(ball, later), far = level(ball, later);
    float nearest = 10000.0f;
    for (int32_t p = 0; p < static_cast<int32_t>(b.players.size()); ++p) {
      if (b.players[static_cast<size_t>(p)].action == kReacts) continue;
      const std::optional<Vec3> there = plays_at(b, v, p, way, far);
      if (!there) continue;
      // A place that stays goes on to another man only if it is where he meets the ball.
      const bool stays = there->x == before.x && there->y == before.y && there->z == before.z;
      if (stays && p != v.last.player && level_squared(b.players[static_cast<size_t>(p)].newest_meeting, *there) >= 1.0f) continue;
      const float to_there = level(ball, *there);
      if (std::fabs(nearest - to_there) >= kSame ? nearest > to_there : p == v.last.player) nearest = to_there, next.place = *there, next.player = p;
    }
  }
  // It does not jump by little steps: right after somebody has got or lost the ball it follows slowly.
  if (kJumps > level(before, next.place) && (is_player(b.owner) || v.since >= 4)) {
    const auto frames = static_cast<float>(v.run_frames);
    const float percent = (frames <= 0.0f ? 0.0f : frames < 10.0f ? frames / 10.0f : 1.0f) * 90.0f + 10.0f;
    next.place = {between(before.x, next.place.x, percent), between(before.y, next.place.y, percent), between(before.z, next.place.z, percent)};
  }
  next.expected = v.last.expected, next.waited = v.last.waited, next.first = v.last.first;
  next.jumped = next.player != v.last.player || level_squared(next.place, before) >= 16.0f;
  return next;
}

void note_holder(NextPlay& next, const MatchBoard& b, int32_t since_touch) {
  const auto at_it = [&](int32_t p, bool also_kicks) {
    const BoardPlayer& o = b.players[static_cast<size_t>(p)];
    return (runs_with_ball(o.action) || o.action == kTraps || (also_kicks && is_open_play_kick(o.action))) && o.before_touch();
  };
  const auto holds = [&](int32_t p) { return at_it(p, true) || (p == next.player && level_squared(next.place, b.players[static_cast<size_t>(p)].place) < 1.0f); };
  next.holder = b.owner;
  int32_t about = b.owner;
  if (!is_player(b.owner) && since_touch > 5) {
    for (const auto& side : b.arrivals) {
      const auto he = std::find_if(side.begin(), side.begin() + 3, [&](const Arrival& a) { return is_player(a.player) && holds(a.player); });
      if (he == side.begin() + 3) continue;
      next.holder = he->player;
      if (at_it(he->player, true)) about = he->player;
      break;
    }
  }
  // Somebody found for the first side counts for the second as well.
  for (int32_t side = 0; side < 2; ++side) {
    if (!is_player(about))
      for (const int32_t p : nearest_to_ball(b, 1 - side))
        if (at_it(p, false)) { about = p; break; }
    next.awaited[static_cast<size_t>(side)] = about;
  }
}

int32_t frames_to_pass(const BallPath& path, const Vec3& place) {
  constexpr float kElsewhere = 160.0f;
  const Vec3& ball = path.point(0).position;
  const auto gone = [&](int32_t frame) { return level_squared(ball, path.point(frame).position); };
  const float far = level_squared(ball, place);
  int32_t last = kLast;
  float most = gone(last);
  if (const int32_t lands = path.drops.frames[0]; far > most && lands != 0 && gone(lands) > far) most = gone(lands), last = lands;
  if (far == most && level(path.velocity, {}) == 0.0f) return 0;
  if (std::fabs(math::turn(math::direction_degrees(path.velocity), direction(ball, place))) > kElsewhere || most <= far) return last;
  int32_t first = 0;
  do {
    const int32_t between = first + (last - first) / 2;
    (gone(between) <= far ? first : last) = between;
  } while (std::abs(first - last) >= 5);
  for (; first <= last; ++first)
    if (gone(first) >= far) return first;
  return 0;
}

// Between two bounces by halving, then the best of the parts.
int32_t nearest_frame(const BallPath& path, const Vec3& place) {
  const auto far = [&](int32_t i) { return level_squared(path.point(i).position, place); };
  const auto within = [&](int32_t from, int32_t to) {            // 0x140A54770
    const int32_t last = to - 1;
    int32_t part = (to - from) / 2 + (to - from) % 2, at = std::min(part + from, last);
    while (part != 1) {
      const bool ahead = far(at) > far(at + 1);
      part = part % 2 + part / 2;
      at = ahead ? std::min(part + at, last) : std::max(at - part, from);
    }
    if (far(at) > far(at + 1)) return at + 1;
    return at > from && far(at) > far(at - 1) ? at - 1 : at;
  };
  int32_t from = 0, best = -1;
  while (from < kLast) {                                         // 0x140A54910
    const auto& bounces = path.bounces.frames;
    const auto next = std::find_if(bounces.begin(), bounces.end(), [&](int32_t f) { return f > from; });
    const int32_t to = next == bounces.end() ? kLast : *next, found = within(from, to);
    if (best < 0 || far(best) > far(found)) best = found;
    from = to + 1;
  }
  return best;
}

namespace {
// The first men of both sides, and who of them has it. 0x140461420
int32_t of_two(const MatchBoard& b, const NextPlayView& v, int32_t before, const std::array<int32_t, 2>& first) {
  const auto he = [&](int32_t p) -> const BoardPlayer& { return b.players[static_cast<size_t>(p)]; };
  const Vec3& ball = b.ball.point(0).position;
  if (is_player(before) && (runs_with_ball(he(before).action) || he(before).action == kTraps)) return before;
  const auto frames = [&](int32_t p) {
    const BoardPlayer& o = he(p);
    return (sends_ball(o.action) || o.action == kTraps) && v.since > o.played && o.touch >= o.played ? static_cast<float>(o.touch - o.played) : b.frames_of(p);
  };
  const float later = frames(first[1]) - frames(first[0]), apart = std::fabs(later);   // the second side's man
  auto clear = static_cast<float>(static_cast<int32_t>(b.rate * 0.42f + 0.5f));
  if (std::fabs(b.last_line[later <= 0.0f ? 0 : 1] - b.next_place.x) < 10.0f) clear *= 0.5f;
  if (clear > apart && is_player(before)) return before;
  // Which half it is counts from the second side, whoever has the ball.
  const bool other_sooner = v.side_has == 0 ? later < 0.0f : v.side_has == 1 && later > 0.0f;
  const float near = other_sooner && b.next_place.x < 0.0f ? 144.0f : 49.0f;

  if (is_player(before) && passed(v.touch_kind) && v.receiver == before && v.since > static_cast<int32_t>(b.rate * 0.1f + 0.5f) && v.touch_side == side_of(before)) {
    const Vec3 &his = he(before).place, &other = he(first[static_cast<size_t>(1 - side_of(before))]).place;
    const float far = level(his, ball), others = level(other, ball);
    if (others > far && (std::fabs(others - far) > 6.0f || angle(direction(his, ball), direction(other, ball)) < 45.0f)) return before;
    if (far < 4.0f && others > 8.0f) return before;
  }
  if (is_player(before) && !(apart > clear) && !(near > level_squared(he(first[0]).place, b.next_place)) && !(near > level_squared(he(first[1]).place, b.next_place))) return before;
  const int32_t sooner = first[later > 0.0f ? 0 : 1];
  const BoardPlayer& o = he(sooner);
  if (apart > clear || o.action == kTraps) return sooner;
  const Vec3& there = o.meets_ball;
  const float way = direction(o.place, there), far = level(o.place, there), goes = o.expected.x == 0.0f && o.expected.z == 0.0f ? 0.0f : math::direction_degrees(o.expected);
  const bool in_the_way = std::ranges::any_of(b.opponents_of(sooner), [&](const BoardPlayer& p) { return level_squared(o.place, p.place) < far * far && angle(way, direction(o.place, p.place)) <= 22.5f; });
  return angle(way, goes) < 35.0f && !in_the_way && ball.y < 1.0f && apart > 10.0f ? sooner : before;
}
}  // namespace

int32_t first_who_can(const MatchBoard& b, size_t side, int32_t goalkeeper) {
  const auto& list = b.arrivals[side];
  for (size_t i = 0; i < list.size(); ++i) {
    if (!is_player(list[i].player)) return kNoPlayer;
    if (out_of_it(b.players[static_cast<size_t>(list[i].player)].action)) continue;
    if (list[i].player != goalkeeper || i + 1 == list.size() || !is_player(list[i + 1].player)) return list[i].player;
    const int32_t work = b.players[static_cast<size_t>(list[i + 1].player)].work;
    if ((work != kGoesForBall && work != kPresses) || b.rate * 0.65f + list[i].frames <= list[i + 1].frames) return list[i].player;
  }
  return kNoPlayer;
}

int32_t next_at_ball(const MatchBoard& b, const NextPlayView& v) {
  if (is_player(b.owner)) return kNoPlayer;
  const int32_t receiver = passed(v.touch_kind) ? v.receiver : kNoPlayer;
  if (v.since < static_cast<int32_t>(b.rate) / 6) return receiver;
  if (((!b.ball.bounced && b.ball.peak.y > 2.0f) || b.ball.point(0).position.y > 2.0f) && b.ball.velocity.y > 0.0f) return receiver;
  int32_t before = v.last.expected;
  if (is_player(before))
    if (const BoardPlayer& o = b.players[static_cast<size_t>(before)]; in_play(o.action) && o.touch != 0 && o.touch > o.played) return before;
  std::array<int32_t, 2> first = v.last.first;
  if (is_player(before) && before != first[0] && before != first[1]) before = first[static_cast<size_t>(side_of(before))];
  for (size_t side = 0; side < 2; ++side)
    if (!is_player(first[side]) || out_of_it(b.players[static_cast<size_t>(first[side])].action)) first[side] = first_who_can(b, side, v.goalkeepers[side]);
  if (!is_player(first[0]) || !is_player(first[1])) return is_player(first[0]) ? first[0] : first[1];
  for (const int32_t p : first) if (b.players[static_cast<size_t>(p)].action == kDuel) return v.last.expected;
  return of_two(b, v, before, first);
}

namespace {
NextPlayView view_of(const MatchState& state, const MoveMatch& match) {
  const BallControl& control = state.control;
  return {.last = state.next_play, .since = std::min(match.phase_frames, match.frame - control.touch_frame), .touch_kind = control.touch_kind,
          .touch_side = on_pitch(control.touch_player) ? team_of(control.touch_player) : 2, .receiver = state.ball_report.published.kick.receiver,
          .pass_to = state.ball_path.published.note.second, .run_frames = state.history.runs[0].frames, .side_has = state.history.side,
          .goalkeepers = match.goalkeepers};
}
}  // namespace

void place_next_play(MatchState& state, std::span<const PlayerTraits, 22> traits, const MoveMatch& match, const PlayerSetting& setting) {
  if (match.phase != 1) return;
  const MatchBoard board = board_of(state, traits, match, setting);
  state.next_play = played_next(board, view_of(state, match));
  note_holder(state.next_play, board, match.frame - state.control.touch_frame);
}

void expect_next_man(MatchState& state, std::span<const PlayerTraits, 22> traits, const MoveMatch& match, const PlayerSetting& setting) {
  if (match.phase != 1) return;
  state.next_play.expected = next_at_ball(board_of(state, traits, match, setting), view_of(state, match));
}

void name_first_men(MatchState& state, std::span<const PlayerTraits, 22> traits, const MoveMatch& match, const PlayerSetting& setting) {
  if (match.phase != 1) return;
  const MatchBoard board = board_of(state, traits, match, setting);
  for (size_t side = 0; side < 2; ++side) state.next_play.first[side] = first_who_can(board, side, match.goalkeepers[side]);
}

}  // namespace pes::match
