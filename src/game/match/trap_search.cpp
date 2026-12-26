// Which movement a player takes for a first touch: the first one that brings him to the ball, looked for in a fixed order. When there is none for what he
// wants, he wants something else, step by step. The order and the numbers are the original's.
#include <cmath>

#include "match/trap_rules.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {

float column_angle(int32_t column) { return straight(column) ? 0.0f : static_cast<float>(column < 9 ? column : column - 1) * 22.5f - 180.0f; }  // 0x1406E6640
bool too_slow(const TrapFit& f) { return f.reason == kNotFastEnough || f.reason == kAsideNotFastEnough; }
bool hopeless(const TrapFit& f) {  // 0x14085BFA0
  return f.verdict == TrapVerdict::lost || f.verdict == TrapVerdict::no_movement || (f.verdict != TrapVerdict::later && f.reason == kWrongHeight);
}

// The column beside it with a smaller turn, and the turn that lies between the two; 0x140846ED0.
void turn_less(TrapChoice& c) {
  static constexpr std::array<float, 18> kBetween = {-168.0f, -150.5f, -132.0f, -110.5f, -80.0f, -60.5f, -34.0f, -15.5f, 0.0f,
                                                     0.0f,    15.5f,   34.0f,   60.5f,   80.0f,  110.5f, 132.0f, 150.5f, 168.0f};
  if (straight(c.column) || turn_class(c.wanted_turn) != c.column) return;
  c.wanted_turn = kBetween[static_cast<size_t>(c.column)];
  c.column = c.column < 7 ? c.column + 1 : c.column > 10 ? c.column - 1 : 9;
}

// Another column in place of the one asked for: for a player who stands, that of the turn from where the ball comes from; otherwise the next larger turn.
// 0x140847090
void take_next_column(TrapChoice& c) {
  if (c.pace == 0 && std::fabs(c.ball_side) < 67.5f) {
    const int32_t before = c.column;
    c.column = turn_class(half_turn(c.wanted_turn - c.ball_side));
    if (c.column != before) return;
  }
  if (c.column >= 1 && c.column <= 16) c.column += c.column < 9 ? -1 : 1;
}

// Whether what the best try came to is no reason to give up what he wants. 0x14085F630
bool worth_keeping(const TrapChoice& c, const TrapFit& f) {
  if (f.verdict == TrapVerdict::later) return true;
  if (f.verdict == TrapVerdict::untried && f.reason == kNotTried) return false;
  const bool sideways = f.reason == kAside || (f.reason >= kAsideNotFastEnough && f.reason <= kAsideTooFast);
  switch (c.comes) {
    case BallComes::ahead:
      if (f.reason == kNotThereYet && c.pace == 0 && c.pace_after != 0) return true;
      if (f.reason == kAside) return false;
      if (sideways && ((c.pace != 0 && std::fabs(c.ball_side) > 5.0f) || f.miss.x > f.miss.z)) return false;
      break;
    case BallComes::to_side_7: case BallComes::to_side_9: {
      const float outside = c.comes == BallComes::to_side_7 ? -f.miss.x : f.miss.x;
      if (sideways && outside > 0.0f) return true;
      if (c.pace == 0 && (too_slow(f) || (f.reason == kAside && outside < 0.0f))) return false;
      break;
    }
    case BallComes::slow:
      if (c.ball_position >= 0 && c.ball_position <= 3 && c.ball_kmh > (c.ball_position <= 1 ? 13.5f : 16.0f)) return false;
      break;
    default: break;
  }
  return !one_of(f.reason, {kTooFar, kTooFast, kWrongHeight, kAsideTooFar, kAsideTooFast}) && f.verdict != TrapVerdict::lost && f.verdict != TrapVerdict::no_movement;
}

// A hard ball from behind his back, and he wants to turn with it. 0x14085F5C0
bool turns_with_hard_ball(const TrapChoice& c) {
  if (std::fabs(c.ball_side) < 85.0f || c.ball_kmh < 30.0f) return false;
  return (c.comes != BallComes::to_side_7 || c.wanted_turn >= 22.5f) && (c.comes != BallComes::to_side_9 || c.wanted_turn <= -22.5f);
}

bool gains_by_running(const TrapChoice& c) {  // 0x140860130
  if (c.comes == BallComes::ahead) return (c.pace == 3 || c.pace == 4) && c.ball_position <= 3;
  return (is_aside(c.comes) || c.comes == BallComes::slow) && c.pace >= 2 && c.pace <= 4;
}

}  // namespace

// The column of the row with a movement that is nearest to his, straight ahead if the row has that one. 0x140846F30
void TrapRules::take_nearest_column(TrapChoice& c) const {
  const auto own = [&](int32_t column) { return c.left ? mirrored_column(column) : column; };
  const auto has = [&](int32_t column) { return animation.choices.at(c.row, column).clip >= 0; };
  const auto beside = [&](int32_t from) {  // 0x1406EA840
    for (int32_t n = 1; n <= 9; ++n)
      for (const int32_t step : {n, -n})
        if (const int32_t column = (from + (from < 9 ? step : -step) + 18) % 18; has(column)) return column;
    return 9;
  };
  int32_t column = c.column == 9 ? own(beside(9)) : 9;
  if (column != c.column && !has(own(column))) column = own(beside(own(c.column)));
  if (column == c.column) return;
  c.column = column, c.wanted_turn = column_angle(column);
}

// Whether the row has a movement he may use, for his turn or for one near it. 0x140857E70
bool TrapRules::has_movement(TrapChoice& c, const Search& how, TrapFit& result) const {
  const auto refused = [&] {
    result.reason = kNoMovement, result.verdict = TrapVerdict::no_movement;
    return false;
  };
  const auto exists = [&] { return clip_of(c).clip >= 0; };
  if (how.next_column) {
    const int32_t before = clip_of(c).clip;
    take_next_column(c);
    if (!exists() || clip_of(c).clip == before) return false;
  } else if (!exists()) {
    if (!how.nearest_column) return refused();
    const float turn = c.wanted_turn;
    turn_less(c);
    if (!exists()) {
      take_nearest_column(c);
      if (std::fabs(turn_between(turn, c.wanted_turn)) > 45.0f || !exists()) return refused();
    }
  }
  const anim::Choice clip = clip_of(c);
  return (clip.clip == p.clip && clip.mirrored == p.mirrored) || !allowed(c, clip) ? refused() : true;
}

// The movement of one row. 0x140857CB0
bool TrapRules::search_row(TrapChoice& c, const Search& how, TrapFit& result) const {
  const int32_t column = c.column;
  const float turn = c.wanted_turn;
  if (has_movement(c, how, result)) {
    const anim::Choice clip = clip_of(c);                        // 0x140857840
    c.turn = rest_of_turn(c, clip);
    if (turn_is_small(c, clip) && (ball_comes_right(c, clip, 0.0f) || (how.any_side && ball_comes_right(c, clip, view.constants.strict_sides ? 30.0f : 180.0f)))) {
      c.play_speed = c.pace == 4 && c.pace_after == 2 && straight(c.column) ? 0.92f : kUsualSpeed;
      TrapFit fitted;
      const bool found = fit(c, fitted);
      result.take_better(fitted);
      if (found) return true;
    } else {
      result.reason = kNoMovement, result.verdict = TrapVerdict::no_movement;
    }
  }
  c.column = column, c.wanted_turn = turn;
  return false;
}

// Every row of the list, with the foot he prefers and then with the other one. 0x140858260, 0x14085B3E0
bool TrapRules::search_feet(TrapChoice& c, const Search& how, TrapFit& result) const {
  TrapFit either;
  const auto rows = [&] {
    TrapFit found;
    bool fits = false;
    for (const int16_t row : trap_rows(c.comes, c.left, c.set, c.pace, c.pace_after, c.height)[c.list]) {
      c.row = row, c.mirrored = c.left;
      fits = search_row(c, how, found);
      either.take_better(found);
      if (fits) break;
    }
    result.take_better(either);
    return fits;
  };
  if (rows()) return true;
  c.left = !c.left, c.mirrored = c.left;
  if (rows()) return true;
  c.left = !c.left, c.mirrored = c.left;
  return how.until_later && result.verdict == TrapVerdict::later;
}

// Movements for any height of the ball, then those for the height it has, then for the others. 0x1408586A0, 0x14085B900
bool TrapRules::search_heights(TrapChoice& c, const Search& how, TrapFit& result) const {
  TrapFit any;
  const auto lists = [&] {
    bool fits = false;
    const int32_t count = trap_rows(c.comes, c.left, c.set, c.pace, c.pace_after, c.height).size();
    for (int32_t list = 0; list < count && !fits; ++list) {
      TrapFit found;
      c.list = list;
      fits = search_feet(c, how, found);
      any.take_better(found);
    }
    result.take_better(any);
    return fits;
  };
  const int32_t height = c.height;
  c.height = 0;
  if (lists()) return true;
  c.height = height;
  if (lists()) return true;
  for (int32_t other = how.lowest; other <= how.highest; ++other) {
    if (other == height) continue;
    c.height = other;
    if (lists()) return true;
  }
  c.height = height;
  return false;
}

bool TrapRules::search(TrapChoice& c, const Search& how, TrapFit& result) const {
  TrapFit best;
  const auto heights = [&] {
    const bool found = search_heights(c, how, best);
    result.take_better(best);
    return found;
  };
  const auto fits = [&] { return result.verdict == TrapVerdict::fits; };  // 0x140857220
  if (heights()) return fits();
  if (how.until_later && result.verdict == TrapVerdict::later) return false;
  const int32_t set = c.set;
  for (const int32_t other : {1, 0, 2}) {
    if (!how.sets[static_cast<size_t>(other)]) continue;
    c.set = other;
    if (heights()) return fits();
  }
  c.set = set;
  return false;
}

bool TrapRules::search_further(TrapChoice& c, Search how, bool pressed, TrapFit& best) const {
  const TrapChoice asked = c;
  const bool aside = is_aside(c.comes), slow = c.comes == BallComes::slow, ahead = c.comes == BallComes::ahead, hurries = asked.pace == 3 || asked.pace == 4;
  TrapFit found;
  const auto later = [&] { return best.verdict == TrapVerdict::later; };
  const auto fits = [&] {
    const bool fit = search(c, how, found);
    best.take_better(found);
    return fit;
  };
  const auto fits_with = [&](bool Search::*option) {
    how.*option = true;
    const bool fit = fits();
    how.*option = false;
    return fit;
  };
  const auto fits_with_turn = [&](float turn) {
    turn_to(c, turn);
    return fits();
  };
  const auto turn_as_asked = [&] { c.wanted_turn = asked.wanted_turn, c.column = asked.column; };

  c.set = 0;
  how.sets = {true, false, pressed || ((!slow || !too_slow(best) || std::fabs(c.wanted_turn) >= 90.0f) && (!aside || !later()))};
  how.any_side = how.until_later = false;
  if (fits()) return true;
  if ((!slow || std::fabs(c.wanted_turn) <= 45.0f) && later()) return false;

  // The same turn with other movements.
  c.set = 1, how.sets[1] = true;
  for (const bool first : {true, false}) {
    if (asked.pace_after == 2 || (asked.pace_after == 0 && hurries && asked.wanted_turn == 0.0f)) {
      c.pace_after = 1;
      if (fits()) return true;
      c.pace_after = asked.pace_after;
    }
    const float turn = std::fabs(c.wanted_turn);
    if (aside && c.pace_after != 0 && c.pace != 0 && clip_of(c).clip >= 0 && best.verdict != TrapVerdict::lost && best.near() && turn > 22.5f && turn < 90.0f && c.ball_kmh < 45.0f && !turns_with_hard_ball(c)) return false;
    if (asked.pace < (aside || slow ? 2 : 3) || asked.pace_after < 1 || !one_of(asked.column, {4, 13}))
      if (fits_with(&Search::next_column)) return true;
    if (later() && !aside) return false;
    if (const float off = std::fabs(half_turn(asked.wanted_turn - asked.ball_side)); off > 157.5f && off < 202.5f) {
      if (std::fabs(std::fabs(half_turn(c.wanted_turn - c.ball_side)) - 180.0f) <= 45.0f) {      // 0x140847170
        c.wanted_turn = c.turn_through = c.ball_side <= 0.0f ? c.ball_side + 180.0f : c.ball_side - 180.0f;
        c.column = column_of(c);
      }
      if (fits() || fits_with(&Search::next_column)) return true;
      turn_as_asked(), c.turn_through = asked.turn_through;
    }
    if (later() && !aside) return false;
    if (first) {
      how.any_side = true;
      if (fits()) return true;
    }
  }
  how.sets[2] = true;
  if (aside && asked.pace != 0 ? later() : worth_keeping(asked, best)) {
    if (!runs_back_to_slow_ball(asked) || squared(s.match.ball_velocity) < 4.938272f) return false;
    c.pace_after = 0;
    return fits();
  }

  // Smaller turns.
  if (one_of(asked.column, {0, 1, 16, 17}) && std::fabs(asked.wanted_turn) < 191.25f) {
    if (fits_with_turn(asked.wanted_turn > 0.0f ? 140.0f : -140.0f)) return true;
    turn_as_asked();
    if (later()) return false;
  }
  if (c.pace == 0 && c.pace_after == 0 && std::fabs(c.wanted_turn) > 100.0f && c.settled) {
    if (fits_with_turn(c.wanted_turn > 0.0f ? 100.0f : -100.0f)) return true;
    turn_as_asked();
    if (later()) return false;
  }
  bool out = hopeless(best);
  if (slow && !out) {
    if (asked.ball_side > 45.0f && too_slow(best)) return false;
    if (best.reason == kAside || best.reason == kNotThereYet) return false;
    if (best.verdict != TrapVerdict::lost && c.ball_kmh < 8.0f && level_squared(ball_at(0), p.position) > 1.0f) return false;
    if (one_of(asked.pace, {0, 2, 3}) && asked.pace_after == 0 && squared(ball_step(1)) < square(per_frame(5.0f, rate()))) return false;
    if (one_of(asked.pace, {0, 2, 3}) && asked.pace_after >= 1) {
      if (angle(direction(ball_at(0), p.position), s.match.ball_way) < 5.0f) return false;
      if (squared(ball_step(1)) > square(per_frame(7.0f, rate())) && angle(asked.aim, s.match.ball_way) < 11.25f) return false;
    }
  } else if (slow && one_of(asked.column, {4, 5, 12, 13})) {
    if (fits_with_turn(asked.wanted_turn > 0.0f ? 55.0f : -55.0f)) return true;
    out = hopeless(best);
    turn_as_asked();
  }
  if (best.verdict != TrapVerdict::lost && slow && (asked.pace != 0 ? asked.pace == 4 : asked.pace_after == 0) && !out) return false;

  // Another pace after the touch: he stays there, or runs on.
  const bool turns = !straight(asked.column);
  bool stays = false, runs_first = false;
  if (asked.pace_after != 0) {
    if (ahead || (!aside && asked.pace == 0)) {
      stays = true;
    } else if (!aside) {
      stays = asked.column < 6 || asked.column > 11;
    } else if (asked.pace != 0) {
      const float turn = c.comes == BallComes::to_side_7 ? asked.wanted_turn : -asked.wanted_turn;
      stays = turn < -60.0f || turn > 70.0f;
      runs_first = asked.pace_after == 1 && best.reason == kNotFastEnough && turn >= -45.0f && turn < 0.0f;
    } else {
      stays = !too_slow(best) || c.height <= 1;
    }
  }
  if (runs_first) {
    c.pace_after = 2;
    if (fits()) return true;
    c.pace_after = 1;
  }
  if (stays) {
    if (turns && c.pace_after == 2) {
      c.pace_after = 1;
      if (fits()) return true;
      if (later() && !aside) return false;
    }
    c.pace_after = 0;
    if (fits()) return true;
    if (later()) return false;
  }
  if (turns) {
    if (aside && stays && (c.ball_position < 4 || c.ball_position > 6) && c.pace != 0) {
      const float side = c.comes == BallComes::to_side_9 ? 1.0f : -1.0f;
      if (fits_with_turn(90.0f * side)) return true;
      if (s.ball.peak.y < 1.0f && fits_with_turn(180.0f * side)) return true;
    } else if (fits_with_turn(0.0f)) {
      return true;
    }
  }
  if (later()) return false;
  if (!hurries && asked.pace_after == 0) c.pace_after = asked.pace_after, turn_as_asked();
  if (!stays) {
    if (c.pace_after != 0 || best.reason == kTooFar || best.reason == kAsideTooFar) {
      how.nearest_column = true;
      if (turns && c.pace_after == 2) {
        c.pace_after = 1;
        if (fits()) return true;
        if (later()) return false;
      }
      c.pace_after = 0;
    } else {
      c.pace_after = 1;
      if (c.pace == 4) {
        if (fits()) return true;
        if (aside && std::fabs(c.ball_side) < 150.0f) c.pace_after = 2;
      }
    }
    if (fits()) return true;
    how.nearest_column = false;
  }
  c.pace_after = asked.pace_after, turn_as_asked();

  // Straight on.
  const bool as_good_as_lost = best.verdict == TrapVerdict::no_movement || (best.verdict == TrapVerdict::lost && (best.reason == kWrongHeight || best.reason == kNotThereYet));
  if (gains_by_running(c) && stays && (too_slow(best) || hopeless(best)) && !later()) {
    Vec3 ball = ball_at(static_cast<int32_t>(rate() * 0.40000001f));                              // 0x140860170
    go(ball, c.facing, 2.5f);
    if (within_lines(ball)) {
      if (ahead || slow || (aside && asked.pace == 3 && asked.pace_after == 2)) c.pace_after = 1;
      if (c.pace_after == 2 && std::fabs(asked.wanted_turn) > 45.0f) c.pace_after = 1;
      if (fits_with_turn(0.0f)) return true;
      c.pace_after = asked.pace_after, turn_as_asked();
    }
  }
  if (aside && asked.pace == 4 && asked.pace_after == 1 && std::fabs(asked.wanted_turn) < 30.0f && (too_slow(best) || as_good_as_lost)) {
    c.pace_after = 2;
    if (fits()) return true;
    c.pace_after = asked.pace_after;
  }
  if (ahead && hurries && (asked.pace_after == 1 || asked.pace_after == 2) && stays && hopeless(best) && height_class(s.ball.peak.y) > 2) {
    if (fits_with_turn(0.0f)) return true;
    turn_as_asked();
  }
  if (later() || asked.pace == 4 || seen(s.recent_step).z <= 22000.0f / (rate() * 3600.0f)) return false;

  // As if he ran at full pace.
  c.pace = 4;
  if (fits_with(&Search::nearest_column)) return true;
  if (later()) return false;
  if (c.pace_after == 0 && too_slow(best)) {
    c.pace_after = 1;
    if (fits_with(&Search::nearest_column)) return true;
  }
  if (c.pace_after == 1 && too_slow(best)) {
    c.pace_after = 2;
    if (fits_with(&Search::nearest_column)) return true;
  }
  return false;
}

// The last chance with a hard ball. 0x140799C30, 0x14084CFA0
bool TrapRules::search_fast(TrapChoice& c) const {
  if ((c.comes == BallComes::slow && c.pace != 0) || std::fabs(math::turn(p.facing, direction({}, ball_step(1)))) < 90.0f) return false;
  TrapChoice f = c;
  f.height = std::min(height_class(ball_at(frames(10.0f, c.play_speed + c.faster) + 1).y), 5);
  f.comes = BallComes::fast, f.kind = 0, f.from_above_only = false, f.column = 9, f.wanted_turn = 0, f.skipped = 0, f.left = view.left_footed;
  f.pace_after = c.pace >= 2 && c.pace <= 4 ? 1 : 0;
  look_at_ball(f);
  TrapFit fitted;
  if (!search(f, {.sets = {true, true, true}, .any_side = true}, fitted)) return false;
  c = f;
  return true;
}

}  // namespace pes::match
