// The match with a steered player is one state (criterion B-10 of docs/me/slice-b.md): put back in the middle of a dribble, a trap, a kick or a skill move,
// it goes on bit for bit, whatever was played in between. The scenes are the examples in docs/me. Needs PES_DATA (the game's Data folder); 77 without it.
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include "anim/animation_data.h"
#include "match_cli.h"
#include "practice.h"

using namespace pes::platform;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

namespace {
constexpr int kEvery = 45, kAstray = 20;
constexpr int32_t kShot = 10;   // PlayerAction::kind

void scene(const std::string& data, const std::string& name) {
  const Controlled c = parse_control(std::string(SOURCE_DIR) + "/docs/me/" + name + "-example.txt");
  std::vector<Pads> pads(static_cast<size_t>(c.frames));
  for (size_t frame = 0; frame < pads.size(); ++frame) {
    if (frame > 0) pads[frame] = pads[frame - 1];
    press(c, static_cast<int32_t>(frame), pads[frame]);
  }
  const auto play = [&](Practice& practice, const Pads& now) { practice.frame(now[0], nullptr, c.opponent ? &now[1] : nullptr); };
  Practice first(data, c.traits, c.seed), second(data, c.traits, c.seed);
  set_up(first, c), set_up(second, c);
  std::array<int, 32> frames_in{};
  size_t frame = 0, equal = 0;
  bool won = false;
  int apart = 0, restored = 0, wants = 0, shots = 0, played = 1;
  for (const Pads& now : pads) {
    if (frame % kEvery == kEvery - 1) {
      const auto snapshot = std::make_unique<MatchState>(second.state());
      const Pad other{Pad::shoot | Pad::sprint, {Stick{static_cast<float>(frame * 37 % 360), 1.0f}, Stick{}}};
      for (int i = 0; i < kAstray; ++i) second.frame(other);
      apart += checksum(second.state()) != checksum(*snapshot);
      second.restore(*snapshot), ++restored;
    }
    const int32_t action = first.state().actions[Practice::kPlayer].kind, clip = first.state().motion[Practice::kPlayer].clip;
    play(first, now), play(second, now);
    won |= first.state().control.touch_player == Practice::kOpponent;
    // A hard shot keeps him to the end of its movement (0x14071CAC0), whatever the stick asks for.
    if (action == kShot && first.state().actions[Practice::kPlayer].kind != kShot) {
      CHECK(played >= pes::anim::match_frames(first.animation().info.ends.at(clip).blend_out, 1.0f, Practice::kRate));
      ++shots;
    }
    played = first.state().motion[Practice::kPlayer].clip == clip ? played + 1 : 1;
    equal += checksum(first.state()) == checksum(second.state()), ++frame;
    wants += first.state().commands[Practice::kPlayer].wants_ball != 0;
    ++frames_in[static_cast<size_t>(first.state().actions[Practice::kPlayer].kind) % frames_in.size()];
  }
  std::printf("%s: %zu of %zu frames equal, put back %d times; frames moving %d, with the ball %d, taking it %d, kicking %d, in a skill move %d\n", name.c_str(), equal, frame, restored, frames_in[2] + frames_in[3],
              frames_in[4], frames_in[7], frames_in[8] + frames_in[9] + frames_in[10], frames_in[18]);
  CHECK(equal == frame && apart == restored && restored > 0);
  // From the first frame of a kick button until the kick is done he wants the ball; not after it, and not without a button.
  std::printf("  wants the ball for %d frames\n", wants);
  CHECK((wants > 0) == (name == "shoot") && first.state().commands[Practice::kPlayer].wants_ball == 0);
  CHECK((shots > 0) == (name == "shoot"));
  CHECK(won == c.opponent.has_value());
  auto changed = std::make_unique<MatchState>(first.state());
  changed->motion[Practice::kPlayer].position.x += 1e-5f;   // the check can fail
  CHECK(checksum(*changed) != checksum(first.state()));
}

// An opponent (a placeholder, steered like the player) runs into him. The bodies push each other apart. If he has the ball, one of them loses his balance and is on his
// feet again at the end; without a ball two runners only push (a rule of the original). Head on, the ball he dribbles meets the opponent's shin first and is nobody's before the bodies meet, as in the
// original (recordings cf_a and cg_a). Two trunks press equally on both; a leg on a leg or trunk need not (docs/me/slice-c.md). The scene goes on bit for bit after it was put back in the middle of the contact.
// What comes of it is a matter of chance: of 12 seeds one of the two loses his balance in 9 when they sprint into each other from the side; otherwise a leg knocks the ball away first.
// Returned: whether somebody lost his balance.
int meeting(const std::string& data, float from, bool fast, bool with_ball) {
  const Controlled c;
  Practice first(data, c.traits, c.seed), second(data, c.traits, c.seed);
  const auto place = [&](Practice& p) {
    p.place_player({}, 0);
    Vec3 there;
    go(there, from, 6.0f);
    p.place_opponent(there, from + 180.0f, c.traits);
    p.place_ball(with_ball ? Vec3{0, 0.11f, 0.4f} : Vec3{20, 0.11f, 20}, with_ball);   // not in their way: a runner knocks it along and takes it
  };
  place(first), place(second);
  auto snapshot = std::make_unique<MatchState>();
  int touching = 0, equal = 0, off_feet = 0, uneven = 0, lost = -1;
  bool one_falls = false;
  const auto trunks = [](const ContactMemory& c) { return c.pushed != 0 && c.part == 7 && c.other_part == 7; };
  constexpr int kFrames = 400, kRunUntil = 120;
  for (int frame = 0; frame < kFrames; ++frame) {
    const MatchState& s = first.state();
    const float run = frame < kRunUntil ? 1.0f : 0.0f;
    const auto pad = [&](int from_player, int to_player) {
      const float way = direction(s.motion[static_cast<size_t>(from_player)].position, s.motion[static_cast<size_t>(to_player)].position);
      return Pad{fast ? static_cast<uint32_t>(Pad::sprint) : 0u, {Stick{way, run}, Stick{}}};
    };
    const Pad mine = pad(Practice::kPlayer, Practice::kOpponent), his = pad(Practice::kOpponent, Practice::kPlayer);
    if (const auto& met = s.contacts[Practice::kPlayer]; met.pushed != 0 && touching == 3) {
      *snapshot = second.state();
      for (int i = 0; i < kAstray; ++i) second.frame(his, nullptr, &mine);
      CHECK(checksum(second.state()) != checksum(*snapshot));
      second.restore(*snapshot);
    }
    first.frame(mine, nullptr, &his), second.frame(mine, nullptr, &his);
    equal += checksum(first.state()) == checksum(second.state());
    const auto &a = s.contacts[Practice::kPlayer], &b = s.contacts[Practice::kOpponent];
    if (lost < 0 && with_ball && s.control.owner != Practice::kPlayer) lost = touching;
    touching += a.pushed, uneven += trunks(a) && trunks(b) && std::fabs(a.depth - b.depth) > 1e-5f;
    const auto down = [&](int player) { const int32_t kind = s.actions[static_cast<size_t>(player)].kind; return one_falls |= kind == 17, kind == 16 || kind == 17; };
    const bool he = down(Practice::kPlayer), other = down(Practice::kOpponent);
    off_feet += he || other;
    if (frame == kFrames - 1) CHECK(!he && !other);
  }
  std::printf("meeting from %.0f degrees, %s, %s: %d frames equal, bodies touch in %d, somebody is off his feet in %d%s\n", from, fast ? "sprinting" : "running", with_ball ? "with the ball" : "no ball", equal, touching, off_feet, one_falls ? ", one falls" : "");
  CHECK(equal == kFrames && touching > 3 && uneven == 0 && (with_ball || off_feet == 0) && (!with_ball || from != 0 || lost >= 0));
  return off_feet > 20;
}

// A ball that nobody has lies where he runs: his legs knock it away before he can play it. That counts as his touch, of the kind of a mere body in the way (13), but does not make it his.
// Two whole teams: one state as well, and a team keeps its shape: its men are near the places that it has worked out for them, or on their way there,
// because a long ball moves the places faster than anybody runs. Two teams of the computer pass the ball among themselves.
void two_teams(Practice& first, Practice& second, const MatchState& fresh, const Controlled& c, bool user) {
  constexpr int kFrames = 1350;
  for (Practice* p : {&first, &second}) p->restore(fresh), p->place_teams(trial_sheets(), c.traits, c.keeper_traits, user);
  int began = 0, equal = 0, apart = 0, restored = 0, men = 0, far = 0, idle = 0, upside = 0, passes = 0, had_it = kNoPlayer;
  std::array<int, kPlayers> since{};   // for how many frames he has been far from his place without coming nearer
  std::array<float, kPlayers> before{};
  std::array<int, 2> had{};
  double away = 0.0;
  for (int frame = 0; frame < kFrames; ++frame) {
    const Pad pad{user && frame % 90 < 4 ? Pad::short_pass : user && frame % 200 < 120 ? Pad::sprint : 0u, {user ? Stick{static_cast<float>(frame / 60 * 75 % 360), 1.0f} : Stick{}, Stick{}}};
    if (frame % (4 * kEvery) == kEvery - 1) {
      const auto snapshot = std::make_unique<MatchState>(second.state());
      for (int i = 0; i < kAstray; ++i) second.frame({Pad::shoot, {Stick{static_cast<float>(frame % 360), 1.0f}, Stick{}}});
      apart += checksum(second.state()) != checksum(*snapshot);
      second.restore(*snapshot), ++restored;
    }
    first.frame(pad), second.frame(pad);
    const MatchState& s = first.state();
    equal += checksum(s) == checksum(second.state());
    if (const int32_t owner = s.control.owner; owner < kPlayers) ++had[static_cast<size_t>(team_of(owner))], passes += had_it < kPlayers && had_it != owner && team_of(had_it) == team_of(owner), had_it = owner;
    CHECK(std::isfinite(s.ball.now.position.x) && std::isfinite(s.ball.now.angular_momentum.x));
    if (s.out_frames != 0) began = frame;
    if (frame < began + 400) continue;   // on their way from where they began
    const std::array<int32_t, 2> at_ball = first.men_at_ball();
    for (int32_t player = 0; player < kPlayers; ++player) {
      if (player % kShapeMen == 0 || player == at_ball[0] || player == at_ball[1]) continue;
      const Vec3& place = s.teams[static_cast<size_t>(team_of(player))].formed.shape.places[static_cast<size_t>(player % kShapeMen)];
      const Vec3& is = s.motion[static_cast<size_t>(player)].position;
      const float distance = std::hypot(is.x - place.x, is.z - place.z);
      float& was = before[static_cast<size_t>(player)];
      int& waits = since[static_cast<size_t>(player)];
      const bool comes = distance < was - 0.03f;
      away += distance, ++men, far += !(distance < 25.0f), was = distance;
      waits = distance < 25.0f || comes ? 0 : waits + 1, idle += waits > 90;
    }
    for (const int32_t side : {0, 1}) {   // a goalkeeper stays in his own half
      const int32_t keeper = side * kShapeMen;
      upside += !(s.motion[static_cast<size_t>(keeper)].position.x * attack_sign(keeper) < 0.0f);
    }
  }
  std::printf("two teams, %s: %d of %d frames equal, put back %d times; a man is %.1f m from his place, further than 25 m in %d of %d, without coming nearer in %d; the ball is with one side for %d frames, with the other for %d, and gets from a man to his mate %d times\n",
              user ? "one of them a user's" : "both the computer's", equal, kFrames, restored, away / men, far, men, idle, had[0], had[1], passes);
  CHECK(equal == kFrames && apart == restored && restored > 5 && upside == 0);
  CHECK(away / men < 10.0 && idle == 0);
  CHECK(user || (had[0] + had[1] > 100 && passes >= 2));
}

// There are no restarts yet: two seconds after the ball has left the pitch both teams begin again, also when the state was put back in between.
void begins_again(Practice& first, Practice& second, const MatchState& fresh, const Controlled& c) {
  first.restore(fresh), first.place_teams(trial_sheets(), c.traits, c.keeper_traits, false);
  for (int i = 0; i < 300; ++i) first.frame({});   // away from where they began
  const auto out = std::make_unique<MatchState>(first.state());
  out->out_frames = 1;
  first.restore(*out);
  const MatchState& s = first.state();
  int frames = 0;
  while (frames < 200 && s.out_frames != 0) {
    if (++frames == 50) second.restore(s), second.place_teams(trial_sheets(), c.traits, c.keeper_traits, false), second.restore(s);
    first.frame({});
    if (frames >= 50) second.frame({});
  }
  std::printf("a ball off the pitch: play begins again after %d frames\n", frames);
  CHECK(frames > 100 && frames < 115 && s.out_frames == 0 && length(s.ball.now.position) < 1.0f && checksum(s) == checksum(second.state()));
}

void ball_in_the_way(const std::string& data) {
  const Controlled c;
  Practice p(data, c.traits, c.seed);
  p.place_player({}, 0), p.place_ball({0, 0.11f, 0.4f}, false);
  int frames = 0;
  while (length(p.state().ball.now.velocity) < 0.5f && ++frames < 60) p.frame(Pad{0, {Stick{0, 1.0f}, Stick{}}});
  std::printf("ball in his way: moves after %d frames at %.1f m/s\n", frames, length(p.state().ball.now.velocity));
  CHECK(frames > 5 && frames < 60 && p.state().ball.now.velocity.z > 0 && p.state().control.touch_player == Practice::kPlayer && p.state().control.touch_kind == 13 && p.state().control.owner == kNoPlayer);
}

// A shot at the chest of a player who stands there: from 55 km/h on it throws him off his balance in the frame after it has met him, a softer one does not. Neither goes through him; one that meets
// the chest below its middle first drops down in front of him.
void hit_by_the_ball(Practice& p, const MatchState& fresh, float kmh) {
  p.restore(fresh);
  p.place_player({}, 0), p.place_ball({0, 1.15f, 3}, false);
  const auto shot = std::make_unique<MatchState>(p.state());
  shot->ball.now.velocity = {0, 0.5f, -kmh / 3.6f}, shot->ball.new_path = true;
  rebuild_path(shot->ball, shot->ball_path.next, p.ground().stadium.ball, p.ground().stadium.world, {});
  p.restore(*shot);
  int met = 0, staggers = 0;
  for (int frame = 1; frame <= 30; ++frame) {
    p.frame({});
    const MatchState& s = p.state();
    if (met == 0 && s.ball.touched_body && s.ball.body_player == Practice::kPlayer) {
      met = frame;
      CHECK(s.ball.now.velocity.z > 0.1f * s.ball.last_velocity.z);
    }
    CHECK(s.ball.now.position.z > s.motion[Practice::kPlayer].position.z);
    if (staggers == 0 && s.actions[Practice::kPlayer].kind == 16) staggers = frame;
  }
  std::printf("ball of %.0f km/h at his chest: meets him in frame %d, he staggers %s\n", kmh, met, staggers == 0 ? "not" : staggers == met + 1 ? "in the next" : "at another time");
  CHECK(met > 0 && staggers == (kmh > 55.0f ? met + 1 : 0));
}

// The shoot button while he takes a ball: the trap lets go of him for the kick, which strikes the ball. Before the ball is there it may take until then.
void shot_out_of_a_trap(const std::string& data, int press) {
  const Controlled c;
  Practice p(data, c.traits, c.seed);
  p.place_player({20, 0, 0}, 90), p.place_ball({28, 0.11f, 0}, false);
  int trapping = 0, before = 0, out_of = 0, struck = -1;
  for (int frame = 0; frame < 400 && struck < 0; ++frame) {
    const MatchState& s = p.state();
    const bool pressed = trapping > press && trapping <= press + 3;
    p.frame(Pad{pressed ? static_cast<uint32_t>(Pad::shoot) : 0u, {Stick{90, 1.0f}, Stick{}}});
    const int32_t kind = s.actions[Practice::kPlayer].kind;
    trapping += trapping > 0 || kind == 7;
    if (kind == kShot && before != kShot) out_of = before;
    if (out_of != 0 && length(s.ball.now.velocity) > 15.0f) struck = frame;
    before = kind;
  }
  std::printf("shot ordered %d frames after the beginning of a trap: begins out of action %d, ball away: %s\n", press, out_of, struck > 0 ? "yes" : "no");
  CHECK(out_of == 7 && struck > 0);
}

// The goalkeeper has stood for ten frames; then the ball is at `from` and flies.
void ball_before_goal(Practice& p, const MatchState& fresh, bool kept, const Vec3& from, const Vec3& speed) {
  Controlled c;
  c.place = {0, 0, 20};
  if (kept) c.keeper = Vec3{51.0f, 0, 0};
  p.restore(fresh);
  set_up(p, c);
  for (int frame = 0; frame < 10; ++frame) p.frame({});
  const auto shot = std::make_unique<MatchState>(p.state());
  shot->ball.now.position = shot->ball_body = from, shot->ball.now.velocity = speed, shot->ball.new_path = true;
  rebuild_path(shot->ball, shot->ball_path.next, p.ground().stadium.ball, p.ground().stadium.world, {});
  p.restore(*shot);
}

// A shot at a goal that has a goalkeeper: he decides on a save by himself and makes it. The same shot at an empty goal goes in. Put back in the middle of the save the scene goes on bit for bit.
// `holds`: his first touch is a catch. A ball that he only parries he may pick up later, as recorded goalkeepers do.
void saved_shot(Practice& empty, Practice& first, Practice& second, const MatchState& fresh, const Vec3& from, const Vec3& speed, bool holds) {
  ball_before_goal(empty, fresh, false, from, speed), ball_before_goal(first, fresh, true, from, speed), ball_before_goal(second, fresh, true, from, speed);
  auto snapshot = std::make_unique<MatchState>();
  constexpr int kFrames = 160;
  constexpr float kLine = kPitch.goal.line;
  constexpr int32_t kCatch = 8;   // MoveMatch::touch_kind
  int equal = 0, saving = 0, task = 0, held = 0, touch = 0;
  bool goal = false, let_in = false;
  const auto in_goal = [](const MatchState& s) {
    const Vec3& at = s.ball.now.position;
    return at.x > kLine + kBallRadius && at.x < kPitch.net_back_at_ground && std::fabs(at.z) < kPitch.goal.half_width && at.y < kPitch.goal.height;
  };
  for (int frame = 0; frame < kFrames; ++frame) {
    const MatchState& s = first.state();
    empty.frame({}), first.frame({}), second.frame({});
    const PlayerAction& does = s.actions[Practice::kKeeper];
    if (does.kind >= 56 && does.kind <= 61 && ++saving == 5) {
      task = does.task, *snapshot = second.state();
      for (int i = 0; i < kAstray; ++i) second.frame({});
      CHECK(checksum(second.state()) != checksum(*snapshot));
      second.restore(*snapshot);
    }
    equal += checksum(s) == checksum(second.state());
    held += s.control.owner == Practice::kKeeper;
    if (touch == 0 && s.control.touch_player == Practice::kKeeper) touch = s.control.touch_kind;
    goal |= in_goal(empty.state()), let_in |= in_goal(s);
  }
  std::printf("shot from %.0f m at %.0f km/h: %d frames equal, work %d, saves for %d frames, first touch of kind %d, has the ball for %d, %s without him, %s\n", kLine - from.x, 3.6f * length(speed), equal, task, saving, touch, held, goal ? "goal" : "no goal",
              let_in ? "goal" : "no goal");
  CHECK(equal == kFrames && saving > 5 && goal && !let_in && (touch == kCatch) == holds && touch != 0);
}

// A penalty as in a recorded match (night1_05, frames 7,059 to 7,258): the same taker, aim and power. He waits, runs up and strikes at the same places in the same movements, and the goalkeeper gets
// ready as long before the touch as the recorded one. He throws himself once, and does not change his mind on the way.
void penalty(const std::string& data) {
  struct Seen { int32_t since, clip; Vec3 place; };   // frames since he began the kick
  static constexpr std::array<Seen, 5> kRecorded{{{0, 2927, {35.078f, 0, -2.359f}}, {120, 2927, {37.107f, 0, -1.665f}}, {151, 2927, {39.215f, 0, -1.042f}},
                                                   {169, 2390, {41.039f, 0, -0.834f}}, {190, 2390, {42.308f, 0, -0.640f}}}};
  constexpr int32_t kWaits = 53, kKick = 54, kGetsReady = 71, kDives = 58, kWaiting = 2914, kTouch = 171, kReadyBefore = 14;
  constexpr float kNear = 0.002f;   // metres
  const Controlled c = parse_control(std::string(SOURCE_DIR) + "/docs/me/penalty-example.txt");
  Practice p(data, c.traits, c.seed);
  set_up(p, c);
  const MatchState& s = p.state();
  Pad pad;
  int32_t began = -1, ready = -1, touch = -1, dives = 0, before = 0;
  float apart = 0;
  size_t next = 0;
  for (int32_t frame = 0; frame < c.frames; ++frame) {
    if (const auto now = c.pads.find(frame); now != c.pads.end()) pad = now->second;
    if (began < 0 && frame > 0) CHECK(s.actions[Practice::kPlayer].kind == kWaits && s.motion[Practice::kPlayer].clip == kWaiting);
    p.frame(pad);
    const int32_t keeper = s.actions[Practice::kKeeper].kind;
    if (began < 0 && s.actions[Practice::kPlayer].kind == kKick) began = frame;
    if (ready < 0 && keeper == kGetsReady) ready = frame;
    if (touch < 0 && s.control.touch_player == Practice::kPlayer) {
      touch = frame;
      CHECK(s.control.touch_restart == kPenaltyRestart);
    }
    if (before != keeper) dives += keeper == kDives, before = keeper;
    if (began >= 0 && next < kRecorded.size() && frame - began == kRecorded[next].since) {
      const PlayerMovement& his = s.motion[Practice::kPlayer];
      apart = std::max(apart, length(his.position - kRecorded[next].place));
      CHECK(his.clip == kRecorded[next].clip);
      ++next;
    }
  }
  std::printf("penalty: touch %d frames after he began, goalkeeper ready %d before it, dives %d times, places at most %.1f mm from the recorded ones\n", touch - began, touch - ready, dives,
              static_cast<double>(apart * 1000.0f));
  CHECK(next == kRecorded.size() && apart < kNear && touch - began == kTouch && touch - ready == kReadyBefore && dives == 1);
}

// A ball that lies a step before him: he bends down by himself and has it in his hands. Put back while he bends down the scene goes on bit for bit.
void loose_ball(Practice& first, Practice& second, const MatchState& fresh) {
  constexpr int32_t kPicksUp = 69;
  for (Practice* p : {&first, &second}) ball_before_goal(*p, fresh, true, {49.9f, 0.11f, 0.3f}, {});
  auto snapshot = std::make_unique<MatchState>();
  constexpr int kFrames = 200;
  int equal = 0, bends = 0, from = 0, held = 0;
  for (int frame = 0; frame < kFrames; ++frame) {
    const MatchState& s = first.state();
    first.frame({}), second.frame({});
    if (s.actions[Practice::kKeeper].kind == kPicksUp && ++bends == 5) {
      from = frame, *snapshot = second.state();
      for (int i = 0; i < kAstray; ++i) second.frame({});
      CHECK(checksum(second.state()) != checksum(*snapshot));
      second.restore(*snapshot);
    }
    equal += checksum(s) == checksum(second.state());
    held += s.control.owner == Practice::kKeeper;
  }
  std::printf("loose ball: %d frames equal, bends down from frame %d for %d, has the ball for %d\n", equal, from - 4, bends, held);
  CHECK(equal == kFrames && bends > 20 && bends < 100 && held > kFrames - from - 30);
}

// He catches a shot, and with one controller for both that one then has him: he walks where the stick points and sends the ball away at the button, drops it at two presses of the sprint
// button, or punts it by himself after six seconds. Put back in the middle of it the scene goes on bit for bit.
constexpr auto kNoButton = static_cast<Pad::Button>(0);
void from_his_hands(Practice& first, Practice& second, const MatchState& fresh, Pad::Button button, int32_t action, float least, float most) {
  for (Practice* p : {&first, &second}) ball_before_goal(*p, fresh, true, {36, 0.3f, -2}, {22, 3, 1.5f});
  auto snapshot = std::make_unique<MatchState>();
  constexpr int kFrames = 800, kWalks = 60, kHolds = 20;
  const float kWay = 270.0f, kUp = button == kNoButton ? 270.0f : 300.0f;   // where he walks, and where he sends it
  int equal = 0, has = 0, sends = 0, frame = 0, held = 0;   // held: frames from the catch to the kick
  Vec3 from, walked;
  for (; frame < kFrames; ++frame) {
    const MatchState& s = first.state();
    if (s.control.owner == Practice::kKeeper && s.actions[Practice::kKeeper].kind == 3) ++has;
    Pad pad;
    if (has > 0 && has <= kWalks) pad.sticks[0] = {kWay, 1.0f};
    const int32_t holds = has - kWalks;   // for so many frames; the sprint button he presses twice
    if (button != kNoButton && holds > 0 && holds <= kHolds && !(button == Pad::sprint && holds % 8 > 4)) pad = {static_cast<uint32_t>(button), {Stick{kUp, 1.0f}, Stick{}}};
    if (has == 1) from = s.motion[Practice::kKeeper].position;
    if (has == kWalks) walked = s.motion[Practice::kKeeper].position;
    first.frame_for_one(pad), second.frame_for_one(pad);
    held += s.control.held_by(Practice::kKeeper) && sends == 0;
    if (s.actions[Practice::kKeeper].kind == action && ++sends == 5) {
      *snapshot = second.state();
      for (int i = 0; i < kAstray; ++i) second.frame_for_one(pad);
      CHECK(checksum(second.state()) != checksum(*snapshot));
      second.restore(*snapshot);
    }
    equal += checksum(s) == checksum(second.state());
    if (sends > 0 && s.control.owner != Practice::kKeeper && length(s.ball.now.velocity) < 3.0f) break;
    if (action == kDropsBall && sends > 0 && s.actions[Practice::kKeeper].kind != action && s.ball.now.position.y < 0.2f) break;
  }
  const MatchState& s = first.state();
  const float metres = level(s.ball.now.position, s.motion[Practice::kKeeper].position), way = direction(s.motion[Practice::kKeeper].position, s.ball.now.position);
  std::printf("out of his hands with action %d, after %d frames: %d of %d frames equal, walks %.1f m, sends it for %d frames, it rolls out after %.0f m at %.0f degrees\n", action, held, equal, frame + (frame < kFrames), level(from, walked), sends,
              metres, way);
  CHECK(equal == frame + (frame < kFrames) && sends > 5 && level(from, walked) > 0.5f && metres > least && metres < most && (action == kDropsBall || std::fabs(way - kUp) < 15.0f));
  CHECK(button == kNoButton ? held > 324 && held < 332 : held < 200);
}

// The opponent holds the press button and nothing else while the player runs off with the ball or stands with it: he comes by himself, and a duel for the
// ball begins if the player moves, or he tackles by himself, as in the recorded scenes pt_a and pt_b. He tackles one who stands with the ball, too, when he comes from the front (scene pt_sf). Put back in
// the middle of it the scene goes on bit for bit.
constexpr uint32_t kContested = 6;   // a seed with which a duel begins when he presses from the front; with most a leg knocks the ball away first
void pressing(const std::string& data, float from, bool sprints, bool dribbles, uint32_t seed = Controlled{}.seed) {
  const Controlled c;
  Practice first(data, c.traits, seed), second(data, c.traits, seed);
  for (Practice* p : {&first, &second}) {
    p->place_player({}, 0);
    Vec3 there;
    go(there, from, 8.0f);
    p->place_opponent(there, from + 180.0f, c.traits);
    p->place_ball({0, 0.11f, 0.4f}, true);
  }
  auto snapshot = std::make_unique<MatchState>();
  constexpr int kFrames = 360;
  int equal = 0, dueling = 0, begins = 0, other = 0, tackling = 0;
  float nearest = 8.0f;
  for (int frame = 0; frame < kFrames; ++frame) {
    const MatchState& s = first.state();
    Pad mine, his;
    if (dribbles) mine.sticks[0] = {0, 0.6f};
    his.buttons = static_cast<uint32_t>(Pad::press) | (sprints ? static_cast<uint32_t>(Pad::sprint) : 0u);
    nearest = std::min(nearest, level(s.motion[Practice::kPlayer].position, s.motion[Practice::kOpponent].position));
    const int32_t kind = s.actions[Practice::kOpponent].kind;
    const bool duels = kind == 72;
    tackling += kind == 13;
    other += s.actions[Practice::kPlayer].kind == 72;
    if (duels && begins == 0) begins = frame;
    dueling += duels;
    if ((duels || kind == 13) && dueling + tackling == 6) {
      *snapshot = second.state();
      for (int i = 0; i < kAstray; ++i) second.frame(his, nullptr, &mine);
      CHECK(checksum(second.state()) != checksum(*snapshot));
      second.restore(*snapshot);
    }
    first.frame(mine, nullptr, &his), second.frame(mine, nullptr, &his);
    equal += checksum(first.state()) == checksum(second.state());
  }
  std::printf("pressing from %.0f degrees, %s, the player %s: %d frames equal, comes to %.2f m, duel from frame %d, %d frames of it, the player %d, %d in a tackle\n", from, sprints ? "sprinting" : "running",
              dribbles ? "dribbles" : "stands", equal, nearest, begins, dueling, other, tackling);
  CHECK(equal == kFrames && nearest < 1.0f && (dribbles ? dueling + tackling : tackling) > 6);
}

// The opponent runs up to the player, who has the ball, and presses twice `apart` metres before him, or once for a slide. The movement either brings his foot to the ball, which then leaves the
// player, or he misses it, or runs into a player who comes towards him and falls; afterwards he goes on. If his body meets the ball before he begins or in his first four frames he runs on (0x14078CE90). Who runs up to slide may tackle by himself before the button. The player may get out of his way. Put back in the middle of the tackle the scene goes on
// bit for bit.
int dodges = 0;   // begun in all of them
bool tackle(Practice& first, Practice& second, const MatchState& fresh, float from, float apart, bool dribbles, bool slides) {
  const Controlled c;
  for (Practice* p : {&first, &second}) {
    p->restore(fresh);
    p->place_player({}, 0);
    Vec3 there;
    go(there, from, 9.0f);
    p->place_opponent(there, from + 180.0f, c.traits);
    p->place_ball({0, 0.11f, 0.4f}, true);
  }
  auto snapshot = std::make_unique<MatchState>();
  int equal = 0, tackling = 0, won = 0, pressed = 0, after = 0, fell = 0, dodging = 0;
  bool brushed = false, by_himself = false;
  constexpr int kFrames = 360;
  for (int frame = 0; frame < kFrames; ++frame) {
    const MatchState& s = first.state();
    const Vec3 &me = s.motion[Practice::kPlayer].position, &he = s.motion[Practice::kOpponent].position;
    const int32_t kind = s.actions[Practice::kOpponent].kind;
    if (pressed == 0 && level(me, he) < apart) pressed = 1;
    Pad mine, his;
    if (dribbles) mine.sticks[0] = {from, 0.6f};
    if (tackling == 0) his.sticks[0] = {direction(he, s.ball.now.position), 1.0f};
    if (pressed != 0 && pressed < 6) his.buttons = slides ? static_cast<uint32_t>(pressed == 1 ? Pad::slide : 0) : pressed % 3 != 0 ? static_cast<uint32_t>(Pad::press) : 0u, ++pressed;
    const bool in_it = slides ? kind == 11 || kind == 12 : kind == 13;
    if (in_it && ++tackling == 8) {
      *snapshot = second.state();
      for (int i = 0; i < kAstray; ++i) second.frame(his, nullptr, &mine);
      CHECK(checksum(second.state()) != checksum(*snapshot));
      second.restore(*snapshot);
    }
    const bool down = kind == 16 || kind == 17;
    by_himself |= slides && kind == 13 && tackling == 0;
    brushed |= tackling < 5 && s.control.touch_player == Practice::kOpponent && s.control.touch_kind == 13;
    after += tackling > 0 && !in_it && !down, fell += down;
    const PlayerAction& own = s.actions[Practice::kPlayer];
    dodging += own.kind == kDodge, dodges += own.kind == kDodge && own.frames == 1;
    if (own.kind == kDodge && own.frames > 60) dodging = kFrames;   // he does not get out of it
    first.frame(mine, nullptr, &his), second.frame(mine, nullptr, &his);
    equal += checksum(first.state()) == checksum(second.state());
    if (won != 0 && frame == won + 1) CHECK(first.state().control.owner != Practice::kPlayer);   // judged in the frame after a leg has met the ball
    if (first.state().control.touch_kind == (slides ? 11 : 12) && won == 0) {
      won = frame;
      CHECK(first.state().control.touch_player == Practice::kOpponent && length(first.state().ball.now.velocity) > 0.05f);
    }
  }
  std::printf("%s from %.0f degrees, %.1f m, %s: %d frames equal, %d in the tackle, ball %s, then %d frames on his way, %d off his feet, the other one %d in a dodge%s\n", slides ? "slide" : "tackle", from, apart, dribbles ? "dribbled at" : "standing", equal, tackling,
              won != 0 ? "won" : "missed", after, fell, dodging, by_himself ? ", tackles by himself first" : "");
  CHECK(dodging < kFrames);
  CHECK(equal == kFrames && (by_himself || tackling > 15 || fell > 0 || brushed) && (by_himself || after + fell > 20 || (brushed && tackling == 0)));
  return won != 0;
}
// The player kicks from the feet towards the goal, 22 m away; the opponent, whom nobody steers, stands `apart` metres away, `from` degrees off that way. Returns the frames after the start of the kick at which he
// throws himself into its way, 0 if he does not. Put back in the middle of it the scene goes on bit for bit.
int in_the_way(Practice& first, Practice& second, const MatchState& fresh, uint32_t button, float from, float apart) {
  const Controlled c;
  constexpr Vec3 kFrom{30, 0, 0};
  constexpr float kToGoal = 90.0f;
  Vec3 there = kFrom;
  go(there, kToGoal + from, apart);
  for (Practice* p : {&first, &second}) {
    p->restore(fresh);
    p->place_player(kFrom, kToGoal), p->place_opponent(there, kToGoal + from + 180.0f, c.traits), p->place_ball({kFrom.x + 0.5f, 0.11f, 0}, true);
  }
  auto snapshot = std::make_unique<MatchState>();
  int equal = 0, kicked = -1, blocks = 0, begins = 0, hit = 0, after = 0;
  constexpr int kFrames = 260;
  for (int frame = 0; frame < kFrames; ++frame) {
    const MatchState& s = first.state();
    const Pad mine{frame >= 20 && frame < 26 ? button : 0u, {Stick{kToGoal, 1.0f}, Stick{}}};
    if (kicked < 0 && s.actions[Practice::kPlayer].kind >= 8 && s.actions[Practice::kPlayer].kind <= 10) kicked = frame;
    const PlayerAction& his = s.actions[Practice::kOpponent];
    if (his.kind == 14 && ++blocks == 1) begins = frame;
    if (blocks == 5) {
      *snapshot = second.state();
      for (int i = 0; i < kAstray; ++i) second.frame(mine);
      second.restore(*snapshot);
    }
    hit += blocks > 0 && s.control.touch_player == Practice::kOpponent, after += blocks > 0 && his.kind == 2;
    first.frame(mine), second.frame(mine);
    equal += checksum(first.state()) == checksum(second.state());
  }
  std::printf("%s, opponent %.1f m away at %.0f degrees: %d frames equal, kick in frame %d, %d frames in its way from %d on, ball his in %d, then %d on his way\n", button == Pad::shoot ? "shot" : "pass", apart, from, equal,
              kicked, blocks, begins, hit, after);
  CHECK(equal == kFrames && kicked > 0 && (blocks == 0 || (begins >= kicked && after > 0)));
  return blocks != 0 ? begins - kicked + 1 : 0;
}

// The sprint button while the stick rests stops him with the ball: held, he turns to the goal he attacks; pressed twice, he goes on looking ahead.
void stops_with_ball(Practice& first, Practice& second, const MatchState& fresh, bool twice) {
  constexpr float kWay = 0.0f, kGoal = 90.0f;
  constexpr int kRuns = 90, kFrames = kRuns + 120;
  for (Practice* p : {&first, &second}) p->restore(fresh), p->place_player({}, kWay), p->place_ball({0, 0.11f, 0.4f}, true);
  int equal = 0;
  for (int frame = 0; frame < kFrames; ++frame) {
    const int pressed = frame - kRuns;
    const bool sprint = pressed >= 0 && !(twice && pressed >= 4 && pressed < 8);
    const Pad mine{sprint ? static_cast<uint32_t>(Pad::sprint) : 0u, {Stick{kWay, pressed < 0 ? 1.0f : 0.0f}, Stick{}}};
    first.frame(mine), second.frame(mine);
    equal += checksum(first.state()) == checksum(second.state());
  }
  const MatchState& s = first.state();
  const PlayerMovement& he = s.motion[Practice::kPlayer];
  const float moved = length(he.position - he.position_before);
  std::printf("sprint button %s without the stick: %d frames equal, looks at %.0f degrees, ball %.1f m from him\n", twice ? "twice" : "held", equal, he.facing, length(s.ball.now.position - he.position));
  CHECK(equal == kFrames && moved < 0.01f && s.control.owner == Practice::kPlayer && std::fabs(pes::math::turn(he.facing, twice ? kWay : kGoal)) < 20.0f);
}
}  // namespace

int main() {
  const char* data = std::getenv("PES_DATA");
  if (data == nullptr) return std::puts("skipped: PES_DATA is not set"), 77;
  for (const char* name : {"control", "dribble", "trap", "shoot", "skill", "penalty", "duel"}) scene(data, name);
  penalty(data);
  meeting(data, 0, false, false), meeting(data, 0, true, false), meeting(data, 90, true, false);
  const int stumbles = meeting(data, 0, false, true) + meeting(data, 0, true, true) + meeting(data, 90, true, true);
  CHECK(stumbles > 0 && stumbles < 3);   // whoever has the ball may be pushed off his feet, or a leg knocks it away first
  ball_in_the_way(data);
  shot_out_of_a_trap(data, 0), shot_out_of_a_trap(data, 24);
  pressing(data, 0, false, true, kContested), pressing(data, 90, true, true), pressing(data, 180, false, true), pressing(data, 0, false, false);
  const Controlled c;   // loading the game's data takes longer than the scenes
  Practice first(data, c.traits, c.seed), second(data, c.traits, c.seed);
  const auto fresh = std::make_unique<MatchState>(first.state());
  stops_with_ball(first, second, *fresh, false), stops_with_ball(first, second, *fresh, true);   // before the others are placed, who stay for the later scenes
  hit_by_the_ball(first, *fresh, 90), hit_by_the_ball(first, *fresh, 50);
  for (const bool slides : {false, true}) {
    int won = 0, tackles = 0;
    for (const float from : {0.0f, 45.0f, 90.0f, 180.0f})
      for (const float apart : {1.2f, 1.6f, 2.0f, 2.6f}) won += tackle(first, second, *fresh, from, apart, false, slides) + tackle(first, second, *fresh, from, apart, true, slides), tackles += 2;
    std::printf("%d of %d %s win the ball\n", won, tackles, slides ? "slides" : "tackles");
    CHECK(won > 0 && won < tackles);
  }
  std::printf("%d dodges\n", dodges);
  int blocks = 0;
  for (const uint32_t button : {static_cast<uint32_t>(Pad::short_pass), static_cast<uint32_t>(Pad::shoot)}) {
    for (const float apart : {2.5f, 3.5f, 4.5f, 6.0f}) blocks += in_the_way(first, second, *fresh, button, 0, apart) > 0;
    CHECK(in_the_way(first, second, *fresh, button, 180, 4.5f) == 0);   // behind him
  }
  std::printf("%d of 8 kicks have him in their way\n", blocks);
  CHECK(blocks > 1 && blocks < 8);
  Practice empty(data, c.traits, c.seed);
  saved_shot(empty, first, second, *fresh, {36, 0.3f, -2}, {22, 3, 1.5f}, true);
  saved_shot(empty, first, second, *fresh, {34, 0.3f, 3}, {30, 1, -8.5f}, false);
  loose_ball(first, second, *fresh);
  from_his_hands(first, second, *fresh, Pad::long_pass, kPunt, 25, 90), from_his_hands(first, second, *fresh, Pad::short_pass, kKeeperThrow, 5, 50);
  from_his_hands(first, second, *fresh, Pad::through_pass, kKeeperThrow, 5, 50), from_his_hands(first, second, *fresh, Pad::sprint, kDropsBall, 0, 3);
  from_his_hands(first, second, *fresh, kNoButton, kPunt, 20, 90);
  begins_again(first, second, *fresh, c);
  two_teams(first, second, *fresh, c, false), two_teams(first, second, *fresh, c, true);   // last: from here on there are teams
  std::printf("practice: %s\n", fails ? "FAILED" : "passed");
  return fails != 0;
}
