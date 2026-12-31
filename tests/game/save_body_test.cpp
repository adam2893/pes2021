// How a goalkeeper's arms, trunk and hands follow the ball in a save. Needs no game data: movements are named by number only.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <optional>
#include <utility>

#include "match/running_form.h"
#include "match/save_hands.h"
#include "match/save_recoil.h"

using namespace pes::match;

namespace {
int fails = 0;
#define CHECK(x) ((x) ? void() : void((std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x), ++fails)))

constexpr float kRate = 54.0f;
constexpr int32_t kChest = 8, kLeft = 14, kRight = 18;
using Arms = SaveRecoil::Arms;
using Side = SaveRecoil::Side;

void leads() {
  LimbLead lead;
  CHECK(lead.next_share() == 0);
  lead.begin(0.1f, kRate);
  float last = 0;
  int frames = 0;
  for (; lead.state != LimbLead::State::on; ++frames) {
    const float share = lead.next_share();
    CHECK(share >= last && share <= 1);
    last = share;
  }
  CHECK(frames == 7 && last == 1);     // 5.4 frames, and one more until it counts as there
  lead.end(0.1f, kRate);
  CHECK(lead.next_share() < 1 && !lead.leads());
  lead.begin(0.1f, kRate);             // it turns round where it is
  CHECK(lead.next_share() > 0.9f);
}

// A dive in which the right hand beats a hard ball aside: that arm gives way at once and comes back.
pes::anim::Bends bends_of(SaveRecoil& r, int32_t clip, bool mirrored) {
  pes::anim::Bends bends;
  next_bends(r, clip, mirrored, bends);
  return bends;
}

void arms_give_way() {
  RecoilSituation s{.kind = SaveKind::deflects, .wanted = {3, 2, 1}, .clip = 1400, .part = kRight, .since_touch = 0, .touched = kRight, .ball_kmh = 100.0f, .rate = kRate};
  s.off_palm = {0, 0, 0.3f};
  MatchRandom random{1};
  SaveRecoil r{.side = Side::none};
  move_arms(r, s, random);
  CHECK(r.arms_way == Arms::give_way && r.side == Side::right && r.arms_change == 0.5f && r.arms_most == 1.0f);
  for (const auto [touched, gives] : {std::pair{kRight - 1, true}, {kRight - 4, false}, {58, false}}) {   // the forearm, the other hand; 58: only drawn to it
    s.touched = touched;
    SaveRecoil of;
    of.side = Side::none, move_arms(of, s, random);
    CHECK((of.arms_change > 0) == gives);
  }
  s.touched = kRight;
  float most = 0;
  int frames = 0;
  s.since_touch = 1;
  do {
    pes::anim::Bends bends;
    next_bends(r, s.clip, false, bends);
    CHECK(bends.arms[0].ahead == 0 && bends.arms[0].closed == 0 && bends.arms[1].ahead <= 0);
    most = std::max(most, -bends.arms[1].ahead);
    move_arms(r, s, random);
  } while (r.arms > 0 && ++frames < 100);
  CHECK(most == 20.0f && frames > 5 && frames < 20);

  RecoilSituation slow = s;
  slow.since_touch = 0, slow.ball_kmh = 10.0f;
  SaveRecoil still{.side = Side::none};
  move_arms(still, slow, random);
  CHECK(bends_of(still, s.clip, false).arms[1].ahead == 0 || still.arms_most == 0);
}

void trunk_leans() {
  RecoilSituation s{.kind = SaveKind::blocks, .part = kChest, .since_touch = 0, .touched = kChest, .head = {50, 1.7f, 0}, .belly = {50, 1, 0}, .to_post = 3, .rate = kRate};
  const auto after = [](const RecoilSituation& of) { SaveRecoil r; MatchRandom random{1}; move_trunk(r, of, random); return r.trunk_change; };
  CHECK(after(s) == 0.2f);
  s.touched = kRight;
  CHECK(after(s) == 0);                 // a block with the hand
  s.touched = kChest;
  s.since_touch = 2;
  CHECK(after(s) == 0);
  s.since_touch = 0;
  SaveRecoil r;
  MatchRandom random{1};
  move_trunk(r, s, random);
  const pes::anim::Bends bends = bends_of(r, 1400, false);
  CHECK(bends.hips_back == 1.0f && bends.belly_back > 0 && bends.belly_back == bends.chest_back);
  s.head.y = 0.2f;                      // so near the ground he stops leaning back
  move_trunk(r, s, random);
  CHECK(r.trunk_change == -0.2f);

  // A shot flies past behind him: he looks round after it, mirrored to the other side.
  RecoilSituation late{.kind = SaveKind::deflects, .wanted = {3, 8, 1}, .clip = 1563, .late_block = true, .head = {50, 1.7f, 0}, .belly = {50, 1, 0}, .to_post = 3, .passes_him = true, .rate = kRate};
  int turning = 0;
  for (int i = 0; i < 300; ++i) {
    SaveRecoil of;
    move_trunk(of, late, random);
    CHECK(of.trunk_change == 0.1f);
    of.trunk = 1;
    const float right = bends_of(of, late.clip, false).turned, left = bends_of(of, late.clip, true).turned;
    CHECK(right == -left && (right == 0 || right == 8.0f));
    turning += right != 0;
  }
  CHECK(turning > 150 && turning < 250);   // two times of three
}

void misjudges() {
  MatchRandom random{7};
  const uint32_t first = random.state;
  CHECK(misjudged_height(SaveKind::deflects, false, 0, 3, 0, true, kRate, random) == 0 && random.state == first);
  CHECK(misjudged_height(SaveKind::catches, false, 2, 3, 0, true, kRate, random) == 0 && random.state == first);
  for (int i = 0; i < 200; ++i) {
    const float knuckle = misjudged_height(SaveKind::deflects, false, 2, 3, 0, true, kRate, random), penalty = misjudged_height(SaveKind::deflects, true, 0, 3, 100, false, kRate, random);
    CHECK(knuckle <= 0 && knuckle >= -0.0401f && std::fabs(penalty) < 0.1001f);
    CHECK(std::fabs(misjudged_height(SaveKind::deflects, true, 0, 3, 0, false, kRate, random)) < 0.0301f && std::fabs(misjudged_height(SaveKind::deflects, true, 0, 1, 100, false, kRate, random)) < 0.01001f);
  }
}

// A save from its last tenth of a second before the ball to the end of the lead.
void hands_go_to_the_ball() {
  BallPath ball{};
  for (const auto [kind, clip, part] : {std::tuple{SaveKind::catches, 1366, kLeft}, {SaveKind::deflects, 1400, kRight}}) {
    RecoilSituation save{.kind = kind, .wanted = {3, 2, 1}, .clip = clip, .part = part, .rate = kRate};
    HandsSituation s{.save = save, .ball = ball, .step = 2, .until = 30, .planned = 30, .touch = 0.6f};
    s.place = {50, 0, 0}, s.meets = {50.1f, 1.0f, 1.0f}, s.hands_then = {50.0f, 1.0f, 1.0f}, s.hands = {Vec3{50.2f, 1.0f, 0.9f}, Vec3{49.9f, 1.0f, 0.9f}}, s.chest = {50, 1.2f, 0.2f};
    SaveHands h;
    int begun = 0, let_go = 0;
    float most = 0;
    for (int32_t frame = 10; frame < 60; ++frame) {
      s.since = frame, s.touched = frame == 30, s.step = frame > 30 ? 3 : 2, save.to_touch = static_cast<float>(30 - frame) / kRate;
      begin_hands(h, s);
      const HandsOrder order = lead_hands(h, s);
      const bool leads = order.leads[0] || order.leads[1];
      if (leads && begun == 0) begun = frame;
      if (!leads && begun != 0 && let_go == 0) let_go = frame;
      if (!leads) continue;
      const size_t at_ball = part == kLeft ? 0 : 1;
      most = std::max(most, order.weights[at_ball]);
      CHECK(pes::math::length(order.targets[at_ball] - s.meets) <= pes::math::length(s.hands[at_ball] - s.meets) + 1e-4f);
      if (kind == SaveKind::deflects) CHECK(order.weights[0] == 0);       // the other arm stays with the movement
      else CHECK(order.weights[0] == order.weights[1]);
    }
    CHECK(begun >= 21 && begun <= 25 && let_go > 30 && let_go < 40 && most > 0.75f);
    // Asked once only.
    s.since = 24;
    const SaveHands before = h;
    begin_hands(h, s);
    CHECK(h.change == before.change && h.share == before.share);
  }
  // A ball at the chest is none for the hands.
  RecoilSituation save{.part = kChest, .rate = kRate};
  HandsSituation s{.save = save, .ball = ball, .since = 24, .until = 30, .planned = 30};
  SaveHands h;
  begin_hands(h, s);
  const std::array<bool, 2> leads = lead_hands(h, s).leads;
  CHECK(!h.begun && !leads[0] && !leads[1]);
}

// The hips go down once and come up again, and a wide stance that was there before is left alone.
void hips_go_down() {
  SaveCrouch crouch;
  begin_crouch(crouch, {.reach = 1, .height = 11, .depth = 0}, 1390, 8);
  RunningForm form;
  float lowest = 0;
  int32_t frames = 0;
  do {
    go_on(crouch), ++frames;
    crouch_in_save(form, crouch.share > 0 ? std::optional(crouch.height) : std::nullopt, kRate);
    lowest = std::min(lowest, form.hips.y);
  } while (crouch.share > 0 && frames < 100);
  CHECK(std::fabs(lowest + 0.15f) < 1e-4f && frames == 17);
  CHECK(form.of_save && !form.stance.leads());
  begin_crouch(crouch, {.reach = 1, .height = 2, .depth = 0}, 1390, 8);
  CHECK(crouch.to == 0);
  RunningForm wide;
  wide.stance.begin(0.1f, kRate), wide.hips.y = -0.05f;
  crouch_in_save(wide, -0.1f, kRate), crouch_in_save(wide, {}, kRate);
  CHECK(wide.hips.y == -0.05f && wide.stance.leads());
}

}  // namespace

int main() {
  leads(), arms_give_way(), trunk_leans(), misjudges(), hands_go_to_the_ball(), hips_go_down();
  std::printf("save_body: %d failures\n", fails);
  return fails != 0;
}
