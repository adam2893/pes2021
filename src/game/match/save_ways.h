// What a goalkeeper can do about the ball: the answers that his decision (save_decision.h) asks for.
// Source: PES2021.exe 1.01.00, 0x14058F220 (fast ball), 0x14058F430 (holds it), 0x140586A10 (timing), 0x14058EC10 (snaps), 0x140587A60 (loose ball), 0x140506BA0 (sees it off).
// fidelity: exact against the original functions run in the emulation oracle, with made-up situations (save_ways_check.py). The blocks and the kicks have their own files,
// save_block.h, save_late_block.h and save_clear.h; the dive at a penalty is in save_dive.h.
#pragma once

#include <optional>

#include "match/save_block.h"
#include "match/save_clear.h"
#include "match/save_dive.h"
#include "match/save_late_block.h"

namespace pes::match {

class KeeperWays final : public SaveWays {
 public:
  // All of the same frame. `picks_up`: he may begin to bend down for the ball and choose_pick_up finds a movement for it.
  KeeperWays(const SaveSituation& situation, const SaveJudgeView& look, const SaveDecisionView& decision, bool picks_up, KickTrial kick);

  const SavePlan& plan(int32_t last, bool thorough) override;
  bool planned() const override { return plan_.has_value(); }
  Later later_catch(int32_t waits, int32_t last, bool thorough) override;
  bool catches_fast(int32_t frame) override;
  bool keeps_hold(int32_t frame) override;
  Timing timing(int32_t frame) override;
  Snap snaps(bool passes) override;
  Way scoops_loose() override;
  Way tackles() override;
  bool blocks() override { return judge_block(s, v, beaten(), d.may_handle); }
  Late blocks_late() override { return judge_late_block(s, v, d.may_handle); }
  Clearance clears(int32_t last) override { return judge_clearance(s, v, d, beaten(), last, kick_); }
  bool makeshift(int32_t) override { return judge_makeshift(s, v, kick_); }
  bool sees_off(bool late, int32_t frame) override;
  bool picks_up() override { return picks_up_; }
  bool has_it_there(float way) override { return meets_on_dive(s, v, way, true).has_value(); }

  Beaten beaten() const { return plan_ ? Beaten{plan_->beaten, plan_->beaten_from} : v.beaten_before; }   // by his last look

 private:
  const Vec3& ball(int32_t n) const { return s.ball.point(n).position; }
  float kmh_at(int32_t n) const { return ball_kmh(s, n); }
  float off(float way) const;                            // from his front, 0 to 180 degrees
  float ability_34(float from) const;                    // 0 to 1 at 99
  bool below_reach(const Vec3& place) const { return static_cast<float>(he.height_cm) * 0.01f * 0.9f > place.y; }
  SaveSituation without_order() const;
  SaveTrial ask(SaveSituation& of, SaveKind kind, int32_t n) const;

  const SaveSituation& s;
  const SaveJudgeView& v;
  const SaveDecisionView& d;
  const MatchBoard& b;
  const BoardPlayer& he;
  const std::array<Arrival, 11>& opponents;
  const int32_t rate, first, last;                       // frames: a second, and those he looks at
  const float to_ball;                                   // direction, at the beginning of the frame
  std::optional<SavePlan> plan_;
  std::optional<Snap> snap_;
  const bool picks_up_;
  const KickTrial kick_;
};

}  // namespace pes::match
