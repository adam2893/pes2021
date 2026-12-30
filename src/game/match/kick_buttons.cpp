#include "match/kick_buttons.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "match/kick_order.h"
#include "match/pitch_math.h"
#include "match/section_reader.h"

namespace pes::match {
namespace {
constexpr float kHoldsBall = 6.0f;   // seconds that a goalkeeper may keep the ball in his hands
constexpr float kClearanceGauge = 0.1f, kStickClearsAgain = 0.8f, kStickPoints = 0.1f, kSamePower = 0.00000011920929f;

struct Button {
  CommandKind kick;
  Pad::Button button;
  int32_t gauge_presses;   // the gauge grows during so many presses; 0: it does not
};
// In the order in which the original asks them.
constexpr std::array<Button, 5> kButtons{{{CommandKind::short_pass, Pad::short_pass, 1}, {CommandKind::long_pass, Pad::long_pass, 2}, {CommandKind::clear, Pad::shoot, 0},
                                          {CommandKind::shoot, Pad::shoot, 1}, {CommandKind::through_pass, Pad::through_pass, 1}}};

// 0x1408B0160: for a moment after a team mate's kick the same kind is shut, so that one press does not kick twice.
bool open_after(CommandKind kick, const KickMoment& m, float rate) {
  const auto past = [&](float seconds) { return static_cast<float>(m.frames_since_touch) > rate * seconds + 0.5f; };
  switch (kick) {
    case CommandKind::short_pass: return m.team_touch_kind != 1 || past(0.05f);
    case CommandKind::through_pass: return m.team_touch_kind != 2 || past(0.05f);
    case CommandKind::long_pass: return m.team_touch_kind != 3 || past(0.15f);
    default: return m.team_touch_kind != 4 || past(0.1f);
  }
}

class Pressed {
 public:
  // `muted`: another command goes out in this frame, before what a button has to say.
  Pressed(const Pad& pad, const KickMoment& moment, const KickGauge& gauge, float rate, KickPress& press, uint32_t before, bool muted)
      : pad_(pad), m_(moment), gauge_(gauge), rate_(rate), press_(press), fresh_(pad.buttons & ~before), muted_(muted) {}

  // The unit KickFeint, 0x14260DDA8: the button for a short pass while another kick is asked for. He pretends to kick, with the power
  // and the flags of the other one; a clearance has full power and none.
  PlayerCommand pretend() {
    const bool clears = press_.kick == CommandKind::clear;
    press_ = {.kick = CommandKind::kick_feint, .gauge = clears ? 1.0f : press_.gauge, .flags = clears ? 0 : press_.flags, .order = KickPress::sent, .given = CommandKind::kick_feint};
    store();
    return {.kind = press_.kick, .degrees = press_.sent_degrees, .strength = press_.sent_strength, .power = static_cast<int32_t>(press_.sent_power * 127.0f) & 0xFF, .flags = press_.sent_flags};
  }
  void settle_feint() {
    press_.order = KickPress::taken;
    if (!m_.waits && !m_.meets_ball()) press_ = {};
  }

  // The unit KeeperAutoPuntkick: without power, to the other goal.
  PlayerCommand punt() {
    press_ = {.kick = CommandKind::long_pass, .by_itself = KickPress::punts, .order = KickPress::sent, .given = CommandKind::long_pass};
    store();
    press_.sent_degrees = static_cast<int32_t>(m_.attack);
    return {.kind = press_.kick, .degrees = press_.sent_degrees, .strength = press_.sent_strength};
  }

  // `instead`: the button takes over from another one.
  PlayerCommand ask(const Button& b, bool instead) {
    if (press_.kick == b.kick) settle();
    if (press_.kick != CommandKind::none && press_.kick != b.kick) return {};
    const bool first = press_.kick == CommandKind::none;
    advance(b);
    if (first && press_.phase == 0) return {};
    CommandKind out = says(b, first && !instead);
    flags(b);
    if (muted_ && (out != CommandKind::none || press_.phase == 0)) {
      if (first) press_ = {};   // the press is lost
      return {};
    }
    if (press_.given != CommandKind::none && press_.given != CommandKind::clear) {
      if (changed()) store(), out = out == CommandKind::none ? press_.given : out;
    } else if (out != CommandKind::none && out != CommandKind::keep) {
      store();
    }
    if (press_.phase != 0) press_.kick = b.kick;
    if (out == CommandKind::none) return {};
    if (out == CommandKind::keep) return {.kind = out};
    if (press_.order == KickPress::not_sent) press_.order = KickPress::sent, press_.given = out;
    return {.kind = out, .degrees = press_.sent_degrees, .strength = press_.sent_strength, .power = static_cast<int32_t>(power() * 127.0f) & 0xFF, .flags = press_.sent_flags};
  }

  // 0x1408B35A0: a command reaches the player within a frame, and is done with when he neither waits to follow it nor has the ball still to meet.
  void settle() {
    if (press_.order == KickPress::sent) press_.order = KickPress::taken;
    const bool over = press_.order == KickPress::taken ? !m_.waits && !m_.keeps_the_word() : m_.other_touched;
    if (over) press_ = {};
  }

  bool muted() const { return muted_; }
  bool may_start(const Button& b) const {
    if ((fresh_ & b.button) == 0) return false;
    if (b.kick == CommandKind::shoot) return m_.forward >= 0.0f;
    if (b.kick == CommandKind::clear) return m_.forward < 0.0f;
    return true;
  }

 private:
  // 0x1408AC7A0
  void advance(const Button& b) {
    switch (press_.phase) {
      case 1: press_.phase = pad_.holds(b.button) ? 2 : 3; return;
      case 2:
        if (!pad_.holds(b.button) || press_.gauge >= 1.0f) press_.phase = 3;
        return;
      default: press_.phase = may_start(b) ? 1 : 0;
    }
  }

  // 0x1408AC9D0, 0x1408BA240
  void fill(const Button& b) {
    const float seconds = b.kick == CommandKind::shoot ? gauge_.shot : b.kick == CommandKind::long_pass ? gauge_.long_pass : b.kick == CommandKind::short_pass ? gauge_.short_pass : gauge_.through_pass;
    if (press_.presses <= b.gauge_presses) press_.gauge = seconds > 0.0f ? std::min(press_.gauge + 1.0f / (rate_ * seconds), 1.0f) : 1.0f;
    if (b.kick != CommandKind::long_pass) return;
    const int32_t before = press_.cross;
    if (press_.presses <= 1 && !m_.has_kicked() && !pad_.holds(Pad::manual) && (pad_.holds(Pad::modifier) || m_.crosses)) press_.cross = true;
    if (m_.has_kicked()) press_.cross = false;
    if (press_.cross != before) press_.order = KickPress::not_sent;
  }

  CommandKind released(const Button& b) const { return b.kick == CommandKind::long_pass && press_.cross ? CommandKind::cross : b.kick; }

  // 0x1408AC500
  CommandKind says(const Button& b, bool first) {
    const bool clears = b.kick == CommandKind::clear;
    switch (press_.phase) {
      case 1:
        press_.presses = std::min(press_.presses + 1, 255);
        if (clears) return press_.gauge = kClearanceGauge, CommandKind::clear;
        fill(b);
        return first ? CommandKind::keep : CommandKind::none;
      case 2:
        if (clears) return pad_.sticks[0].strength > kStickClearsAgain ? CommandKind::clear : CommandKind::none;
        fill(b);
        return !m_.in_hands && press_.order == KickPress::not_sent && press_.gauge > 0.0f ? released(b) : CommandKind::none;   // out of the hands only with the whole power
      case 3: return clears ? CommandKind::none : released(b);
      default: return CommandKind::none;
    }
  }

  // Slots 72 and 80 of the tables.
  void flags(const Button& b) {
    int32_t& f = press_.flags;
    if (press_.phase == 0 && press_.given == CommandKind::none) return;
    if (press_.phase == 1 && pad_.holds(Pad::manual)) f |= kKickManual;
    const bool holds = pad_.holds(b.button);
    const bool still = !m_.has_kicked(), steady = (fresh_ & Pad::steady) != 0 && !(m_.kicks() && m_.has_kicked());
    switch (b.kick) {
      case CommandKind::short_pass:
        if (still && holds && pad_.holds(Pad::modifier)) f |= kKickLifted;
        if (still && steady) f |= kKickSteady;
        break;
      case CommandKind::through_pass:
        if (holds && pad_.holds(Pad::modifier)) f |= kKickLifted;
        if (!holds && steady) f |= kKickSteady;
        break;
      case CommandKind::long_pass:
        if (press_.cross && press_.presses >= 2) f = (f | kKickLow) & ~kKickLifted;
        else if (holds && pad_.holds(Pad::steady)) f |= kKickLifted;
        if (!holds && steady) f |= kKickSteady;
        break;
      case CommandKind::shoot:
        if (holds && pad_.holds(Pad::modifier)) f |= kKickLifted;
        if (holds && pad_.holds(Pad::steady)) f |= kKickSteady;
        break;
      default: break;
    }
  }

  // 0x1408B3220: whether it has to be said again.
  bool changed() const { return press_.flags != press_.sent_flags || press_.gauge - press_.sent_power > kSamePower; }
  void store() {
    const Stick& stick = pad_.sticks[0];
    press_.sent_degrees = static_cast<int32_t>(stick.strength >= kStickPoints ? stick.direction : m_.facing) & 0x1FF;
    press_.sent_strength = static_cast<int32_t>(stick.strength * 127.0f) & 0xFF;
    press_.sent_power = press_.gauge, press_.sent_flags = press_.flags;
  }
  // 0x1408B1490: a clearance goes with full power, whatever its gauge.
  float power() const { return press_.kick == CommandKind::clear ? 1.0f : press_.sent_power; }

  const Pad& pad_;
  const KickMoment& m_;
  const KickGauge& gauge_;
  const float rate_;
  KickPress& press_;
  const uint32_t fresh_;
  const bool muted_;
};

PlayerCommand said_by_buttons(const Pad& pad, const KickMoment& moment, float rate, KickPress& press, uint32_t fresh, Pressed& pressed) {
  const auto open = [&](CommandKind kick) {
    if (moment.in_hands && (kick == CommandKind::shoot || kick == CommandKind::clear)) return false;
    return moment.owner || open_after(kick, moment, rate);
  };
  const auto gives_way = [](CommandKind kick) { return kick == CommandKind::long_pass || kick == CommandKind::shoot; };   // to the through pass, 0x1408B20D0
  const bool fresh_through = (fresh & Pad::through_pass) != 0;
  if (moment.stretched) return press = {}, PlayerCommand{};
  if (press.kick != CommandKind::none && (press.kick != CommandKind::short_pass || moment.in_hands) && press.kick != CommandKind::kick_feint && (fresh & Pad::short_pass) != 0 && !pressed.muted()) return pressed.pretend();
  if (press.kick == CommandKind::kick_feint) {
    pressed.settle_feint();
    if (press.kick != CommandKind::none && (fresh & (Pad::short_pass | Pad::long_pass | Pad::shoot | Pad::through_pass)) == 0) return {};
  }
  PlayerCommand out;
  const auto ask = [&](const Button& b) {
    const bool instead = (b.kick == CommandKind::through_pass && fresh_through && gives_way(press.kick)) || (press.kick == CommandKind::kick_feint && pressed.may_start(b));
    if (instead) press = {};
    if (const PlayerCommand said = pressed.ask(b, instead); out.kind == CommandKind::none) out = said;
  };
  // 0x1408B08A0, 0x1408B0160: while one button has the word the others are not asked, unless the button for a steady kick is held.
  if (const CommandKind has = press.kick; has != CommandKind::none && has != CommandKind::kick_feint && !pad.holds(Pad::steady)) {
    if (gives_way(has)) ask(kButtons.back());
    for (const Button& b : kButtons) {
      if (b.kick == has && press.kick == has) ask(b);
    }
    return out;
  }
  for (const Button& b : kButtons) {
    if (open(b.kick)) ask(b);
    else if (press.kick == b.kick) press = {};
  }
  return out;
}
}  // namespace

KickGauge decode_kick_gauge(std::span<const uint8_t> section) {
  SectionReader r(section);
  float other = 0;
  KickGauge g;
  for (int i = 0; i < 12; ++i) r.read(other);
  r.read(g.cross);
  for (int i = 0; i < 4; ++i) r.read(other);   // the same for restarts
  r.read(g.long_pass), r.read(g.shot), r.read(g.short_pass), r.read(g.through_pass);
  return g;
}

bool crosses_from(const Vec3& place, float side, const PitchMeasures& pitch) {
  return side * place.x >= pitch.penalty_area_x || angle(side > 0.0f ? 90.0f : 270.0f, direction(place, {pitch.penalty_area_x * side, 0, 0})) >= 78.0f;
}

PlayerCommand kick_command_from(const Pad& pad, const KickMoment& moment, const KickGauge& gauge, float rate, KickPress& press, uint32_t buttons_before) {
  if (!moment.may_kick) return press = {}, PlayerCommand{};
  const bool drops = moment.in_hands && moment.lets_go && !at_the_ball(moment.action);
  const PlayerCommand drop{.kind = drops ? CommandKind::drops_ball : CommandKind::none};
  Pressed pressed(pad, moment, gauge, rate, press, buttons_before, drops);
  const bool punted = press.by_itself == KickPress::punts;
  if (punted) pressed.settle();
  if (press.by_itself == KickPress::punts) return drop;
  const bool due = moment.in_hands && moment.action != kDropsBall && press.kick == CommandKind::none && static_cast<float>(moment.frames_since_touch) > kHoldsBall * rate && press.by_itself != KickPress::unheard;
  if (due && !drops) return pressed.punt();
  const PlayerCommand said = punted && !pad.holds(Pad::steady) ? PlayerCommand{} : said_by_buttons(pad, moment, rate, press, pad.buttons & ~buttons_before, pressed);
  press.by_itself = due && !punted ? KickPress::unheard : KickPress::no;
  return said.kind != CommandKind::none ? said : drop;
}

}  // namespace pes::match
