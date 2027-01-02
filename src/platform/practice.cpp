#include "practice.h"

#include <algorithm>
#include <cmath>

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

std::array<TeamSheet, 2> trial_sheets() {
  using enum Role;
  // Places as in the editor of a game plan: in the own half, the formation pushed together.
  const PlannedShape three{{none, centre_back, centre_back, full_back, full_back, defensive_midfielder, centre_midfielder, centre_midfielder, winger, winger, centre_forward},
                           {{{-50, 0, 0}, {-41, 0, 8}, {-41, 0, -8}, {-39, 0, 23}, {-39, 0, -23}, {-29, 0, 0}, {-25, 0, 14}, {-25, 0, -14}, {-14, 0, 21}, {-14, 0, -21}, {-9, 0, 0}}}};
  const PlannedShape one{{none, centre_back, centre_back, full_back, full_back, defensive_midfielder, defensive_midfielder, side_midfielder, side_midfielder, attacking_midfielder, centre_forward},
                         {{{-50, 0, 0}, {-41, 0, 8}, {-41, 0, -8}, {-39, 0, 23}, {-39, 0, -23}, {-30, 0, 10}, {-30, 0, -10}, {-20, 0, 23}, {-20, 0, -23}, {-20, 0, 0}, {-9, 0, 0}}}};
  constexpr std::array<uint8_t, 5> kMiddle{5, 5, 5, 5, 5};
  return {TeamSheet{.plan = {three, three, three}, .numbers = kMiddle}, TeamSheet{.plan = {one, one, one}, .numbers = kMiddle}};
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
      contacts_(decode_contact_limits(player_tuning_["contact.o"])), team_{decode_shape_tuning(team_tuning_["basePosition.o"]), decode_walk_tuning(team_tuning_["basePosition.o"]), decode_dribble_touches(player_tuning_["ballplayer.o"]), decode_mark_tuning(team_tuning_["defenceMark.o"]), decode_cover_tuning(team_tuning_["defenceCover.o"], team_tuning_["defence.o"])},
      ground_(files_, match_tuning_, kPitch), setting_{animation_, moving_, dribbling_, trapping_, skills_, ground_.ball, ground_.stadium.world, kicking_, decode_kick_gauge(match_tuning_["pes15Test.o"]), gestures_, contacts_, decode_tackle_constants(player_tuning_["tackle.o"]), decode_slide_constants(player_tuning_["sliding.o"]), decode_duel_constants(team_tuning_["pairAnime.o"]), decode_dodge_constants(player_tuning_["tackle.o"], match_tuning_["pes15Test.o"]), decode_press_constants(match_tuning_["pes15Test.o"]), decode_block_constants(player_tuning_["block.o"]), decode_save_constants(player_tuning_["gk.o"]), decode_hand_reach(player_tuning_["gk.o"], player_tuning_["goalKick.o"])},
      match_{.pitch = kPitch, .rate = kRate}, state_(std::make_unique<MatchState>()), published_(std::make_unique<MatchState>()) {
  traits_[kPlayer] = traits;
  for (size_t p = 0; p < state_->random.size(); ++p) state_->random[p] = MatchRandom{seed + 3 + static_cast<uint32_t>(p)};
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
  state_->control = {}, state_->distances = {}, state_->out_frames = 0;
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

void Practice::place_teams(const std::array<TeamSheet, 2>& sheets, const PlayerTraits& traits, const PlayerTraits& keeper, bool user) {
  MatchTeams teams{.sheets = sheets, .level = kLevel};
  for (size_t player = 0; player < teams.traits.size(); ++player) teams.traits[player] = player % kShapeMen == 0 ? keeper : traits, teams.plays[player] = true;
  place_teams(teams, user);
}

void Practice::place_teams(const MatchTeams& teams, bool user) {
  sheets_ = teams.sheets, traits_ = teams.traits, named_ = teams.plays, level_ = teams.level, user_ = user;
  begin_play();
}

void Practice::begin_play() {
  const uint32_t frame = state_->frame;
  const std::array<MatchRandom, kPlayers> random = state_->random;
  *state_ = {};
  state_->frame = frame, state_->random = random;
  present_ = {}, match_.goalkeepers = MoveMatch{}.goalkeepers;
  for (int player = 0; player < kPlayers; ++player) {
    if (!named_[static_cast<size_t>(player)]) continue;
    const size_t side = static_cast<size_t>(team_of(player)), man = static_cast<size_t>(player % kShapeMen);
    const float up = attack_sign(player);
    const Vec3& there = (*sheets_)[side].plan[static_cast<size_t>(PlanPhase::kick_off)].places[man];
    place(player, {up * there.x, 0.0f, up * there.z}, up > 0.0f ? 90.0f : 270.0f, PlayerTraits{traits_[static_cast<size_t>(player)]});
    if (man != 0) continue;
    match_.goalkeepers[side] = player, state_->keepers[side].decides = state_->random[static_cast<size_t>(player)];
  }
  for (size_t side = 0; side < 2; ++side) state_->teams[side].draws = state_->random[side * kShapeMen + 1];
  place_ball({0.0f, kBallRadius, 0.0f});
  MoveMatch match = match_now({});
  match.phase_frames = 0;
  TeamsInFrame(*state_, *sheets_, team_, traits_, match, setting_).think();   // they begin with the whole shape of now
}

PlayerFrame Practice::frame_for_one(const Pad& pad, PlayerOrder* order) {
  if (sheets_) return frame(pad, order);
  const PlayerFrame played = keeper_has_ball() ? frame({}, order, &pad) : frame(pad, order);
  for (const int player : {kPlayer, kKeeper}) state_->commands[static_cast<size_t>(player)].buttons_before = pad.buttons;   // a button that is still held when the ball changes hands is no new press
  return played;
}

MoveMatch Practice::match_now(const std::array<const Pad*, 2>& users) const {
  MoveMatch match = match_;
  match.frame = match.phase_frames = static_cast<int32_t>(state_->frame);
  for (size_t side = 0; side < 2; ++side) match.level[side] = users[side] ? 0 : level_, match.user_setting[side] = users[side] ? MoveMatch::kUsualSetting : MoveMatch::kNoUser;
  if (const int32_t does = state_->actions[kPlayer].kind; does == kWaitsAtPenalty || (does == kPenalty && state_->control.touch_player != kPlayer))
    match.phase = 3, match.restart = kPenaltyRestart, match.restart_side = 0, match.taker = kPlayer;
  else if (state_->control.touch_restart != 0) match.phase_frames = match.frame - state_->control.touch_frame + 1;   // play began with that touch
  return match;
}

std::array<int32_t, 2> Practice::men_at_ball(bool second) const {
  if (!sheets_) return {kPlayer, kOpponent};
  std::array<int32_t, 2> men{kNoPlayer, kNoPlayer};
  const int32_t owner = state_->control.owner;
  for (int32_t side = 0; side < 2; ++side) {
    if (on_pitch(owner) && team_of(owner) != side && !(side == 0 ? user_ : second)) continue;   // the computer sends its men at him by the tasks that it gives them
    for (const int32_t who : {owner, state_->next_play.expected, state_->next_play.first[static_cast<size_t>(side)]}) {
      if (!on_pitch(who) || team_of(who) != side) continue;
      if (who != match_.goalkeepers[static_cast<size_t>(side)]) men[static_cast<size_t>(side)] = who;
      break;
    }
  }
  return men;
}

PlayerFrame Practice::frame(const Pad& pad, PlayerOrder* order, const Pad* second) {
  if (constexpr float kRollsOn = 2.0f; sheets_ && static_cast<float>(state_->out_frames) > kRollsOn * kRate) begin_play();
  begin_frame(*state_);
  const std::array<const Pad*, 2> users{user_ ? &pad : nullptr, second};
  const MoveMatch match = match_now(users);
  settle_possession(*state_, match, setting_);
  look_ahead(*state_, traits_, match, setting_);
  std::array<PlayerDecision, 22> decisions;
  std::array<bool, 22> by_order{};   // or else by a command
  const std::array<int32_t, 2> at_ball = men_at_ball(second != nullptr);
  std::optional<TeamsInFrame> teams;
  if (sheets_) teams.emplace(*state_, *sheets_, team_, traits_, match, setting_);
  const auto decide = [&](int player) -> PlayerDecision {
    const auto i = static_cast<size_t>(player), side = i / kShapeMen;
    const PlayerTraits& traits = traits_[i];
    const Pad* user = users[side];
    // A user has the goalkeeper while the ball is his: in his hands or, once he has dropped it, at his feet. Otherwise the goalkeeper thinks for himself.
    const int32_t keeper = match.goalkeepers[side];
    const bool steers_keeper = user && on_pitch(keeper) && state_->control.owner == keeper;
    if (player == keeper) {
      if (steers_keeper && !state_->control.held_by(player)) return steer_player(*state_, player, *user, traits, match, setting_);
      by_order[i] = true;
      if (!steers_keeper) {
        state_->commands[i] = {.buttons_before = user ? user->buttons : 0};
        return teams ? teams->keeps_goal(player) : keeper_order(*state_, player, traits_, match, setting_);
      }
      const PlayerCommand command = user_command(*state_, player, *user, traits, match, setting_);
      return keeper_order(*state_, player, traits_, match, setting_, &command);
    }
    const bool his = at_ball[side] == player;
    if (teams && (!his || steers_keeper)) {
      by_order[i] = true, state_->commands[i] = {.buttons_before = user ? user->buttons : 0};
      return teams->goes_to_place(player);
    }
    if (teams && !user) return teams->plays_ball(player);
    if (teams) state_->teams[side].men[i % kShapeMen] = {};
    if (user && !steers_keeper) return steer_player(*state_, player, *user, traits, match, setting_);
    return command_player(*state_, player, {}, traits, match, setting_);
  };
  for (int player = 0; player < kPlayers; ++player)
    if (plays(player)) decisions[static_cast<size_t>(player)] = decide(player);
  renew_plans(*state_, traits_, match, setting_);
  if (order && on_pitch(at_ball[0])) *order = decisions[static_cast<size_t>(at_ball[0])].order;
  settle_side(*state_, match);
  if (teams) teams->think();
  settle_claims(*state_, match, setting_);
  *published_ = *state_;
  ground_.around.last_touch = last_touch_of(*state_);
  const PlayerContacts contacts(*published_, traits_, match, setting_);
  PlayersInTurn turns(*state_);
  PlayerFrame played;
  for (int player = 0; player < kPlayers; ++player) {
    if (!plays(player)) continue;
    const size_t i = static_cast<size_t>(player);
    const std::optional<StaggerSituation> hit = contacts.judge(player);
    const StaggerSituation* by = hit ? &*hit : nullptr;
    const PlayerFrame out = by_order[i] ? move_player_frame(*state_, player, decisions[i].order, traits_[i], match, setting_, by) : follow_command(*state_, player, decisions[i], traits_[i], match, setting_, by);
    if (player == at_ball[0]) played = out;
    turns.acted(player, *published_);
  }
  turns.all_acted();
  contacts.push(*state_);
  const std::vector<BodyPart> rods = contacts.rods(*state_);
  ground_.around.rods = rods;
  for (int player = 0; player < kPlayers; ++player) {
    if (!plays(player)) continue;
    const size_t i = static_cast<size_t>(player);
    ground_.around.players[i] = player_at_ball(*state_, i, traits_[i], setting_, match.rate);
    ground_.around.limbs[i] = limbs_of(state_->bodies[i]);
    ground_.around.hips[i] = hips_of(state_->bodies[i], traits_[i].performer(setting_.animation, match.rate));
  }
  finish_ball_frame(*state_, ground_.stadium, ground_.around);
  ground_.around.rods = {};
  if (state_->out_frames != 0 || state_->ball_report.next.area & kOutside) ++state_->out_frames;
  return played;
}

}  // namespace pes::platform
