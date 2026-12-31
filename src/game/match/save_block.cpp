#include "match/save_block.h"

#include <algorithm>
#include <cmath>

#include "match/action_groups.h"
#include "match/player_move_rules.h"
#include "math/ramp.h"

namespace pes::match {

namespace {

constexpr int32_t kDribbles = 4, kTraps = 7, kPasses = 9, kShoots = 10, kSkill = 18;   // BoardPlayer::action
constexpr int32_t kShot = 5;                                                          // SaveSituation::touch_kind
constexpr int32_t kPresses = 62;                                                      // BoardPlayer::work

// Movements of a block.
constexpr bool block_clip(int32_t clip) { return clip == 2004 || (clip >= 2006 && clip <= 2010); }

class Block {
 public:
  Block(const SaveSituation& situation, const SaveJudgeView& view)
      : s(situation), v(view), b(view.board), he(b.players.at(static_cast<size_t>(view.player))), rival(b.others_of(view.player)[0]), side(side_of(view.player)), rate(static_cast<int32_t>(s.rate)),
        attack(v.sight.attack_side), skill(math::ramp_up(static_cast<float>(s.gk_awareness), 40.0f, 99.0f)), kmh(kmh_from(math::length(he.expected), s.rate)), goes(math::direction_degrees(he.expected)) {}

  bool wanted(const Beaten& beaten, bool may_handle) const;
  SaveBlock place() const;

 private:
  struct Threat {              // who is about to play the ball
    int32_t player = kNoPlayer;
    int32_t frame = 0;         // when he does
    bool feints = false;       // but only pretends to
    bool comes = false;        // with the ball at the goalkeeper, who is near enough
    bool loose = false;        // nobody has it: it is on its way to him
    bool given = false;
  };
  Threat threat(const Beaten& beaten, bool may_handle) const;
  bool team_mate_plays(const Arrival& a) const;
  bool runs_into_him(const BoardPlayer& o, int32_t n) const;
  bool rolls_to(const Beaten& beaten) const;
  bool in_time(const Threat& t) const;
  bool in_area() const;
  bool near_way(const Threat& t) const;
  SaveBlock at_ball(int32_t other) const;
  bool covers_less_towards(const Vec3& post, const Vec3& other_post, int32_t n) const;
  Vec3 on_way_to_goal(const Vec3& there, float far, float off, const Vec3& post) const;
  SaveTrial ask(const SaveBlock& at) const;
  void stays_on_pitch(Vec3& place) const { if (std::fabs(place.x) > b.pitch.goal.line) place.x = place.x < 0.0f ? -b.pitch.goal.line : b.pitch.goal.line; }

  const Vec3& ball(int32_t n) const { return b.ball.point(n).position; }
  const BoardPlayer& man(int32_t player) const { return b.players[static_cast<size_t>(player)]; }
  int32_t in(float seconds) const { return static_cast<int32_t>(s.rate * seconds + 0.5f); }   // match frames
  float height_of(size_t part) const { return kBodyHeights[part] * (static_cast<float>(he.height_cm) / 180.0f); }
  Vec3 on_line(float z, float behind = 0.0f) const { return {-((b.pitch.goal.line + behind) * attack), 0.0f, z}; }   // of his own goal

  const SaveSituation& s;
  const SaveJudgeView& v;
  const MatchBoard& b;
  const BoardPlayer& he;
  const Arrival& rival;        // the first of the opponents at the ball
  const int32_t side, rate;
  const float attack, skill, kmh, goes;
};

// One of his own side is about to play it, and is there before the opponents or keeps them off.
bool Block::team_mate_plays(const Arrival& a) const {
  if (!is_player(a.player) || a.player == v.player || !is_player(rival.player)) return false;
  const BoardPlayer &mate = man(a.player), &other = man(rival.player);
  if (mate.action < kTraps || mate.action > kPasses || (mate.touch != 0 && mate.touch < mate.played)) return false;
  const bool nearer = b.kept.metres(rival.player) > b.kept.metres(a.player);
  if (nearer && rival.frames > a.frames) return true;
  if (!(level(other.place, mate.place) < 1.5f)) return false;
  return nearer || (level(he.place, other.place) > level(he.place, mate.place) && angle(direction(he.place, mate.place), direction(he.place, other.place)) < 10.0f);
}

// He has the ball at his feet, or gets it there, and comes this way.
bool Block::runs_into_him(const BoardPlayer& o, int32_t n) const {
  const Vec3& there = ball(n);
  const float far = level_squared(he.place, there);
  float ahead = he.work == kPresses ? 4.3f : 3.0f, about = 2.0f, straight = 0.0f, way = o.way;   // metres within which he may come: within 35, 90 and 5 degrees
  if (o.action == kDribbles) {
    ahead = 2.7f, about = 1.5f, straight = 3.4f;
    if (o.touch != 0 && 10 * n <= rate) way = o.sent_way;
  } else if (o.action == kPasses) {
    ahead = 3.0f, way = direction(o.place, there);
  }
  const float off = angle(direction(there, he.place), way);
  return (ahead * ahead > far && 35.0f > off) || (about * about > far && 90.0f > off) || (straight * straight > far && 5.0f > off);
}

// Nobody has it, somebody else gets there first, and it comes at him.
bool Block::rolls_to(const Beaten& beaten) const {
  const Vec3& there = ball(beaten.from);
  const float off = angle(direction(there, he.place), math::direction_degrees(b.ball.step(0, s.rate))), near = 20.0f > off ? 3.3f : 1.8f;
  return near * near > level_squared(he.place, there) && beaten.from <= rate / 4 && 30.0f > off;
}

Block::Threat Block::threat(const Beaten& beaten, bool may_handle) const {
  Threat t{.player = b.owner};
  if (!is_player(b.owner)) t.player = s.touch_kind != kShot && is_player(b.next) && side_of(b.next) != side ? b.next : rival.player;
  if (!is_player(t.player)) return t;
  const BoardPlayer& o = man(t.player);
  t.frame = (o.touch - o.played) & 0xFFFF;
  const bool to_come = o.touch != 0 && o.played < o.touch, opponent = side_of(t.player) != side;
  if (o.action == kShoots) {
    t.feints = o.gave_up;
  } else if (opponent && (((o.action == kTraps || o.action == kPasses || o.action == kDribbles) && to_come) || (o.action == kDribbles && o.touch == 0 && math::length(b.ball.step(0, s.rate)) > 0.01f))) {
    if (o.touch == 0) t.frame = rate >> 3;
    t.given = t.comes = runs_into_him(o, t.frame);
    return t;
  } else if (o.action == kSkill) {
    if (o.row != 71 && o.row != 72) return t;
    t.feints = true;
  } else {
    if (is_player(b.owner) || !beaten.is || !opponent || (is_player(b.next) && side_of(b.next) == side) || !may_handle || !rolls_to(beaten)) return t;
    t.frame = beaten.from, t.comes = t.loose = t.given = true;
    return t;
  }
  t.given = o.played <= o.touch;
  return t;
}

// The ball is played so soon that he has to go down now, but not so soon that it is too late.
bool Block::in_time(const Threat& t) const {
  const int32_t n = t.frame;
  const auto least = static_cast<float>(in(0.05f));
  float time = static_cast<float>(in(0.27f)) - static_cast<float>(in(0.2f)) * math::ramp_up(b.kept.metres(v.player), 1.0f, 6.0f);
  if (saves_or_picks_up(he.action)) {
    if (block_clip(he.clip)) {
      time += static_cast<float>(in(0.3f));
      const auto exits = s.animation.info.cancels.of(he.clip);
      if (he.played < (exits.empty() ? 0 : anim::match_frames(exits.front().frame, 1.0f, s.rate)) && in(0.1f) > n) return false;
    }
  } else if (he.work == kPresses && angle(goes, direction(he.place, ball(n))) < 30.0f) {
    time = static_cast<float>(in(0.25f));
  }
  if ((static_cast<int32_t>(std::max(static_cast<float>(rate / 6) + least, time * skill)) & 255) < n) return false;
  return static_cast<int32_t>(least) <= n || t.loose || t.comes;
}

// Where he will be in an eighth of a second he may still use his hands.
bool Block::in_area() const {
  const auto soon = static_cast<float>(rate >> 3);
  return (soon * he.step.x + he.place.x) * attack <= -b.pitch.penalty_area_x - 1.0f && std::fabs(soon * he.step.z + he.place.z) <= b.pitch.penalty_area_half_width - 1.0f;
}

// He stands so near the way from there to his goal, and to the ball itself, that he gets into it.
bool Block::near_way(const Threat& t) const {
  const Vec3 &there = ball(t.frame), goal = on_line(0.0f);
  const float post = (b.pitch.goal.half_width + 3.0f) * -attack, half = std::max(20.0f, angle(direction(there, on_line(post)), direction(there, on_line(-post))) * 0.5f);
  const float far = level(there, he.place), off = std::fabs(math::turn(wrapped_sum(direction(goal, there), 180.0f), direction(there, he.place)));
  const float aside = std::fabs(math::table_sine(angle(direction(there, goal), direction(there, he.place)), far));
  if (aside > 4.0f || far > (half * 0.5f > off && kmh < 8.0f ? 5.0f : 7.0f) || (there.y > 1.0f && far > 5.0f)) return false;
  if (angle(direction(he.place, man(t.player).place), he.facing) > 90.0f) return false;

  float most = 3.5f;
  if (t.feints) {              // a good one is not taken in; the match's frame counter serves as chance
    if (b.frame % 100 - 1 < s.gk_awareness - 40) return false;
    most = std::max(1.7f, 3.5f - skill * 3.0f);
  } else {
    if (kmh > 11.0f) {
      if (angle(s.from_ball + 180.0f, goes) < 45.0f) most = he.work == kPresses ? 5.5f : 4.5f;
      if (std::sqrt(b.kept.goal_squared(v.player, -attack)) > 1.0f && aside > 2.0f) most = 10.0f;
    }
    if (saves_or_picks_up(he.action)) most = 6.0f;
    if (block_clip(he.clip) && he.clip != 2010) most = 7.0f;
  }
  return level(plus(he.place, static_cast<float>(t.frame), he.step), there) <= most;
}

bool Block::wanted(const Beaten& beaten, bool may_handle) const {
  if (!v.sight.may_save) return false;
  const auto& own = b.arrivals[static_cast<size_t>(side)];
  if (std::any_of(own.begin(), own.begin() + 3, [&](const Arrival& a) { return team_mate_plays(a); })) return false;
  const Threat t = threat(beaten, may_handle);
  if (!t.given) return false;
  const Vec3& there = ball(t.frame);
  const BoardPlayer& o = man(t.player);
  if (level(there, plus(o.place, static_cast<float>(t.frame), o.step)) > 1.1f && !t.loose) return false;
  if (!in_time(t) || there.y > kBodyHeights[10] * (static_cast<float>(he.height_cm) * 0.01f * 100.0f / 180.0f) || !in_area()) return false;
  if (!t.comes && b.kept.goal_squared(v.player, -attack) > b.kept.goal(-attack).ball_squared) return false;
  return near_way(t) && place().can;
}

SaveTrial Block::ask(const SaveBlock& at) const {
  SaveSituation of = s;
  static_cast<SaveOrder&>(of) = {.kind = SaveKind::blocks, .meets = at.meets, .until = at.frame - 1, .close = at.close};
  of.begins = he.place, of.begins_facing = he.facing, of.step = he.step, of.seen = seen_ball(v.sight, ball(at.frame));
  return try_save(of, v.trial);
}

// No opponent has it: it comes at him from the side or from behind, and he puts himself in its way where it passes him.
SaveBlock Block::at_ball(int32_t other) const {
  const float to_flight = turn_between(he.facing, math::direction_degrees(b.ball.step(0, s.rate)));
  const auto off = [&](int32_t n) { return turn_between(he.facing, direction(he.place, ball(n))); };
  int32_t n = v.beaten_before.is ? v.beaten_before.from & 255 : rate >> 3;
  if (v.beaten_before.is && off(n) * to_flight < 0.0f) {
    for (int32_t at = n; at < BallPath::kPoints; ++at) {   // on to where it is on the other side of him
      if (const float by = off(at); by * to_flight > 0.0f) {
        n = at;
        if (std::fabs(by) >= 1.0f) break;
      } else if (at > rate) {
        break;
      }
    }
  }
  SaveBlock out{.frame = n == 0 ? 1 : n, .close = true};
  out.meets = ball(out.frame);
  const Vec3& man_there = man(other).place;
  if (angle(direction(out.meets, he.place), direction(out.meets, man_there)) < 5.0f && level_squared(out.meets, he.place) > level_squared(out.meets, man_there)) out.close = false;
  const SaveTrial t = ask(out);
  out.can = t.can || t.why_not == 0;
  return out;
}

// Seen from the ball in frame n: where he will stand leaves more of the goal open on the side of the first post.
bool Block::covers_less_towards(const Vec3& post, const Vec3& other_post, int32_t n) const {
  const Vec3& there = ball(n);
  const float to_him = direction(there, plus(he.place, static_cast<float>(n), he.step)), open = angle(direction(there, post), to_him), other = angle(direction(there, other_post), to_him);
  return angle(open, other) < 6.0f ? attack * he.place.z > 0.0f : open > other;
}

// From where he stands across to the way from there to his goal, and half as far again; no further than to the way to the post. `off`: he stands so far from the way to the goal, degrees.
Vec3 Block::on_way_to_goal(const Vec3& there, float far, float off, const Vec3& post) const {
  const float aside = std::fabs(math::table_sine(off, far)), across = direction(there, on_line(0.0f, 1.0f)) - (off < 0.0f ? -90.0f : 90.0f), back = direction(there, he.place) + 180.0f;
  const float way = turned_towards(across, back, angle(across, back) / 3.0f);
  Vec3 place = he.place;
  go_on(place, way, aside), go_on(place, way, aside * 0.5f);
  stays_on_pitch(place);
  const std::optional<float> his = meeting(he.place, place, there, post), its = meeting(there, post, he.place, place);
  if (his && *his >= 0.0f && *his <= 1.0f && *its >= 0.0f && *its <= 1.0f) {
    const Vec3 crossing{(place.x - he.place.x) * *his + he.place.x, 0.0f, (place.z - he.place.z) * *his + he.place.z};
    if (const float past = level(crossing, place); past > 0.1f) go(place, goes, -past);
  }
  return place;
}

SaveBlock Block::place() const {
  int32_t n = rate >> 3, other = is_player(b.owner) ? b.owner : b.next;
  const bool known = is_player(other);
  if (!known) other = rival.player;
  const auto to_come = [](const BoardPlayer& o) { return o.touch != 0 && o.played < o.touch; };
  if (known) {
    const BoardPlayer& o = man(other);
    const bool opponent = side_of(other) != side;
    if (opponent && o.action == kDribbles && to_come(o)) n = (o.touch - o.played) & 255;
    else if ((!opponent || v.beaten_before.is) && std::fabs(turn_between(he.facing, math::direction_degrees(b.ball.step(0, s.rate)))) > 120.0f) return at_ball(other);
  }
  if (is_player(other) && kicks_in_play(man(other).action) && man(other).touch > man(other).played) n = (man(other).touch - man(other).played) & 0xFFFF;

  const Vec3& there = ball(n);
  const float far = level(there, he.place), off = turn_between(direction(there, on_line(0.0f, 1.0f)), direction(there, he.place));
  const Vec3 post = on_line(attack * b.pitch.goal.half_width), other_post = on_line(-(attack * b.pitch.goal.half_width));
  const bool first = covers_less_towards(post, other_post, n);
  SaveBlock out{.frame = n + (static_cast<int32_t>(far * 1.2f) & 255)};
  out.meets = on_way_to_goal(there, far, off, first ? post : other_post);

  const float to_ball = direction(he.place, there), to_place = direction(he.place, out.meets), front_off = angle(to_ball, he.facing);
  const bool runs_past = 50.0f - math::ramp_up(kmh, 15.0f, 30.0f) * 20.0f < angle(goes, to_ball);
  const float near = height_of(4) > out.meets.y && !(is_player(other) && man(other).action == kDribbles) ? 2.5f : 1.5f;
  if (std::fabs(off) > 16.0f || far <= 0.8f || runs_past || far <= near || front_off >= 25.0f) {
    const Vec3 &from = ball(rate / 6), end = on_line(0.0f, 1.0f);
    const std::optional<Vec3> way = beside(from, end, he.place);
    const float beside_way = level(he.place, way && way->y > 0.0f ? *way : from);
    if (beside_way < 0.3f) out.meets = he.place, go_on(out.meets, to_ball, std::min(1.5f, far * 0.25f));
    else if (angle(he.facing, to_place) <= 20.0f && beside_way <= 1.0f) out.meets = he.place, go_on(out.meets, to_ball, std::min(1.5f, far));
    out.meets.y = there.y > 0.5f ? there.y : far / 10.0f;
  } else {
    const float reach = std::max(0.5f, std::min(2.0f, far * skill));
    out.meets = he.place, out.close = true;
    if (there.y > 0.5f) {
      out.meets.y = std::min(there.y, 2.5f);
      if (reach > 1.5f && (height_of(6) + height_of(7)) * 0.5f > out.meets.y && out.meets.y > height_of(5)) out.meets.y = height_of(5);
      go_on(out.meets, he.facing + (first ? 10.0f : -10.0f) * attack, reach * 0.5f);
    } else if ((n & 255) != 0 && far < 2.0f && angle(goes, he.facing) < 10.0f && front_off < 15.0f) {
      out.close = false;
      go_on(out.meets, turned_towards(he.facing, to_place, 3.0f), reach);
    } else {
      go_on(out.meets, to_ball, reach);
    }
  }
  if (out.close && out.frame <= rate >> 1 && height_of(2) > out.meets.y && far < 3.5f) out.meets.y = height_of(2);
  stays_on_pitch(out.meets);
  const SaveTrial t = ask(out);
  out.can = t.can || (t.why_not == 0 && (t.wanted.reach != 0 || t.wanted.depth == 2 || far <= 3.0f));
  return out;
}

}  // namespace

SaveBlock place_block(const SaveSituation& s, const SaveJudgeView& v) { return Block(s, v).place(); }
bool judge_block(const SaveSituation& s, const SaveJudgeView& v, const Beaten& beaten, bool may_handle) { return Block(s, v).wanted(beaten, may_handle); }

}  // namespace pes::match
