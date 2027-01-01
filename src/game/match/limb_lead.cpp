#include "match/limb_lead.h"

#include <algorithm>

namespace pes::match {

void LimbLead::begin(float seconds, float rate) {
  if (seconds <= 0) {
    state = State::on;
    return;
  }
  const float shown = state == State::going ? 1.0f - std::clamp(age / length, 0.0f, 1.0f) : 0.0f;
  length = std::max(seconds * rate, rate / 300.0f);
  age = shown * length, state = State::coming;
}

void LimbLead::end(float seconds, float rate) {
  if (seconds <= 0) {
    state = State::off;
    return;
  }
  const float hidden = state == State::coming ? 1.0f - std::clamp(age / length, 0.0f, 1.0f) : 0.0f;
  length = std::max(seconds * rate, rate / 300.0f);
  age = hidden * length, state = State::going;
}

float LimbLead::next_share() {
  // What has come or gone completely is still on its way until the next frame.
  if (state == State::coming && age >= length) state = State::on;
  if (state == State::going && age >= length) state = State::off;
  if (state == State::off) return 0.0f;
  if (state == State::on) return weight;
  age = std::min(age + 1.0f, length);
  const float share = age / length;
  return (state == State::coming ? share : 1.0f - share) * weight;
}

}  // namespace pes::match
