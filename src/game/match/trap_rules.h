// The rules behind trap_choice.h, for the trap_*.cpp files only. Every rule names the original function it ports; the numbers inside are the original's.
#pragma once

#include "anim/animation_data.h"
#include "match/ball_ahead.h"
#include "match/ball_reach.h"
#include "match/player_move_rules.h"
#include "match/trap_choice.h"

namespace pes::match {

inline float squared(const Vec3& v) { return v.z * v.z + v.x * v.x; }  // over the ground
inline float half_turn(float v) { return v > 180.0f ? v - 360.0f : v < -180.0f ? v + 360.0f : v; }
inline int32_t mirrored_column(int32_t column) { return column == 18 ? 18 : straight(column) ? 9 : 17 - column; }  // 0x140856980
inline int32_t trap_pace(int32_t asked) { return asked == 2 || asked == 3 ? 1 : asked == 4 ? 2 : 0; }  // 0x14084C420: of a request, as TrapChoice::pace_after
inline bool is_aside(BallComes comes) { return comes == BallComes::to_side_7 || comes == BallComes::to_side_9; }
// He runs and means to run on, and turns back to a ball that hardly moves. 0x140849420 (inverted)
inline bool runs_back_to_slow_ball(const TrapChoice& c) { return c.comes == BallComes::slow && c.pace == 4 && c.pace_after == 1 && (c.column <= 3 || (c.column >= 14 && c.column <= 17)); }

// Movements for a ball that has to come down (probable). 0x140848AF0
inline bool is_for_falling_ball(int32_t row) { return one_of(row, {2506, 2516, 2538, 2543, 2655, 2657, 2658, 2670, 2686, 2743, 2783, 2789, 2791, 2909, 2943, 2974, 3011}); }
// The ball goes on along the ground and rolls from the first moment on. 0x140849260, 0x140848980
inline bool rolls_ball(int32_t row, int32_t clip) { return one_of(row, {2558, 2599, 2600, 2666, 2676, 2761}) || is_trap_clip(clip, TrapClipFlag::juggles); }

// Why a movement does not bring him to the ball, as far as the rules ask for it.
enum TrapMiss : int32_t {
  kMet = 0,
  kNotThereYet = 1, kGonePast = 2,                       // at the right height the ball is nowhere near; whether it still comes nearer
  kAside = 3, kNotFastEnough = 4, kTooFar = 5, kTooFast = 6,  // the change of speed is too large (BallReach): sideways, faster, backwards, slower
  kNoMovement = 7, kWrongHeight = 8, kBallOut = 9,
  kAsideNotFastEnough = 10, kAsideTooFar = 11, kAsideTooFast = 12,
  kNotTried = 17
};
enum class TrapVerdict : int32_t {
  none = 0, fits = 1,
  later = 2,       // not with this movement, but the ball stays in his reach
  lost = 3, no_movement = 4, untried = 5
};

// What one movement comes to.
struct TrapFit {
  int32_t reason = kNotTried;        // TrapMiss
  TrapVerdict verdict = TrapVerdict::untried;
  bool placed = false;               // `place` counts
  Vec3 place;                        // he has to be at the touch
  Vec3 miss;                         // the change of speed it takes, km/h in his axes
  Vec3 step;                         // his at the touch
  int32_t contact = 10;              // TrapChoice::contact
  float turn = 0;

  bool near() const { return reason == kMet || (reason >= kAside && reason <= kTooFast) || (reason >= kAsideNotFastEnough && reason <= kAsideTooFast); }  // 0x14085BDA0
  bool take_better(const TrapFit& other);  // 0x14085F150
};

struct TrapMemory;
struct TrapAround;

class TrapRules {
 public:
  TrapRules(const PlayerMovement& motion, const TrapView& view) : p(motion), view(view), s(view.around), animation(view.around.animation) {}

  TrapChoice fill(const TrapOrder& order) const;                          // 0x14084DB00
  // The same for a pace with which he comes, a frame of the touch and a way of the ball that are given. 0x14084E930
  TrapChoice fill(const TrapOrder& order, int32_t pace, int32_t touch, BallComes comes, bool calmly = false) const;
  float metres_ahead(const AheadQuestion& question) const;                // ball_ahead.h

  static float play_speed_extra(const Runner& runner);                    // 0x1407987F0
  float play_speed_extra() const { return play_speed_extra(s.runner); }
  static int32_t soonest(const Runner& runner, float rate);               // 0x1407981F0: the frames that a ball must be away at least for him to trap it

  // One movement for the choice as it stands.
  anim::Choice clip_of(const TrapChoice& c) const;                        // 0x14084B310, 0x14084B2D0
  bool allowed(const TrapChoice& c, anim::Choice clip) const;             // 0x1408481B0
  float rest_of_turn(const TrapChoice& c, anim::Choice clip) const;       // 0x14084EE30: what it leaves of the turn he wants
  bool turn_is_small(const TrapChoice& c, anim::Choice clip) const;       // 0x140847390, 0x140848D30
  bool ball_comes_right(const TrapChoice& c, anim::Choice clip, float tolerance) const;  // 0x140848ED0
  struct Box {                       // where the ball may be at the touch, metres
    float right = 0, left = 0, above = 0, below = 0, ahead = 0, behind = 0;
    Vec3 ball;                       // from the start of the movement
    bool reaches = false;            // the body part is drawn to the ball

    bool holds(float height) const { return height >= ball.y - below && !(ball.y + above < height); }
  };
  struct PaceChange {                // how much his speed may change for the movement, km/h, and what he keeps of it, metres per frame on the pitch
    float faster = 0, backwards = 0, slower = 0, to_left = 0, to_right = 0, sideways_slower = 0;
    Vec3 drift, step;                // beyond the clip's way, and altogether at the touch
  };
  // Whether the movement of the choice brings him to the ball, and how much of its beginning he has to leave out for it. 0x14085A580
  bool fit(TrapChoice& c, TrapFit& result) const;

  // What a search tries beside the choice as it stands.
  struct Search {
    int32_t lowest = 1, highest = 5;           // classes of the ball's height
    std::array<bool, 3> sets = {false, true, false};
    bool next_column = false;                  // a turn beside the one he wants, in place of it
    bool nearest_column = false;               // the same when a row has no movement for his
    bool any_side = false;                     // the ball may come from anywhere
    bool until_later = true;                   // ends as soon as a movement leaves the ball in his reach
    bool other_foot = true;
  };
  bool search(TrapChoice& c, const Search& how, TrapFit& best) const;                        // 0x140858B90, 0x140857220
  // After a search without result: what else he can do. `pressed`: an opponent would soon be at the ball. 0x14085CC60
  bool search_further(TrapChoice& c, Search how, bool pressed, TrapFit& best) const;
  bool search_fast(TrapChoice& c) const;
  bool search_all(TrapChoice& c, TrapFit& best) const;                    // these one after the other
  // Another movement than the one he is in, while the ball is on its way: he wants something else now. Corrects what `memory` says of his wish. 0x1407A0410
  std::optional<TrapChoice> choose_again(TrapMemory& memory, const TrapAround& around, float aim, bool& missing) const;
  bool may_try(const TrapOrder& order, int32_t& reason) const;            // the first part of 0x14079A470: whether the ball is his at all
  bool comes_from_wrong_side(BallComes comes) const;                      // 0x14085C070 (inverted)
  bool pressed() const;                                                   // 0x14085F240
  int32_t frames_to_touch(int32_t clip, int32_t skipped, float speed) const;  // 0x14084B8B0
  bool stretched(int32_t clip) const;                                     // 0x140847F80: a foot is drawn to the ball
  float turn_angle(anim::Choice clip) const;                              // 0x1406B1C70
  float way_after(const TrapChoice& c, anim::Choice clip) const;          // 0x14084BAF0
  bool with_foot(int32_t clip) const;                                     // 0x140847F40

 private:
  bool take_first_allowed(TrapChoice& c) const;                           // 0x140856AA0

  const PlayerMovement& p;
  const TrapView& view;
  const MoveSituation& s;
  const anim::AnimationData& animation;

  float rate() const { return s.match.rate; }
  float body() const { return s.height / 180.0f; }
  int32_t frames(float of_60) const { return static_cast<int32_t>(rate() * of_60 / 60.0f + 0.5f); }
  static constexpr float kUsualSpeed = 0.95f;                             // the clips of first touches play at
  int32_t frames(float of_60, float speed) const { return frames_at(of_60, speed, rate()); }
  Vec3 last_step() const { return p.position - p.position_before; }
  Vec3 ball_at(int32_t match_frames) const { return s.ball.point(match_frames).position; }
  Vec3 ball_step(int32_t match_frames) const { return s.ball.step(match_frames, rate()); }
  float ball_kmh(int32_t match_frames) const;                             // 0x140A57650
  bool ball_peaks_above(float metres) const { return s.ball.peak.y >= metres; }
  Vec3 seen(const Vec3& way) const { return math::turned(way, math::wrapped_degrees(p.facing * -1.0f)); }  // by the player
  float kmh_ahead() const { return kmh_from(seen(last_step()).z, rate()); }
  int32_t nearest_frame(const Vec3& place) const;                         // 0x140A4D340

  bool skill(int32_t number) const { return view.has(static_cast<Skill>(number)); }  // those whose names are not established

  // The situation.
  int32_t pace() const;                                                   // 0x14084C020
  int32_t height_class(float metres) const;                               // 0x14084BCA0
  int32_t ball_position(int32_t touch) const;                             // 0x14084BD70
  bool ball_is_ahead(int32_t touch) const;                                // 0x14084CC60
  BallComes ball_comes(int32_t pace, float facing, int32_t touch, int32_t position) const;  // 0x14084C440
  int32_t nearest_opponent() const {                                      // 0x140854F80; 255: nobody
    const int32_t player = s.opponents[0].player;
    return player < 0 || player > 21 ? TrapChoice::kNobody : player;
  }
  TrapChoice::Opponent opponent(const Vec3& ball) const;                  // 0x14084D500
  bool may_juggle(float since_touch) const;                               // 0x140857010, 0x140846610
  bool chips_from_wing() const;                                           // 0x1408525B0; what it is for is not established

  // The choice.
  void look_at_ball(TrapChoice& c) const;                                 // 0x14084CEE0, 0x140856F40, 0x140854D40: where it comes from, his own step, the last touch
  float turn_through(const TrapChoice& c, float way) const;               // 0x1408550A0
  int32_t column_of(const TrapChoice& c) const;                           // 0x140854880
  void turn_to(TrapChoice& c, float turn) const;                          // 0x14084CDE0
  void adjust(TrapChoice& c) const;
  void adjust_ahead(TrapChoice& c) const;                                 // 0x14084F380
  void adjust_across(TrapChoice& c, float side) const;                    // 0x14084F550, 0x14084F300
  void adjust_slow(TrapChoice& c) const;                                  // 0x14084F170

  // Single movements.
  struct BallSides { float least = 0, most = 0; };
  struct BallRange { float from = 0, width = 360.0f, tolerance = 180.0f; };
  float body_angle(anim::Choice clip) const;                              // 0x1406B00D0
  bool lies(const Vec3& place, float way, float within, float metres) const;
  bool opponent_ahead(float seconds) const;
  bool goes_past(const TrapChoice& c, float side) const;
  bool clip_wants(const TrapChoice& c, anim::Choice clip) const;          // 0x14084F990
  bool stride_allows(const TrapChoice& c, anim::Choice clip) const;       // 0x140851000
  bool opponent_suits(const TrapChoice& c, anim::Choice clip) const;      // 0x140851260
  bool row_allows(const TrapChoice& c, anim::Choice clip) const;          // from 0x1408481B0
  BallSides ball_sides(anim::Choice clip) const;                          // 0x1406AF460
  BallRange ball_range(const TrapChoice& c, anim::Choice clip) const;

  // The others (trap.cpp).
  bool lost_by_others() const;
  bool other_plays_ball() const;                                          // 0x140798A70
  bool owner_is_nearer() const;                                           // 0x14079F920
  bool other_reaches_first(int32_t match_frames) const;                   // 0x14079FBC0

  // The search (trap_search.cpp).
  Search near_height_of_ball() const;                                     // 0x14085E270
  void take_nearest_column(TrapChoice& c) const;
  bool has_movement(TrapChoice& c, const Search& how, TrapFit& result) const;
  bool search_row(TrapChoice& c, const Search& how, TrapFit& result) const;
  bool search_feet(TrapChoice& c, const Search& how, TrapFit& result) const;
  bool search_heights(TrapChoice& c, const Search& how, TrapFit& result) const;
  bool within_lines(const Vec3& place) const { return std::fabs(place.x) <= s.match.pitch.goal.line && std::fabs(place.z) <= s.match.pitch.half_width; }

  // Meeting the ball (trap_fit.cpp).
  struct Skips { int32_t first = 0, last = 0; };  // 60ths of a second
  struct Meeting;
  Vec3 own_glide_step() const { return last_step() - view.glide_extra.value_or(Vec3{}); }
  Box box(const TrapChoice& c, anim::Choice clip) const;                  // 0x14085BB50
  PaceChange pace_change(const TrapChoice& c, anim::Choice clip) const;   // 0x1408636F0
  Skips skips(const TrapChoice& c, anim::Choice clip, float longer = 1.0f) const;  // 0x140860780
  int32_t skipped_for(int32_t match_frames, int32_t clip, float speed) const;  // 0x14084E210
  bool height_counts(const TrapChoice& c, int32_t clip) const;            // 0x140849060
  bool holds(const Box& box, int32_t frame) const;                        // 0x14085BFC0: the ball on its way through this frame
  bool rise_fits(const TrapChoice& c, anim::Choice clip, const Vec3& ball) const;             // 0x14084F5F0
  bool meets(const TrapChoice& c, anim::Choice clip, const Vec3& ball, int32_t& contact) const;  // 0x140847D00
  bool ball_suits(const TrapChoice& c, anim::Choice clip, int32_t frame) const;                // 0x140847930
  bool on_pitch(const Vec3& ball) const;                                  // 0x14085C0E0
  bool comes_by(const TrapChoice& c, const Meeting& m, int32_t from, int32_t to, TrapFit& result) const;           // 0x14085FC90
  TrapFit at(const TrapChoice& c, const Meeting& m) const;                // 0x140857280
  void judge_miss(const TrapChoice& c, const Meeting& m, TrapFit& result) const;              // 0x140863C40

  // For a choice that replaces the movement he is in (trap_again.cpp).
  TrapChoice fill_again(const TrapMemory& m, const TrapAround& around, float aim, float off, const Vec3& ball) const;  // 0x140798650, 0x14084D180
  bool allowed_again(const TrapChoice& c, anim::Choice clip) const;       // 0x140847FF0, before the usual rules
  bool turned_as_far(const TrapChoice& c, anim::Choice clip) const;       // 0x140847520, the same
  Skips skips_again(const TrapChoice& c, anim::Choice clip) const;        // 0x140860620
  int32_t passes(const TrapChoice& c, const Meeting& m, int32_t frames, Vec3 place, const Vec3& step, int32_t last, float& squared) const;  // 0x14085C290
};

}  // namespace pes::match
