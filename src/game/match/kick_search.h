// The search behind choose_kick (kick_clips.h), for the kick_search*.cpp files only. It is made of families: groups of movement types that fit the same
// kind of kick. Each family tries its types in the original's order and returns true when the search is over. Every rule names the original function it
// ports; the numbers inside are the original's.
#pragma once

#include <cmath>
#include <utility>

#include "match/ball_contacts.h"
#include "match/kick_clip_rules.h"

namespace pes::match {

class KickSearch {
 public:
  KickSearch(const KickSituation& situation, KickFit& result, const PlayerMovement& motion, const KickView& seen, MatchRandom& numbers)
      : k(situation), found(result), p(motion), view(seen), s(seen.around), random(numbers), last_step(motion.position - motion.position_before) {}

  // What is asked for.
  bool lofted_pass();    // 0x1408360F0, with crosses and clearances
  bool ground_pass();    // 0x140837670
  bool shot();           // 0x1408371A0
  bool after_feint();    // 0x14082DD20
  // Two families that choose_kick also tries by themselves.
  bool clearance();      // 0x1408223F0
  bool ball_in_air();    // 0x1408272A0

  enum class Try : uint8_t { plain, other_pace, chases, both };  // the last two arguments of fit_kick
  bool fits(int32_t type, KickFoot feet, Try how = Try::plain) {
    return fit_kick(type, feet, k, found, how == Try::chases || how == Try::both, how == Try::other_pace || how == Try::both, p, view, random);
  }
  bool bends_in() const;     // 0x1408387F0

  KickSituation k;           // a copy: some families change it for a try

 private:
  using Family = bool (KickSearch::*)();
  // Runs a family that does not see why the others failed. `why` is its own reason; afterwards the weightier one stays.
  template <typename F>
  bool alone(int32_t& why, F&& family) {
    const int32_t before = std::exchange(found.reason, static_cast<int32_t>(kUntried));
    if (family()) return true;
    why = found.reason;
    found.reason = better_reason(found.reason, before);  // 0x140839760
    return false;
  }

  // Shared rules.
  float rate() const { return s.match.rate; }
  int32_t whole_rate() const { return static_cast<int32_t>(rate()); }
  int32_t frames(float of_60) const { return frames_of(of_60, rate()); }
  float kmh(float per_frame) const { return kmh_from(1.0f, rate()) * per_frame; }
  Vec3 ball_at(int32_t match_frames) const { return s.ball.point(match_frames).position; }
  int32_t part_at(float of_60) const;        // height of the ball then, in parts of his body
  bool ball_stays_low() const { return part_at(10.0f) <= 1 && part_at(20.0f) <= 1; }
  bool in_kick() const { return is_open_play_kick(s.action); }
  bool touched_last() const { return s.match.touch_player == s.player; }
  uint32_t since_touch() const { return static_cast<uint32_t>(s.match.frame - s.match.touch_frame); }
  float attacks() const { return static_cast<float>(k.attacks); }
  int team() const { return s.player > 10 ? 1 : 0; }
  const TeamLines& lines(int of_team) const { return view.pitch->teams[static_cast<size_t>(of_team)].lines; }
  bool behind_middle(float x) const { return (lines(team()).middle - x) * attacks() > 0.0f; }
  bool in_box(const Vec3& place) const;      // of the opponents
  const MoveNeighbour* opponent() const { return on_pitch(k.opponent) ? &s.players[static_cast<size_t>(k.opponent)] : nullptr; }

  float turn() const { return std::fabs(k.turn); }
  float way() const { return std::fabs(k.ball_way_side); }
  KickFoot strong() const { return only(!k.right_footed); }
  KickFoot towards() const { return only(k.turn <= 0.0f); }                          // the foot with which he can kick to that side
  bool allows(KickFoot foot) const { return k.foot != (foot == KickFoot::left ? KickFoot::right : KickFoot::left); }
  KickFoot foot_at_ball() const;             // the foot on whose side the ball is; neither when the other one is asked for
  bool beyond_ball() const { return k.turn * k.ball_way_side > 0.0f && turn() > way(); }  // the kick goes further round than the ball
  bool from_side() const { return way() <= 135.0f && (way() <= 90.0f || beyond_ball()); }
  bool standing_free() const;                // no opponent will be right behind the ball he turns with (name from its use)
  bool room() const { return k.opponent_to_ball > 4.0f && k.opponent_distance > 2.0f; }
  bool free_turn(float least) const { return room() && turn() > least && k.wish != KickWish::clearance; }
  float reach() const { return k.ball_moves ? 1.25f : 1.0f; }
  int32_t pressed() const;                   // by the opponent: 0 not, 1 near, 2 at once
  bool ball_shoots_past() const;             // a fast ball at which he cannot keep up: counts like an opponent at once
  bool somebody_behind() const;
  float forward_kmh() const;

  // The ball comes from the side: the foot it comes to has a type of its own, the right foot is tried first. `wide`: one more for a wide free turn.
  bool by_side(KickFoot feet, int32_t type, int32_t other_foot, int32_t wide = 0);
  bool stretches(int32_t near, int32_t far, KickFoot feet);
  bool by_reason(Family pressed_by, Family turning, Family stretching);              // 0x14082EEB0
  bool rescue();             // 0x140831EA0

  // Passes on the ground.
  bool long_turn();          // 0x140838AB0
  bool rabona();             // 0x14082F6A0
  bool curled();             // 0x140823010
  bool scotch();             // 0x140828A00
  bool past_opponent();      // 0x140823570
  bool no_look_pass();       // 0x1408238D0
  bool marseille();          // 0x1408306F0
  bool pressed_pass();       // 0x140825610
  bool turned_pass();        // 0x140821660
  bool backwards();          // 0x1408291A0
  bool backwards(bool near, bool far, bool shot_first);                              // 0x140828DA0
  bool side_foot();          // 0x14082F300
  bool side_foot(KickFoot feet, bool longer, bool shorter);                          // 0x14082F000
  bool side_foot_quick();    // types 75 and 76
  bool plain_pass();         // 0x1408293A0
  bool short_kick(KickFoot feet, bool hard);                                         // 0x1408314C0
  bool instep(KickFoot feet, bool shot, bool lofted);                                // 0x14082DE40
  bool no_look_kick();       // 0x140824010
  bool turning_pass();       // 0x140831A80
  bool stretched_pass();     // 0x14082FD90
  bool heel();               // 0x140830B50

  // Through the air, at the goal, out of danger.
  bool lofted();             // 0x1408262B0
  bool pressed_lofted();     // 0x140824A30
  bool turning_lofted();     // 0x1408318C0
  bool stretched_lofted();   // 0x14082F930
  bool plain_shot();         // 0x14082E370
  bool controlled_shot();    // 0x140822C10
  bool no_look_shot();       // 0x140824550
  bool pressed_shot();       // 0x140825D60
  bool turning_shot();       // 0x140831CA0
  bool stretched_shot();     // 0x140830380
  bool acrobatic_shot();     // 0x140821A30
  bool acrobatic_clearance();                                                        // 0x1408217D0
  bool from_far_side();      // type 99 for shots

  // Balls in the air.
  bool reaches_better_on_ground();           // the first part of 0x1408272A0
  bool in_the_air();                         // the rest of it
  bool may_chase() const;    // 0x1408384B0

  KickFit& found;
  const PlayerMovement& p;
  const KickView& view;
  const MoveSituation& s;
  MatchRandom& random;
  Vec3 last_step;
};

}  // namespace pes::match
