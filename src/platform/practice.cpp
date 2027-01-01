#include "practice.h"

#include "formats/afp/afp.h"
#include "match/keeper_play.h"
#include "match/player_frame_penalty.h"
#include "pc/exe_tables.h"

namespace pes::platform {

Tuning::Tuning(const vfs::Vfs& files, const std::string& name) {
  const std::vector<uint8_t> packed = files.read("common/match/constant/" + name + ".bin");
  bytes_ = afp::unwrap(packed.data(), packed.size());
  for (const afp::ContainerEntry& e : afp::parse_container(bytes_)) sections_[e.name] = std::span(bytes_).subspan(e.offset, e.size);
}

KickTuning kick_tuning(const Tuning& match, const Tuning& player) {
  KickTuning t;
  t.ground = decode_ground_pass_constants(player["grounderpass.o"]), t.lofted = decode_lofted_pass_constants(player["flypass.o"]);
  t.cross = decode_cross_constants(player["centering.o"]), t.through = decode_through_pass_constants(player["throughpass.o"]);
  t.shot = decode_shot_constants(player["shoot.o"]), t.penalty = decode_penalty_constants(player["penaltykick.o"]);
  t.throw_in = decode_throw_in_constants(match["throwin.o"]);
  return t;
}

Ground::Ground(const vfs::Vfs& files, const Tuning& match, const PitchMeasures& measures) : pitch(measures), ball(decode_ball_constants(match["ball.o"])), net_(pitch) {
  for (const char* side : {"l", "r"})
    solids_.push_back(make_solid(ContactKind::Goal, geom::parse(files.read(std::string("common/render/model/bg/hit/goal/goal_") + side + ".geom"))));
  around.situation = {pitch.goal.line, pitch.half_width, 1, 1, 0};
  for (PlayerAtBall& p : around.players) p.may_touch = false;
}

void Ground::place_ball(MatchState& state, const Vec3& place) {
  begin_frame(state);
  state.ball.now.position = state.ball_body = place;
  around.in_scene = place;
  finish_ball_frame(state, stadium, around);
  around.in_scene.reset();
}

namespace {

vfs::Vfs mounted(const std::string& data_dir) {
  vfs::Vfs files;
  files.mount_game(data_dir);
  return files;
}
}  // namespace

Practice::Practice(const std::string& data_dir, const PlayerTraits& traits, uint32_t seed)
    : files_(mounted(data_dir)), player_tuning_(files_, "constant_player"), match_tuning_(files_, "constant_match"), team_tuning_(files_, "constant_team"),
      animation_(anim::load_animation_data(files_, read_clip_names(data_dir + "/../PES2021.exe"))), moving_(decode_move_constants(player_tuning_["freemove.o"])),
      dribbling_(decode_dribble_constants(player_tuning_["dribble.o"])), trapping_(decode_trap_constants(player_tuning_["trap.o"])),
      skills_(decode_skill_constants(player_tuning_["feint.o"], player_tuning_["dribble.o"])),
      gestures_(decode_skill_gestures(match_tuning_["feintCommand.o"], kRate)), kicking_(kick_tuning(match_tuning_, player_tuning_)),
      contacts_(decode_contact_limits(player_tuning_["contact.o"])),
      ground_(files_, match_tuning_, kPitch), setting_{animation_, moving_, dribbling_, trapping_, skills_, ground_.ball, ground_.stadium.world, kicking_, decode_kick_gauge(match_tuning_["pes15Test.o"]), gestures_, contacts_, decode_tackle_constants(player_tuning_["tackle.o"]), decode_slide_constants(player_tuning_["sliding.o"]), decode_duel_constants(team_tuning_["pairAnime.o"]), decode_dodge_constants(player_tuning_["tackle.o"], match_tuning_["pes15Test.o"]), decode_press_constants(match_tuning_["pes15Test.o"]), decode_block_constants(player_tuning_["block.o"]), decode_save_constants(player_tuning_["gk.o"]), decode_hand_reach(player_tuning_["gk.o"], player_tuning_["goalKick.o"])},
      match_{.pitch = kPitch, .rate = kRate}, state_(std::make_unique<MatchState>()), published_(std::make_unique<MatchState>()) {
  traits_[kPlayer] = traits;
  for (uint32_t n = 0; const int player : {kPlayer, kOpponent, kKeeper}) state_->random[static_cast<size_t>(player)] = MatchRandom{seed + n++};
}

void Practice::place(int player, const Vec3& place, float facing, const PlayerTraits& traits) {
  const size_t i = static_cast<size_t>(player);
  traits_[i] = traits, setting_.builds[i] = build_of(traits), present_[i] = true;
  PlayerMovement& motion = state_->motion[i] = {};
  state_->bodies[i] = {}, state_->actions[i] = {}, state_->commands[i] = {}, state_->contacts[i] = {}, state_->plans[i] = {}, state_->distances = {};
  motion.position = motion.position_before = place, motion.facing = motion.body_facing = motion.way = facing;
  motion.state = MoveState::standing;
  // Who shows no clip is not on the pitch, and that is asked before his first movement: he begins in the pose of a man who is ready.
  constexpr int32_t kReadyRow = 1441, kFacingColumn = 9;   // of the clip table, as in player_move_stand.cpp
  state_->bodies[i].now.clip = motion.clip = animation_.choices.at(kReadyRow, kFacingColumn).clip;
}

void Practice::place_player(const Vec3& where, float facing) {
  place(kPlayer, where, facing, PlayerTraits{traits_[kPlayer]});
  state_->users = {};
}

void Practice::place_opponent(const Vec3& where, float facing, const PlayerTraits& traits) {
  place(kOpponent, where, facing, traits);
}

void Practice::place_keeper(const Vec3& where, float facing, const PlayerTraits& traits) {
  place(kKeeper, where, facing, traits);
  match_.goalkeepers[1] = kKeeper, state_->keepers[1] = {}, state_->keepers[1].decides = state_->random[kKeeper];
}

void Practice::place_ball(const Vec3& place, bool his) {
  state_->control = {}, state_->distances = {};
  if (his) state_->control.owner = kPlayer;
  ground_.place_ball(*state_, place);
}

void Practice::place_penalty() {
  constexpr float kAhead = 90.0f, kOut = 270.0f;
  const PlayerTraits taker = traits_[kPlayer];
  const Vec3 ball{kPitch.penalty_mark_x, kBallRadius, 0};
  const PenaltyStand stand = penalty_stand(animation_, taker_of(taker), taker.size(), ball, kAhead);
  place_player({stand.place.x, 0, stand.place.z}, stand.facing);
  state_->actions[kPlayer].kind = kWaitsAtPenalty;
  if (plays(kKeeper)) place_keeper({kPitch.goal.line, 0, 0}, kOut, PlayerTraits{traits_[kKeeper]});
  place_ball(ball);
}

PlayerFrame Practice::frame_for_one(const Pad& pad, PlayerOrder* order) {
  const PlayerFrame played = keeper_has_ball() ? frame({}, order, &pad) : frame(pad, order);
  for (const int player : {kPlayer, kKeeper}) state_->commands[static_cast<size_t>(player)].buttons_before = pad.buttons;   // a button that is still held when the ball changes hands is no new press
  return played;
}

PlayerFrame Practice::frame(const Pad& pad, PlayerOrder* order, const Pad* second) {
  begin_frame(*state_);
  MoveMatch match = match_;
  match.frame = match.phase_frames = static_cast<int32_t>(state_->frame);
  match.level[1] = second ? 0 : kLevel;
  match.user_setting = {MoveMatch::kUsualSetting, second ? MoveMatch::kUsualSetting : MoveMatch::kNoUser};
  if (const int32_t does = state_->actions[kPlayer].kind; does == kWaitsAtPenalty || (does == kPenalty && state_->control.touch_player != kPlayer))
    match.phase = 3, match.restart = kPenaltyRestart, match.restart_side = 0, match.taker = kPlayer;
  else if (state_->control.touch_restart != 0) match.phase_frames = match.frame - state_->control.touch_frame + 1;   // play began with that touch
  settle_possession(*state_, match, setting_);
  look_ahead(*state_, traits_, match, setting_);
  std::array<PlayerDecision, 22> decisions;
  // The second user has the goalkeeper while the ball is his: in his hands or, once he has dropped it, at his feet. Otherwise the goalkeeper thinks for himself.
  const bool steers_keeper = second && keeper_has_ball(), at_feet = steers_keeper && !state_->control.held_by(kKeeper);
  if (!steers_keeper) state_->commands[kKeeper] = {.buttons_before = second ? second->buttons : 0};
  const auto decide = [&](int player) -> PlayerDecision {
    const PlayerTraits& traits = traits_[static_cast<size_t>(player)];
    if (player == kPlayer) return steer_player(*state_, player, pad, traits, match, setting_);
    if (player == kOpponent) return second && !steers_keeper ? steer_player(*state_, player, *second, traits, match, setting_) : command_player(*state_, player, {}, traits, match, setting_);
    if (at_feet) return steer_player(*state_, player, *second, traits, match, setting_);
    if (!steers_keeper) return keeper_order(*state_, player, traits_, match, setting_);
    const PlayerCommand command = user_command(*state_, player, *second, traits, match, setting_);
    return keeper_order(*state_, player, traits_, match, setting_, &command);
  };
  for (const int player : kAll)
    if (plays(player)) decisions[static_cast<size_t>(player)] = decide(player);
  renew_plans(*state_, traits_, match, setting_);
  if (order) *order = decisions[kPlayer].order;
  settle_side(*state_, match);
  settle_claims(*state_, match, setting_);
  *published_ = *state_;
  ground_.around.last_touch = last_touch_of(*state_);
  const PlayerContacts contacts(*published_, traits_, match, setting_);
  PlayersInTurn turns(*state_);
  PlayerFrame played;
  for (const int player : kAll) {
    if (!plays(player)) continue;
    const size_t i = static_cast<size_t>(player);
    const std::optional<StaggerSituation> hit = contacts.judge(player);
    const StaggerSituation* by = hit ? &*hit : nullptr;
    const PlayerFrame out = player == kKeeper && !at_feet ? move_player_frame(*state_, player, decisions[i].order, traits_[i], match, setting_, by) : follow_command(*state_, player, decisions[i], traits_[i], match, setting_, by);
    if (player == kPlayer) played = out;
    turns.acted(player, *published_);
  }
  turns.all_acted();
  contacts.push(*state_);
  const std::vector<BodyPart> rods = contacts.rods(*state_);
  ground_.around.rods = rods;
  for (const int player : kAll) {
    if (!plays(player)) continue;
    const size_t i = static_cast<size_t>(player);
    ground_.around.players[i] = player_at_ball(*state_, i, traits_[i], setting_, match.rate);
    ground_.around.limbs[i] = limbs_of(state_->bodies[i]);
    ground_.around.hips[i] = hips_of(state_->bodies[i], traits_[i].performer(setting_.animation, match.rate));
  }
  finish_ball_frame(*state_, ground_.stadium, ground_.around);
  ground_.around.rods = {};
  return played;
}

}  // namespace pes::platform
