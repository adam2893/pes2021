#include "match/running_form.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>

#include "match/action_groups.h"

namespace pes::match {
namespace {

// Which table the angles come from.
enum class Form : int32_t { own, runs_on, crouches, half_crouches };

// What the rule asks of a clip.
enum class Clip : int32_t {
  plain,          // only what its own record says
  runs,           // running on
  starts_to_run,  // running on once it may be left and he goes where he faces
  turns_to_run,   // running on once his body has turned
  steps_round,    // the same; until then he crouches, or half crouches in some
  sidles,         // crouches unless he runs ahead
  side_step,      // a low, wide stance
  cross_step,     // the same when he goes across his front
  crouched,       // a wide stance when he watches closely
  lowest,         // the lowest one then
  low,            // crouches then
  half_low,       // half crouches then
  half_low_loose  // half crouches when he watches from afar
};

constexpr int32_t kMoves = 2, kWatches = 3, kDribbles = 4, kDribblesSteadily = 5, kTakesBall = 7, kSkill = 18;
constexpr int32_t kOwnPose = 74;     // an action that nothing in the port begins
constexpr int32_t kPutsOffRunning = 702;
constexpr uint32_t kOwnForm = 840;   // a player's number: tables of his own
constexpr float kFast = 22.0f, kArmsMove = 13.5f;   // km/h

Clip clip_of(int32_t clip) {
  const auto in = [clip](int32_t from, int32_t to) { return clip >= from && clip <= to; };
  if (in(553, 560) || in(1030, 1031) || in(4032, 4035) || in(4284, 4287)) return Clip::starts_to_run;
  if (in(2215, 2222) || in(2224, 2225)) return Clip::sidles;
  if (in(3019, 3023) || in(3070, 3072) || in(3095, 3097)) return Clip::cross_step;
  if (in(3937, 3940)) return Clip::lowest;
  switch (clip) {
    case 667: case 704: case 825: case 856: case 857: case 859: case 860: case 862: case 863: return Clip::runs;
    case 665: case 672: case 674: case 675: case 678: case 682: case 683: case 699: case 702: case 706: case 711: case 715: case 721: case 767: case 768: case 770: case 772:
    case 773: case 789: case 790: case 791: case 793: case 795: case 3991: return Clip::starts_to_run;
    case 58: case 59: case 2229: case 2234: case 2244: case 3038: case 3041: case 3042: case 3044: case 3046: case 3048: case 3050: case 3136: case 3138: case 3140: case 3186:
    case 3191: case 3193: case 3194: return Clip::turns_to_run;
    case 61: case 63: case 65: case 67: case 68: case 2230: case 2231: case 2232: case 2233: case 2237: case 2239: case 2245: case 2250: case 3051: case 3180: case 3181: case 3183:
    case 3185: case 3188: case 3189: return Clip::steps_round;
    case 3014: return Clip::sidles;
    case 35: case 36: case 49: case 50: case 51: case 53: case 54: case 57: case 69: case 2892: case 2893: case 3008: case 3009: case 3010: case 3028: case 3052: case 3053: case 3057:
    case 3151: case 3152: case 3153: case 3155: case 3156: return Clip::side_step;
    case 38: case 39: case 44: case 45: case 46: case 48: case 71: case 73: case 74: case 2890: case 2897: case 3029: case 3074: case 3076: case 3154: case 3164: case 3165: case 3167:
    case 3168: case 3171: case 3174: case 3197: return Clip::cross_step;
    case 47: case 52: case 76: case 2827: case 2829: case 2830: case 2831: case 2833: case 2835: case 2836: case 2838: case 2839: case 2843: case 3103: case 3170: case 3178:
      return Clip::crouched;
    case 2840: case 2842: case 2844: case 2846: return Clip::lowest;
    case 2845: return Clip::low;
    case 3030: case 3073: case 3075: case 3169: case 3172: case 3203: return Clip::half_low;
    case 31: case 3007: case 3148: return Clip::half_low_loose;
    default: return Clip::plain;
  }
}

struct Wide { float down, back, apart; };
constexpr Wide kLowest{0.15f, 0.05f, 0.15f}, kWide{0.10f, 0, 0.10f}, kLittle{0.05f, 0, 0.05f};

struct Asked {
  Form form = Form::own;
  bool trunk = false, left = false, right = false;   // where the form is laid on
  std::optional<Wide> stance;

  static Asked all(Form form, std::optional<Wide> stance = {}) { return {form, true, true, true, stance}; }
};

// What the clip's own record says: the last one that is not for another case.
Asked by_record(const RunningForm& now, const FormView& view, const anim::MotionInfo& info) {
  Asked asked;
  // A walk is shown as it is.
  if ((now.action == kMoves || now.action == kWatches || now.action == kOwnPose || now.action == kDribbles) && view.pace >= 0.0f && view.pace < 0.2f) return asked;
  for (const anim::OwnForm& record : info.own_forms.of(view.clip))
    if (!record.other_case) asked.trunk = record.trunk, asked.left = record.left_arm, asked.right = record.right_arm;
  return asked;
}

Asked ask(const RunningForm& now, const FormView& view, const anim::MotionInfo& info) {
  const Asked plain = by_record(now, view, info);
  const bool close = now.style == 0 || now.style == 1, loose = now.style == 2;   // how he watches
  const auto turned = [&] {
    const anim::BodyTurn turn = info.turns.at(view.clip);
    return turn.angle == 0 || static_cast<float>(view.clip_frames) >= static_cast<float>(anim::match_frames(turn.to, 1.0f, view.rate)) * 0.75f;
  };
  switch (clip_of(view.clip)) {
    case Clip::plain: break;
    case Clip::runs: return Asked::all(Form::runs_on);
    case Clip::starts_to_run: {
      const auto cancels = info.cancels.of(view.clip);
      if (view.turn >= 22.5f || view.kmh <= 5.0f || cancels.empty()) break;
      if (view.clip_frames >= anim::match_frames(cancels.front().frame, 1.0f, view.rate)) return Asked::all(Form::runs_on);
      if (view.clip == kPutsOffRunning) break;
      const bool arms = view.clip == 3991 || (view.clip >= 4284 && view.clip <= 4286);
      return {Form::runs_on, true, arms, arms, {}};
    }
    case Clip::turns_to_run:
      if (turned()) return Asked::all(Form::runs_on);
      break;
    case Clip::steps_round: {
      if (turned()) return Asked::all(Form::runs_on);
      const bool half = view.clip == 3181 || view.clip == 3183 || view.clip == 3188 || view.clip == 3189;
      if (close && !half) return Asked::all(Form::crouches);
      if (now.style <= 2) return Asked::all(Form::half_crouches);
      break;
    }
    case Clip::sidles:
      if (view.turn <= 11.25f && view.kmh >= 11.0f) break;
      if (close) return Asked::all(Form::crouches);
      if (loose) return Asked::all(Form::half_crouches);
      break;
    case Clip::side_step:
      if (close) return Asked::all(Form::crouches, kLowest);
      if (loose) return Asked::all(Form::half_crouches, kWide);
      break;
    case Clip::cross_step: {
      const bool across = view.turn > 45.0f;
      if (close) return Asked::all(Form::crouches, across ? std::optional(kWide) : std::nullopt);
      if (loose) return Asked::all(Form::half_crouches, across ? std::optional(kLittle) : std::nullopt);
      break;
    }
    case Clip::crouched:
      if (close) return Asked::all(Form::crouches, kWide);
      break;
    case Clip::lowest:
      if (close) return Asked::all(Form::crouches, kLowest);
      break;
    case Clip::low:
      if (close) return Asked::all(Form::crouches);
      break;
    case Clip::half_low:
      if (close) return Asked::all(Form::half_crouches);
      break;
    case Clip::half_low_loose:
      if (loose) return Asked::all(Form::half_crouches);
      break;
  }
  return plain;
}

constexpr float kFades = 0.1f;   // seconds, for the wide stance to come or go

// Its size follows by 2 cm a frame.
void stand_wide(RunningForm& form, const std::optional<Wide>& asked, float rate) {
  constexpr float kChange = 0.02f;
  if (form.stance.state == LimbLead::State::off) form.hips = {}, form.apart = 0, form.of_save = false;
  if (!asked) {
    if (form.stance.leads() && !form.of_save) form.stance.end(kFades, rate);
    return;
  }
  if (form.stance.state == LimbLead::State::off) form.stance.begin(kFades, rate);
  const Vec3 left = Vec3{0, -asked->down, asked->back} - form.hips;
  const float far = std::sqrt(left.x * left.x + left.y * left.y + left.z * left.z);
  form.hips = far > kChange ? form.hips + kChange / far * left : Vec3{0, -asked->down, asked->back};
  form.apart = std::abs(asked->apart - form.apart) > kChange ? form.apart + std::copysign(kChange, asked->apart - form.apart) : asked->apart;
}

// Degrees. Trunk: rows hips, belly, chest, neck, head; columns his form.
constexpr size_t kTrunkForms = 5, kArmForms = 10, kTrunkAngles = 5, kArmAngles = 7;
template <size_t Rows, size_t Columns>
using Table = std::array<std::array<float, Columns>, Rows>;
constexpr Table<kTrunkAngles, kTrunkForms> kTrunk{{{0, 0, 0, 0, 0}, {0, -5, 6, -7, 0}, {0, -4, 4, 20, 0}, {0, 0, 0, 0, -22.5f}, {0, 0, 0, 0, 22.5f}}};
constexpr float kFastChest = 15.0f;   // in the place of 20
constexpr Table<kTrunkAngles, kTrunkForms> kTrunkRunsOn{{{0, 0, 0, 0, 0}, {1.5f, -3, 3, -6, 0}, {3, -2, 6, 15, 0}, {0, 0, 0, 0, -22.5f}, {0, 0, 0, 0, 22.5f}}};
constexpr Table<kTrunkAngles, kTrunkForms> kTrunkCrouches{{{0, 0, 0, 0, 0}, {-5, -6, -4, -5, -5}, {-2.5f, -3, -2, -2.5f, -2.5f}, {1.5f, 2, 1, 1.5f, 1}, {1.5f, 2, 1, 1.5f, 2}}};
constexpr Table<kTrunkAngles, kTrunkForms> kTrunkHalfCrouches{{{0, 0, 0, 0, 0}, {-2.5f, -3, -2, -2.5f, -2.5f}, {-1.5f, -2, -1, -1.5f, -1.5f}, {1, 1.5f, 0.5f, 1, 1}, {1, 1.5f, 0.5f, 1, 1}}};
constexpr std::array<float, kTrunkAngles> kTrunkOfOne{0, -1, -4, 0, 0}, kTrunkOfOneWithBall{0, -7, -10, 0, 0};

// Arms: rows hand turned, ahead, up; elbow closed; upper arm up, turned, ahead.
constexpr Table<kArmAngles, kArmForms> kStrongArm{{{0, 0, 0, 0, 0, 20, 0, 0, 45, 0}, {0, 0, 0, 0, 0, 0, 0, 0, -22.5f, 0}, {0, 25, -3, 3, 0, -3, 15, -5, 22.5f, 0}, {0, -20, 15, -25, -5, 8, 5, 20, 0, 15},
                                                  {0, -5, 5, -5, -8, -5, -10, 0, 0, -5}, {0, 0, -10, 0, 28, 30, 30, 12, -5, 15}, {0, -20, -20, 5, 0, -15, -15, 0, -20, 20}}};
constexpr Table<kArmAngles, kArmForms> kStrongArmFast{{{0, 0, 0, 0, 0, 20, 0, 0, 45, 0}, {0, 0, 0, 0, 0, 0, 0, 0, -22.5f, 0}, {0, 25, -3, 3, 0, -3, 15, -5, 22.5f, 0}, {0, -20, 15, -25, -5, 8, 5, 12, 0, 15},
                                                      {0, -5, 5, -5, -8, -5, -10, 0, 0, -5}, {0, 0, -10, 0, 15, 30, 20, 12, -5, 10}, {0, -20, -20, 5, 0, -15, -15, 0, -20, 0}}};
constexpr Table<kArmAngles, kArmForms> kWeakArm{{{0, 0, 0, 0, 0, 20, 0, 0, 90, 0}, {0, 0, 0, 0, 0, -20, 0, 0, -45, 0}, {0, 25, -3, 3, 0, 0, -12, -5, 22.5f, 0}, {0, -20, 15, -25, -5, -20, -5, -10, 0, 15},
                                                {0, -5, 5, -5, -8, -5, -5, -3, 0, -5}, {0, 0, -10, 0, 28, 0, 10, -8, -5, 15}, {0, -20, -20, 5, 0, 5, 0, -20, -20, 20}}};
constexpr Table<kArmAngles, kArmForms> kWeakArmFast{{{0, 0, 0, 0, 0, 20, 0, 0, 90, 0}, {0, 0, 0, 0, 0, -20, 0, 0, -45, 0}, {0, 25, -3, 3, 0, 0, -12, -5, 22.5f, 0}, {0, -20, 15, -25, -5, -20, -5, -10, 0, 15},
                                                    {0, -5, 5, -5, -8, -5, -5, -3, 0, -5}, {0, 0, -10, 0, 15, 0, 10, -8, -5, 10}, {0, -20, -20, 5, 0, 5, 0, -20, -20, 0}}};
constexpr Table<kArmAngles, kArmForms> kArmRunsOn{{{0, 0, 0, 0, 0, 0, 0, 0, 45, 0}, {0, 0, 0, 0, 0, 0, 0, 0, -22.5f, 0}, {0, 35, 0, 3, 0, 0, 0, 0, 22.5f, 0}, {0, 0, 15, -25, -5, 0, 0, 0, 0, 15},
                                                  {0, -8, 0, -5, -8, 0, 0, 0, 0, -5}, {0, 0, -10, -10, 12, 0, 0, 0, -5, 10}, {0, -10, 0, 5, 0, 0, 0, 0, -20, 0}}};
constexpr std::array<float, kArmAngles> kArmOfOne{0, 0, -30, -5, 5, 20, -5}, kArmOfOneWithBall{0, 0, -30, -20, 10, 40, -5};
constexpr std::array<float, kArmAngles> kArmCrouches{0, 0, 0, 0, 0, 5, -5}, kArmHalfCrouches{0, 0, 0, 0, 0, 2, -2};

template <size_t Rows, size_t Columns>
std::array<float, Rows> column(const Table<Rows, Columns>& table, size_t n) {
  std::array<float, Rows> out{};
  for (size_t row = 0; row < Rows; ++row) out[row] = table[row][n];
  return out;
}

bool has_ball(int32_t action) { return action == kDribbles || action == kDribblesSteadily || action == kSkill || action == kTakesBall || kicks_in_play(action); }

std::array<float, kTrunkAngles> trunk_of(Form form, int32_t own, const RunningForm& now, const FormView& view) {
  const size_t n = own >= 0 && own < static_cast<int32_t>(kTrunkForms) ? static_cast<size_t>(own) : 0;
  if (form == Form::crouches) return column(kTrunkCrouches, n);
  if (form == Form::half_crouches) return column(kTrunkHalfCrouches, n);
  if (view.own.number == kOwnForm) return has_ball(now.action) ? kTrunkOfOneWithBall : kTrunkOfOne;
  if (form == Form::runs_on) return column(kTrunkRunsOn, n);
  std::array<float, kTrunkAngles> out = column(kTrunk, n);
  if (view.kmh > kFast) out[2] = std::min(out[2], kFastChest);
  return out;
}

std::array<float, kArmAngles> arm_of(Form form, int32_t own, bool strong, const RunningForm& now, const FormView& view) {
  size_t n = own >= 0 && own < static_cast<int32_t>(kArmForms) ? static_cast<size_t>(own) : 0;
  if (n == 4 && view.kmh < kArmsMove) n = 0;
  if (form == Form::crouches) return kArmCrouches;
  if (form == Form::half_crouches) return kArmHalfCrouches;
  if (view.own.number == kOwnForm) return has_ball(now.action) ? kArmOfOneWithBall : kArmOfOne;
  if (form == Form::runs_on) return column(kArmRunsOn, n == 5 && !strong ? 3 : n);
  const bool fast = view.kmh > kFast;
  return column(strong ? fast ? kStrongArmFast : kStrongArm : fast ? kWeakArmFast : kWeakArm, n);
}

void go_to(float& angle, float target, float most) { angle = angle < target ? std::min(angle + most, target) : std::max(angle - most, target); }

}  // namespace

void crouch_in_save(RunningForm& form, std::optional<float> height, float rate) {
  if (form.stance.state == LimbLead::State::off) {
    form.hips = {}, form.apart = 0, form.of_save = height.has_value();
    if (height) form.stance.begin(kFades, rate);
  }
  if (!form.of_save) return;
  if (height) form.hips = {0, *height, 0};
  else if (form.stance.leads()) form.stance.end(kFades, rate);
}

void next_form(RunningForm& form, const FormView& view, const anim::MotionInfo& info) {
  const int32_t action = form.action;
  if (saves_or_picks_up(action)) return;
  Asked asked = ask(form, view, info);
  stand_wide(form, asked.stance, view.rate);
  if (action == kOwnPose || view.arms_busy) asked.left = asked.right = false;

  const bool with_ball = asked.form != Form::runs_on && has_ball(action);
  const int32_t trunk = with_ball ? view.own.trunk_with_ball : view.own.trunk, arms = with_ball ? view.own.arms_with_ball : view.own.arms;
  const bool holds_head = (asked.form == Form::own || asked.form == Form::runs_on) && trunk == 4 && (action == kMoves || action == kWatches || action == kDribbles || action == kDribblesSteadily || action == kSkill);

  // Degrees a second. What is let go goes at another speed in an action with the ball.
  const bool at_ball = at_the_ball(action) || action == kSkill, dribbling = action == kDribbles || action == kSkill;
  const auto a_frame = [&](float degrees) { return degrees / view.rate; };
  anim::Bends& now = form.bends;
  {
    const bool shows = asked.trunk || holds_head;
    const std::array<float, kTrunkAngles> to = shows ? trunk_of(asked.form, trunk, form, view) : std::array<float, kTrunkAngles>{};
    const float most = a_frame(!shows && at_ball && !dribbling ? 108.0f : 27.0f);
    const std::array<float*, kTrunkAngles> angles{&now.hips_back, &now.belly_back, &now.chest_back, &now.neck_back, &now.head_back};
    if (!shows && std::all_of(angles.begin(), angles.end(), [](const float* a) { return *a == 0; })) now.turned = 0;   // a frame after the last one got there
    for (size_t n = 0; n < angles.size(); ++n) go_to(*angles[n], to[n], most);
  }
  for (const bool left : {true, false}) {
    anim::Bends::Arm& arm = now.arms[left ? 0 : 1];
    const bool shows = left ? asked.left : asked.right;
    const std::array<float, kArmAngles> to = shows ? arm_of(asked.form, arms, left == view.own.left_footed, form, view) : std::array<float, kArmAngles>{};
    const float most = a_frame(shows || !at_ball ? 108.0f : dribbling ? 72.0f : 144.0f);
    const std::array<float*, kArmAngles> angles{&arm.hand.turned, &arm.hand.ahead, &arm.hand.up, &arm.closed, &arm.up, &arm.turned, &arm.ahead};
    for (size_t n = 0; n < angles.size(); ++n) go_to(*angles[n], to[n], !shows && dribbling && n < 3 ? a_frame(27.0f) : most);   // his hands
  }
}

}  // namespace pes::match
