#include "match/skill_gestures.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <stdexcept>
#include <string_view>

#include "match/pitch_math.h"

namespace pes::match {
namespace {
using Kind = SkillGesture::Kind;
using Step = SkillGesture::Step;
constexpr float kOneOfEight = 22.5f, kStickOut = 0.7f, kSteady = 4.0f, kBackAgain = 150.0f, kSameWay = 30.0f;
constexpr int32_t kNoLimit = 255;
constexpr float kNoWay = -1.0f;

float wrapped(float degrees) { return math::wrapped_degrees(degrees); }
float turn(float from, float to) { return math::turn(from, to); }   // both wrapped
float sense(float turned) { return turned >= 0.0f ? 1.0f : -1.0f; }

// A place in the past, in frames before now, and the way of the stick there. No gesture: age -1.
struct Found {
  int32_t age = -1;
  float way = kNoWay;
};
Found counted(int32_t frames, int32_t most, Found where) {
  if (frames < 0 || (most < kNoLimit && frames > most)) return {};
  return where;
}

class Search {
 public:
  Search(const PadHistory& held, float front, bool mirrored, int32_t frames) : held_(held), front_(front), mirrored_(mirrored), last_(frames - 1) {}

  // 0x140A5F5B0: from the last step of the gesture back to the first.
  std::optional<float> find(const SkillGesture& gesture) const {
    Found at{.age = 0};
    float way = kNoWay;
    std::vector<const Step*> circle;
    for (auto step = gesture.steps.rbegin(); step != gesture.steps.rend(); ++step) {
      if (step->kind == Kind::circle_left || step->kind == Kind::circle_right) {
        circle.push_back(&*step);
        continue;
      }
      if (step->kind == Kind::circle_begins) {
        circle.push_back(&*step);
        at = circled(circle, at.age, way >= 0.0f);
        circle.clear();
      } else {
        at = step->stick < 0 ? buttons(*step, at.age) : stick(*step, at.age);
      }
      if (at.age < 0) return std::nullopt;
      if (way < 0.0f) way = at.way;
    }
    return way;
  }

 private:
  bool holds(const Step& step, int32_t age) const { return (held_.ago(age).buttons & step.buttons) == step.buttons; }
  const Stick& stick_of(const Step& step, int32_t age) const { return held_.ago(age).sticks[static_cast<size_t>(step.stick)]; }

  Found buttons(const Step& step, int32_t age) const {
    const int32_t most = step.most_frames;
    int32_t frames = 0;
    switch (step.kind) {
      case Kind::press:   // 0x140A5DE40
        for (; age < last_ && holds(step, age); ++age) ++frames;
        return frames > 0 ? counted(frames, most == 0 ? PadHistory::kFrames : most, {.age = age}) : Found{};
      case Kind::click:   // 0x140A5D470
      case Kind::pull:    // 0x140A5E700
      case Kind::click_interval:  // 0x140A5D550
        for (; age < last_; ++age, ++frames) {
          const uint32_t now = held_.ago(age).buttons, before = held_.ago(age + 1).buttons;
          const uint32_t changed = step.kind == Kind::pull ? ~now & before : ~before & now;
          if ((changed & step.buttons) == step.buttons) return counted(frames, most, {.age = step.kind == Kind::click_interval ? age : age + 1});
        }
        return {};
      case Kind::press_interval:  // 0x140A5DF10
        for (; age < last_; ++age, ++frames)
          if (holds(step, age)) return counted(frames, most, {.age = age});
        return {};
      case Kind::neutral:  // 0x140A5DC90
        return age < last_ && !holds(step, age) ? Found{.age = age} : Found{};
      default: return {};
    }
  }

  Found stick(const Step& step, int32_t age) const {
    const int32_t most = step.most_frames;
    int32_t frames = 0;
    Found out;
    switch (step.kind) {
      case Kind::press: {   // 0x140A5DFD0: held out, and held still
        bool out_there = false;
        float held_at = 0;
        for (; age < last_; ++age, ++frames) {
          const Stick& now = stick_of(step, age);
          if (!(now.strength > step.strength)) break;
          const float way = wrapped(now.direction);
          if (!(exactly(step) || !out_there ? points(step, way) : std::fabs(turn(held_at, way)) <= kSteady)) break;
          if (!out_there) out_there = true, held_at = way;
          if (out.way < 0.0f) out.way = now.direction;
        }
        if (frames == 0 || frames > (most == 0 ? PadHistory::kFrames : most)) return {};
        out.age = age;
        return out;
      }
      case Kind::click:   // 0x140A5D650: moved out, and still out
        for (; age < last_; ++age, ++frames) {
          const Stick &now = stick_of(step, age), &before = stick_of(step, age + 1);
          if (!(now.strength > step.strength)) return {};
          if (before.strength <= step.strength) return points(step, wrapped(now.direction)) && frames <= most ? Found{age + 1, now.direction} : Found{};
        }
        return {};
      case Kind::pull:    // 0x140A5E8E0: let go, and still at rest
        for (; age < last_; ++age, ++frames) {
          const Stick &now = stick_of(step, age), &before = stick_of(step, age + 1);
          if (!(before.strength > step.strength)) return {};
          if (now.strength <= step.strength) return points(step, wrapped(before.direction)) && frames <= most ? Found{age + 1, before.direction} : Found{};
        }
        return {};
      case Kind::press_interval:  // 0x140A5E3B0: the last time that it was out for two frames
        for (; age < last_; ++age, ++frames) {
          const Stick &now = stick_of(step, age), &before = stick_of(step, age + 1);
          if (now.strength > step.strength && before.strength > step.strength && points(step, wrapped(now.direction))) return counted(frames, most, {age, now.direction});
        }
        return {};
      case Kind::push_pull: {     // 0x140A5EEE0: out and back again
        float pushed = 0;
        for (; age < last_; ++age) {
          const Stick &now = stick_of(step, age), &before = stick_of(step, age + 1);
          if (frames == 0) {      // the end of it first: at rest now, out before
            if (!(now.strength <= step.strength && before.strength > step.strength)) return {};
            pushed = before.direction;
            if (!points(step, wrapped(pushed))) return {};
          } else {
            const float off = std::fabs(turn(wrapped(pushed), wrapped(now.direction)));
            if (off > kSameWay && off < kBackAgain) return {};
            if ((now.strength > step.strength && before.strength <= step.strength) || off > kBackAgain) return {age + 1, pushed};
          }
          if (++frames > most) return {};
        }
        return {};
      }
      case Kind::neutral:   // 0x140A5DD40: not let go just now
        for (int32_t at = age; at < last_; ++at) {
          if (stick_of(step, at).strength == 0.0f && stick_of(step, at + 1).strength > 0.0f) return {};
          if (++frames > most) return {.age = age};
        }
        return {};
      default: return {};
    }
  }

  static bool exactly(const Step& step) { return step.low == 0.0f && step.high == 0.0f; }
  float side() const { return mirrored_ ? -1.0f : 1.0f; }
  float way_of(const Step& step) const { return wrapped(side() * step.way + wrapped(front_)); }  // 0x140A5D250
  bool points(const Step& step, float way) const { return points(step, way, way_of(step)); }
  bool points(const Step& step, float way, float middle) const {
    if (exactly(step)) return std::fabs(turn(middle, way)) <= kOneOfEight;
    const float half = (step.high - step.low) * 0.5f;
    return std::fabs(turn(wrapped(((mirrored_ ? -step.high : step.low) + middle) + half), way)) <= half;
  }

  struct Beginning {
    int32_t age = -1;
    float way = 0, last_way = 0;   // where the stick went out, and where it was last
    bool anywhere = false;
  };
  // 0x140A5CC80: where the stick left its middle for the circle.
  Beginning beginning(const std::vector<const Step*>& circle, int32_t age) const {
    const Step& first = *circle.back();
    int32_t most = 0, frames = 0;
    for (size_t i = 0; i + 1 < circle.size(); ++i) most += circle[i]->most_frames;
    Beginning out;
    bool seen = false;
    for (; age < last_; ++age) {
      const Stick &now = stick_of(first, age), &before = stick_of(first, age + 1);
      if (!seen) {
        if (before.strength > kStickOut) seen = true, out.last_way = wrapped((now.strength > kStickOut ? now : before).direction);
      } else if (now.strength > kStickOut && before.strength <= kStickOut) {
        const float way = wrapped(now.direction);
        if (points(first, way)) {
          out.age = age;
          out.anywhere = !exactly(first) && (first.high - first.low) * 0.5f >= 180.0f;
          out.way = out.anywhere ? way : way_of(first);
        }
        return out;
      }
      if (++frames > most) return out;
    }
    return out;
  }

  // 0x140A5F9C0: a circle or parts of one, followed forwards from its beginning. `circle`: the last part first, the beginning at the end.
  Found circled(const std::vector<const Step*>& circle, int32_t start, bool let_go_before) const {
    if (circle.size() < 2) return {};
    const Beginning from = beginning(circle, start);
    if (from.age < 0) return {};
    size_t part = circle.size() - 2;
    const Step* step = circle[part];
    const auto round = [](const Step& s) { return s.kind == Kind::circle_left ? 1.0f : -1.0f; };
    float round_now = round(*step), goal = from.anywhere ? from.way : way_of(*step), last_eighth = from.way;
    float eighth = side() * 45.0f * round_now, next = wrapped(wrapped(from.way) + eighth);
    float whole = std::fabs(turn(from.way, goal));
    if (whole == 0.0f || (whole != 180.0f && sense(turn(from.way, goal)) != round_now * side())) whole = 360.0f;
    const auto limits = [&](float degrees, float& most, float& least) {
      if (step->kind == Kind::circle_left) most = degrees + step->high, least = degrees + step->low;
      else most = degrees - step->low, least = degrees - step->high;
    };
    float most = 0, least = 0, turned = 0, turns = 0;
    limits(whole, most, least);
    bool let_go = false;
    int32_t frames = 0;
    const size_t source = static_cast<size_t>(circle.back()->stick);
    for (int32_t age = from.age; age > 0;) {
      const Stick &before = held_.ago(age).sticks[source], &now = held_.ago(--age).sticks[source];
      float way = wrapped(now.direction);
      const float way_before = wrapped(before.direction);
      if (now.strength > kStickOut && before.strength > kStickOut) {
        const float asked = round_now * side();
        if (turns == 0.0f) turns = asked;
        else if (turns != asked) return {};
        if (sense(turn(way_before, way)) == asked) {
          const float past = turn(next, way);
          if (std::fabs(past) <= kOneOfEight) {
            const float by = turn(last_eighth, next);
            last_eighth = next, next = wrapped(next + eighth);
            turned = (std::fabs(by) + turned) + 1.0f;
          } else if (sense(past) == asked) {
            return {};
          }
        }
      } else {
        let_go = true, way = way_before;
      }
      if (++frames >= step->most_frames) return {};
      if (turned <= 0.0f) continue;
      if (!points(*step, way, goal)) {
        if (turned >= most) return {};
        continue;
      }
      if (part != 0) {
        const float reached = goal;
        last_eighth = reached;
        step = circle[--part];
        round_now = round(*step);
        goal = way_of(*step), frames = 0, turned = 0, turns = 0;
        eighth = std::fabs(eighth) * round_now * side(), next = wrapped(wrapped(reached) + eighth);
        const float ahead = turn(reached, goal);
        float degrees = std::fabs(ahead);
        // Compared without the side: mirrored circles take the long way round here. So in the original.
        if (degrees != 0.0f && degrees != 180.0f && sense(ahead) != round_now) degrees = 360.0f - least;
        limits(degrees, most, least);
        continue;
      }
      if (turned >= least && (let_go || let_go_before)) return {from.age + 1, from.last_way};
      if (most >= 360.0f && turned >= 360.0f) return {from.age + 1, wrapped(front_)};
    }
    return {};
  }

  const PadHistory& held_;
  float front_;
  bool mirrored_;
  int32_t last_;
};

// 0x1408B52F0
bool open_to(int32_t number, bool one_stick, bool strict) {
  if (!one_stick) return number > 7;
  if (number == 6 || number == 7) return !strict;
  for (const int32_t n : {2, 3, 4, 5, 14, 16, 22, 23, 26, 41, 43})
    if (n == number) return true;
  return false;
}
bool steps(int32_t number) { return number == 14 || number == 16; }
bool needs_ball_near(int32_t number) { return (number >= 8 && number <= 11) || (number >= 41 && number <= 43); }
}  // namespace

std::optional<PlayerCommand> skill_command_from(const PadHistory& held, const SkillGestures& gestures, const SkillMoment& moment, const SkillConstants& constants, SkillSearch& search) {
  search.frames = std::min(search.frames + 1, PadHistory::kFrames);
  if (moment.action == 16 || moment.action == 20 || moment.action == 21) search.frames_steps_on = 0;  // he staggers or dodges
  else search.frames_steps_on = std::min(search.frames_steps_on + 1, PadHistory::kFrames);
  if (held.ago(0).holds(Pad::modifier)) return std::nullopt;
  for (const SkillGesture& gesture : gestures.list) {
    const int32_t n = gesture.number;
    if (!open_to(n, moment.one_stick, constants.strict) || (needs_ball_near(n) && !moment.ball_near) || ((n == 30 || n == 31) && !moment.stands)) continue;
    const int32_t frames = !steps(n) ? search.frames : constants.strict ? search.frames_steps_on : std::min(moment.frames_since_touch, search.frames_steps_on);
    // A left-footed player's moves are mirrored; one that exists for both sides says itself which side it is.
    const bool mirrored = moment.left_footed && !gesture.both_sides && (n < 2 || n > 7);
    for (const bool other : {false, true}) {
      if (other && !gesture.both_sides) break;
      if (const std::optional<float> way = Search(held, moment.facing, mirrored != other, frames).find(gesture)) {
        if (constants.strict && steps(n)) search.frames_steps_on = 0;
        return PlayerCommand{.kind = CommandKind::skill, .degrees = static_cast<int32_t>(wrapped(*way < 0.0f ? moment.facing : *way)) & 0x1FF, .strength = 127, .skill = n, .other_side = other};
      }
    }
  }
  return std::nullopt;
}

namespace {
struct NamedNumber {
  std::string_view name;
  int32_t number;
};
// In the order of the original's numbers, 0x1434A5760.
constexpr std::array<std::string_view, 44> kSkillNames{
    "AUTO", "AUTO_PULL", "SEMIAUTO_FRONT", "SEMIAUTO_LEFT", "SEMIAUTO_RIGHT", "SEMIAUTO_BACK", "SEMIAUTO_LEFT_PULL", "SEMIAUTO_RIGHT_PULL", "SCISSORS_IN", "SCISSORS_OUT",
    "SCISSORS_OUT_LOOP", "BODYFAKE", "KICKFEINT", "KICKCANCEL", "BURST", "MEIALUA", "NUTMEG", "DOUBLETOUCH", "ERACICO", "ERACICO_REVERSE", "ROULETTE", "STEP_KICK", "KICK_OUT",
    "KICK_OUT_DASH", "DRAWOPENCLOSE", "L_FEINT", "HEELLIFT", "ONETIME", "INOUT", "OUTIN", "LABOBA", "SLIDERABONA", "STEPOVER_PULLTHROUGH", "KICK_NUTMEG", "ELASTICOTURN", "SHAKEFOOT",
    "PARRY_SIDE", "PARRY_SIDETURN", "PARRY_BACK", "PARRY_BACKTURN", "SLIDE_PARRY", "NO_TOUCH", "NO_TOUCH_REV", "NO_TOUCH_AUTO"};
// R1, R2 and R3 from the table at run time; the left ones probable.
constexpr std::array<NamedNumber, 6> kButtonNames{{{"R1", Pad::sprint}, {"R2", Pad::steady}, {"R3", Pad::close}, {"L1", Pad::modifier}, {"L2", Pad::manual}, {"L3", 1 << 20}}};
constexpr std::array<NamedNumber, 13> kKindNames{{{"COMMAND_PAD_PRESS", int32_t(Kind::press)}, {"COMMAND_STICK_PRESS", int32_t(Kind::press)}, {"COMMAND_PAD_CLICK", int32_t(Kind::click)},
    {"COMMAND_STICK_CLICK", int32_t(Kind::click)}, {"COMMAND_PAD_PULL", int32_t(Kind::pull)}, {"COMMAND_PAD_PUSH_PULL", int32_t(Kind::push_pull)}, {"COMMAND_PAD_NEUTRAL", int32_t(Kind::neutral)},
    {"COMMAND_STICK_NEUTRAL", int32_t(Kind::neutral)}, {"COMMAND_PAD_PRESS_INTERVAL", int32_t(Kind::press_interval)}, {"COMMAND_PAD_CLICK_INTERVAL", int32_t(Kind::click_interval)},
    {"COMMAND_PAD_STICK_ROTATION_INIT", int32_t(Kind::circle_begins)}, {"COMMAND_PAD_STICK_ROTATION_DATA_L", int32_t(Kind::circle_left)}, {"COMMAND_PAD_STICK_ROTATION_DATA_R", int32_t(Kind::circle_right)}}};
constexpr size_t kSteps = 6, kStepBytes = 32, kRowBytes = 24, kRowsAt = 28;
constexpr float kStickStrength = 0.8f;  // of a step that names none; not in the file

class Texts {
 public:
  explicit Texts(std::span<const uint8_t> section) : bytes_(section) {}
  size_t size() const { return bytes_.size(); }
  uint32_t word(size_t at) const {
    if (bytes_.size() < 4 || at > bytes_.size() - 4) throw std::runtime_error("skill gestures: read outside the section");
    return static_cast<uint32_t>(bytes_[at]) | static_cast<uint32_t>(bytes_[at + 1]) << 8 | static_cast<uint32_t>(bytes_[at + 2]) << 16 | static_cast<uint32_t>(bytes_[at + 3]) << 24;
  }
  float number(size_t at) const { return std::bit_cast<float>(word(at)); }
  std::string_view text(size_t at) const {
    const size_t from = word(at);
    if (from >= bytes_.size()) throw std::runtime_error("skill gestures: a name outside the section");
    const auto end = std::find(bytes_.begin() + static_cast<std::ptrdiff_t>(from), bytes_.end(), uint8_t{0});
    return {reinterpret_cast<const char*>(bytes_.data()) + from, static_cast<size_t>(end - bytes_.begin()) - from};
  }

 private:
  std::span<const uint8_t> bytes_;
};

template <size_t N>
std::optional<int32_t> number_of(const std::array<NamedNumber, N>& names, std::string_view name) {
  for (const NamedNumber& n : names)
    if (n.name == name) return n.number;
  return std::nullopt;
}
}  // namespace

SkillGestures decode_skill_gestures(std::span<const uint8_t> section, float rate) {
  constexpr std::string_view kPrefix = "FEINT_KIND_";
  const Texts in(section);
  SkillGestures out;
  // After the last row the word for a name is 0.
  for (size_t row = in.word(kRowsAt); row + kRowBytes <= section.size() && in.word(row) != 0; row += kRowBytes) {
    if (in.word(row + 8) == 0) continue;  // switched off
    const std::string_view name = in.text(row + 12);
    const auto known = std::find(kSkillNames.begin(), kSkillNames.end(), name.starts_with(kPrefix) ? name.substr(kPrefix.size()) : name);
    SkillGesture gesture{.number = static_cast<int32_t>(known - kSkillNames.begin()), .both_sides = in.word(row + 20) != 0, .steps = {}};
    bool complete = known != kSkillNames.end();
    for (size_t k = 0, at = in.word(row + 4); k < kSteps; ++k, at += kStepBytes) {
      const std::string_view source = in.text(at + 12), kind = in.text(at + 24);
      if (source.starts_with('-')) break;
      Step step;
      const float strength = in.number(at + 20);
      step.way = in.number(at), step.high = in.number(at + 4), step.low = in.number(at + 8), step.strength = strength < 0.0f ? kStickStrength : strength;
      step.most_frames = static_cast<int32_t>(rate * in.number(at + 28));
      if (source.starts_with("STICK_")) step.stick = source == "STICK_R" ? 1 : 0;
      else if (const auto button = number_of(kButtonNames, source)) step.buttons = static_cast<uint32_t>(*button);
      else complete = false;
      const std::optional<int32_t> found = number_of(kKindNames, kind);
      complete = complete && found.has_value();
      if (found) step.kind = static_cast<Kind>(*found);
      gesture.steps.push_back(step);
    }
    if (complete) out.list.push_back(std::move(gesture));
    else out.left_out.emplace_back(name);
  }
  return out;
}

}  // namespace pes::match
