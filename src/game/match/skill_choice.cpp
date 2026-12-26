// What a command for a skill move means for this player: a combination is drawn, the foot and the skills decide between variants (0x1407D8E20,
// 0x1407D9F90, 0x1407DA3C0, 0x1407D8290, 0x1407D9570), and whether the trick is possible with the ball where it is (0x1407DD8D0).
#include <array>
#include <cmath>

#include "match/section_reader.h"
#include "match/skill_rules.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {

constexpr int16_t kNo = kNoTrickRow;
// 0x1425EC290: the row of the clip table for tricks 44 to 150, for a player who stands, runs, sprints or turns.
constexpr std::array<std::array<int16_t, 4>, 107> kRows = {{
    {kNo, kNo, kNo, kNo}, {1153, 1155, 1155, 1153}, {1152, 1154, 1154, 1152}, {1163, 1165, 1165, 1163}, {1162, 1164, 1164, 1162},
    {1112, 1114, 1114, 1112}, {1111, 1113, 1113, 1111}, {1126, 1128, 1128, kNo}, {1125, 1127, 1127, kNo}, {1183, 1185, 1185, 1219},
    {1182, 1184, 1184, 1218}, {1175, 1177, 1177, 1217}, {1174, 1176, 1176, 1216}, {1036, 1038, 1038, 1213}, {1035, 1037, 1037, 1212},
    {1145, 1147, 1147, 1145}, {1144, 1146, 1146, 1144}, {1159, 1161, 1161, kNo}, {1158, 1160, 1160, kNo}, {1040, 1042, 1042, 1040},
    {1039, 1041, 1041, 1039}, {kNo, kNo, kNo, kNo}, {kNo, kNo, kNo, kNo}, {1096, 1104, 1108, 1096}, {1095, 1103, 1107, 1095}, {1199, kNo, kNo, kNo},
    {1198, kNo, kNo, kNo}, {1102, 1106, 1110, 1102}, {1101, 1105, 1109, 1101}, {1183, 1185, 1185, kNo}, {1182, 1184, 1184, kNo},
    {1187, 1189, 1189, 1219}, {1186, 1188, 1188, 1218}, {1187, 1189, 1189, kNo}, {1186, 1188, 1188, kNo}, {1072, 1074, 1074, 1072},
    {1071, 1073, 1073, 1071}, {1080, 1082, 1082, 1080}, {1079, 1081, 1081, 1079}, {1090, 1094, 1094, 1090}, {1089, 1093, 1093, 1089},
    {1149, 1151, 1151, 1149}, {1148, 1150, 1150, 1148}, {1076, 1078, 1078, 1076}, {1075, 1077, 1077, 1075}, {1215, kNo, kNo, 1215},
    {1214, kNo, kNo, 1214}, {1084, 1088, 1088, kNo}, {1083, 1087, 1087, kNo}, {kNo, 1118, 1118, kNo}, {kNo, 1117, 1117, kNo},
    {1221, 1223, 1223, 1221}, {1220, 1222, 1222, 1220}, {1068, 1070, 1070, 1068}, {1067, 1069, 1069, 1067}, {1133, 1135, 1135, 1133},
    {1132, 1134, 1134, 1132}, {1139, 1143, 1143, 1139}, {1138, 1142, 1142, 1138}, {kNo, 1124, kNo, kNo}, {kNo, 1123, kNo, kNo}, {1137, kNo, kNo, kNo},
    {1136, kNo, kNo, kNo}, {1098, kNo, kNo, kNo}, {1097, kNo, kNo, kNo}, {1100, kNo, kNo, kNo}, {1099, kNo, kNo, kNo}, {kNo, 1120, 1120, kNo},
    {kNo, 1119, 1119, kNo}, {kNo, 1122, 1122, kNo}, {kNo, 1121, 1121, kNo}, {1052, 1054, 1054, 1052}, {1051, 1053, 1053, 1051},
    {1056, 1058, 1058, 1056}, {1055, 1057, 1057, 1055}, {1060, 1062, 1062, 1060}, {1059, 1061, 1061, 1059}, {1064, 1066, 1066, 1064},
    {1063, 1065, 1065, 1063}, {1153, 1167, 1167, 1153}, {1152, 1166, 1166, 1152}, {1169, 1169, 1169, 1153}, {1168, 1168, 1168, 1152},
    {1086, 1088, 1088, kNo}, {1085, 1087, 1087, kNo}, {1044, 1046, 1046, 1044}, {1043, 1045, 1045, 1043}, {1048, 1050, 1050, 1048},
    {1047, 1049, 1049, 1047}, {1225, 1235, 1235, 1225}, {1224, 1234, 1234, 1224}, {1227, 1235, 1235, 1227}, {1226, 1234, 1234, 1226},
    {1229, 1237, 1237, 1229}, {1228, 1236, 1236, 1228}, {1231, 1239, 1239, 1231}, {1230, 1238, 1238, 1230}, {1233, 1241, 1241, 1233},
    {1232, 1240, 1240, 1232}, {1243, 1243, 1243, 1243}, {1242, 1242, 1242, 1242}, {1245, 1038, 1038, 1213}, {1244, 1038, 1038, 1213},
    {1092, 1092, 1092, 1092}, {1091, 1091, 1091, 1091}, {1153, 1157, 1157, 1153}, {1152, 1156, 1156, 1152},
}};
// 0x1425EC130: the trick for a command, for the one side and the other.
struct Pair { int8_t command; int16_t one, other; };
constexpr Pair kTricks[] = {{8, 55, 56},  {9, 53, 54},  {10, 73, 74}, {11, 57, 58},   {17, 63, 64},   {20, 45, 46},   {24, 97, 98},   {26, 91, 92}, {27, 59, 60}, {28, 83, 86}, {29, 85, 84},
                            {32, 65, 66}, {35, 69, 70}, {36, 133, 134}, {37, 137, 138}, {38, 139, 140}, {39, 141, 142}, {40, 143, 144}, {41, 53, 54}, {42, 53, 54}, {43, 53, 54}};
int32_t usual_trick(int32_t command, bool other) {
  for (const Pair& p : kTricks)
    if (p.command == command) return other ? p.other : p.one;
  return kNoTrick;
}

}  // namespace

SkillConstants decode_skill_constants(std::span<const uint8_t> feint, std::span<const uint8_t> dribble) {
  SkillConstants c;
  bool unused = false;
  int32_t skipped = 0, everyone = 0;
  SectionReader first(feint), second(dribble);
  first.read_flags(unused, c.strict), first.read(skipped), first.read(everyone);
  second.read_flags(unused, c.plain_passing);
  c.everyone_special = everyone == 1;
  return c;
}

int32_t trick_row(int32_t trick, SkillPace pace) {
  constexpr std::array<int16_t, 4> kPast[] = {{1138, 1140, 1140, 1138}, {1139, 1141, 1141, 1139}}, kFlick[] = {{1129, kNo, kNo, 1129}, {1130, kNo, kNo, 1130}};
  const auto at = static_cast<size_t>(pace);
  if (trick == 15 || trick == 16) return kPast[trick - 15][at];
  if (trick == 22 || trick == 23) return kFlick[trick - 22][at];
  if (trick < kFirstTrick || trick >= kNoTrick) return kNoTrickRow;
  return kRows[static_cast<size_t>(trick - kFirstTrick)][at];
}

bool out_of_kick(int32_t t) { return one_of(t, {12, 49, 50, 67, 68, 71, 72, 93, 94, 103, 104}) || (t >= 107 && t <= 114); }
bool with_long_start(int32_t t) { return (t >= 8 && t <= 10) || is_scissors(t); }

float SkillRules::ball_kmh() const {
  const Vec3 step = ball_in(2) - ball_in(1);
  return kmh_from(std::sqrt(step.z * step.z + step.x * step.x), rate());
}

SkillRules::Near SkillRules::opponent_soon(float within) const {
  Near near{nearest_opponent(s, p.facing, 0.0f, 0.0f, within)};
  if (near.player <= 21) {
    const MoveNeighbour& o = s.players[static_cast<size_t>(near.player)];
    near.distance = level(p.position, o.position + o.step);
  }
  return near;
}

SkillPace SkillRules::present_pace() const {
  const auto by_speed = [&](float runs, float sprints) { return s.kmh <= runs ? SkillPace::standing : s.kmh > sprints ? SkillPace::sprinting : SkillPace::running; };
  if (view.hand_over) return view.hand_over->stands_still ? SkillPace::standing : s.kmh > 8.6f && view.hand_over->turns ? SkillPace::turning : by_speed(8.6f, 22.0f);
  switch (s.action) {
    case 4: return view.dribble_class == 1 || view.dribble_class == 5 ? SkillPace::standing : by_speed(11.0f, 19.0f);
    case 5:
      if (s.kmh <= 12.0f || (view.dribble_class == 5 && s.clip_frames > touch_frame(p.clip))) return SkillPace::standing;
      if (view.dribble_class == 6) return s.kmh > 22.0f ? SkillPace::sprinting : SkillPace::running;
      return view.column >= 7 && view.column <= 10 ? SkillPace::running : SkillPace::turning;
    default: return std::fabs(turn_between(p.facing, math::direction_degrees(p.position - p.position_before))) <= 78.75f ? by_speed(8.8f, 19.0f) : SkillPace::standing;
  }
}

float SkillRules::play_speed(int32_t trick) const {
  uint8_t ability = view.dribbling;
  if (s.runner.short_energy <= 20) ability = static_cast<uint8_t>(ability + s.runner.short_energy - 20);
  const float v = static_cast<float>(ability), share = v > 40.0f ? v < 99.0f ? (v - 40.0f) / 59.0f : 1.0f : 0.0f;
  const float speed_now = (faster_when_small(s.runner.body) * (trick == 145 || trick == 146 ? 0.6f : 0.75f) + 0.99375f) + (share * share) * 0.1f;
  switch (trick) {
    case 53: case 54: return has(Skill::ScissorsFeint) ? speed_now + 0.025f : speed_now;
    case 59: case 60: return has(Skill::CrossOverTurn) ? speed_now + 0.025f : speed_now + -0.05f;
    case 109: case 110: return 1.0f;
    default: return speed_now;
  }
}

// Now and then a flick of the stronger foot comes instead: over the ball or behind the standing leg.
int32_t SkillRules::special_foot(int32_t number, bool side) {
  const int32_t drawn = random.below(10);
  const bool one_side = column == 5 || column == 6, other_side = column == 11 || column == 12;
  if (!(one_side && !view.left_footed) && !(other_side && view.left_footed)) return number;
  if (drawn >= 4) return number;
  if (side == one_side) return stands() && has(Skill::Rabona) ? 31 : number;
  return has(Skill::FlipFlap) ? 34 : number;
}

void SkillRules::draw_combination() {
  const int32_t command = o.number;
  if (command < 0 || command > 7) return;
  if (command == draw.command && column == draw.column) {
    o.number = pace == SkillPace::turning && draw.number == 10 ? 9 : draw.number;
    o.other_side = draw.other_side != 0;
    return;
  }
  const int32_t drawn = random.below(100);
  const bool first_half = column <= 8;
  const auto pick = [&](std::initializer_list<int32_t> list) { return list.begin()[static_cast<size_t>(drawn) % list.size()]; };
  switch (command) {
    case 0: {
      if (column == 0 || column == 17) o.number = 17;
      else if (one_of(column, {1, 2, 15, 16})) o.number = pick({17, 27});
      else if (one_of(column, {3, 4, 13, 14})) o.number = pick({17, 20, 27, 24});
      else if (one_of(column, {5, 6})) o.number = pick({17, 20, 27, 28, 24});
      else if (one_of(column, {11, 12})) o.number = pick({17, 20, 27, 29, 24});
      else o.number = pick({17, 20, 24});
      if (o.number == 27) o.other_side = first_half;
      else if (o.number == 20 && (column < 7 || column > 10)) o.other_side = !first_half;
      else o.other_side = drawn >= 50;
      o.number = special_foot(o.number, o.other_side);
      break;
    }
    case 1:
      o.number = pick({9, 8, 11, 10}), o.other_side = drawn >= 50;
      break;
    case 2: {
      if (column == 0 || column == 17) {
        o.number = kNoTrick;
        break;
      }
      if (column >= 7 && column <= 10) {
        o.number = 20, o.other_side = column == 10;
        break;
      }
      const bool turns = has(Skill::MarseilleTurn), cuts = has(Skill::CrossOverTurn), wide = one_of(column, {1, 2, 15, 16});
      if (turns && !cuts) o.number = 20;
      else if ((!turns && (cuts || wide)) || pace == SkillPace::sprinting) o.number = 27;
      else o.number = pace == SkillPace::running ? 20 : pick({20, 27});
      o.other_side = first_half ? o.number != 20 : o.number == 20;
      break;
    }
    case 3: case 4: {
      const bool other = command == 3, elastic = has(Skill::FlipFlap), flips = has(Skill::DoubleTouch);
      const bool inside = other ? column == 5 || column == 6 : column == 11 || column == 12;
      if (!inside || (!elastic && flips && drawn <= 80)) o.number = 17;
      else if (elastic && !flips && drawn <= 80) o.number = other ? 28 : 29;
      else o.number = other ? pick({17, 28, 28, 17}) : pick({17, 29, 29, 17});
      o.number = special_foot(o.number, other);
      o.other_side = o.number == 17 ? !other : other;
      break;
    }
    case 5: o.number = column == 0 || column == 17 ? kNoTrick : 24; break;
    default:
      o.number = has(Skill::ScissorsFeint) ? pick({8, 10, 10, 10, 10, 10, 10}) : 11, o.other_side = command == 6;
  }
  draw = {command, o.number, o.other_side, static_cast<int8_t>(column)};
}

int32_t SkillRules::trick_for() {
  switch (o.number) {
    case 12: return better_trick(turning_trick());
    case 15: case 16: return better_trick(passing_trick());
    case 24: case 26: case 28: case 29: case 35: return better_trick(usual_trick(o.number, view.left_footed));
    case 31: return has(Skill::Rabona) ? (view.left_footed ? 90 : 89) : kNoTrick;
    case 34: return has(Skill::FlipFlap) ? (view.left_footed ? 88 : 87) : kNoTrick;
    default: break;
  }
  int32_t trick = o.number;
  if (o.number < kFirstTrick) {
    trick = usual_trick(o.number, o.other_side);
    if (trick == kNoTrick) return better_trick(o.number);
  } else {
    return better_trick(trick);
  }
  if ((trick >= 53 && trick <= 58) && !(trick >= 55 && !stands() && view.controls == 0) && special()) {
    if (!stands()) {
      if (pace != SkillPace::turning && view.controls == 1) trick = one_of(trick, {53, 55, 57}) ? 53 : 54;
    } else if (ball_kmh() <= 0.0f) {
      trick = trick == 58 ? 146 : 145;
    }
  } else if (trick == 133 || trick == 134) {
    const bool ball_on_side = turn_between(p.facing, direction(p.position, ball_in(0))) >= 0.0f;
    if (o.other_side == ball_on_side) trick += 2;
  }
  return better_trick(trick);
}

// Command 12: he turns away with the ball, behind his standing leg or with the sole.
int32_t SkillRules::turning_trick() {
  const bool kicking = is_open_play_kick(s.action), away_from_kick = kicking && view.kick_technique == 11 && !stands() && pace != SkillPace::turning;
  const auto carries_and_has = [&](int32_t trick) { return has_clip(row_for(trick, pace), column); };
  bool other = kicking && p.mirrored;
  if (!o.undirected) {
    const Vec3 ball = ball_in(frames(14, speed) + 1);
    const int32_t near = nearest_opponent(s, p.facing, 0.0f, 0.0f, 360.0f);
    float distance = 1e9f;
    int32_t side = 9;
    if (near <= 21) {
      const MoveNeighbour& n = s.players[static_cast<size_t>(near)];
      const Vec3 there = plus(n.position, static_cast<float>(frames(14, speed) + 1), n.step);
      distance = level(ball, there), side = turn_class(facing_to(direction(ball, there)));
    }
    if (!kicking) {
      const float to_line = turn_between(p.facing, s.to_line);
      other = std::fabs(to_line) < 135.0f ? to_line < 0.0f : view.left_footed;
    }
    // From here on the same for both feet, the columns seen from the other side.
    const int32_t col = other ? column : 17 - column, near_side = other ? side : 17 - side;
    const auto variant = [&](int32_t for_one) { return for_one + (other ? 1 : 0); };
    int32_t trick = variant(71);
    if (distance <= 1.25f && (near_side == 3 || near_side == 4) && col >= 3 && col <= 5 && has_clip(row_for(variant(93), pace), column)) trick = variant(93);
    else if ((listed(kShortTurn) || view.number == kQuickTurns[0] || view.number == kQuickTurns[1]) && (col == 3 || col == 4) && carries_and_has(variant(51))) trick = variant(51);
    else if (listed(kLongTurn) && carries_and_has(variant(103))) trick = variant(103);
    else if (has(Skill::CutBehindAndTurn) && pace != SkillPace::sprinting && carries_and_has(variant(49))) trick = variant(49);
    if (pace == SkillPace::sprinting && (trick == 71 || trick == 72)) return column <= 3 ? 68 : column >= 14 ? 67 : trick;
    return trick;
  }
  if (!kicking && turn <= 0.0f) other = true;
  if (away_from_kick) return other ? 112 : 111;
  if (has(Skill::Rabona) && (view.left_footed != other || view.weak_foot_use > 2) && carries_and_has(other ? 111 : 112)) return other ? 111 : 112;
  if (owns_ball() && ball_kmh() < 4.0f) {
    if (special() && angle(p.facing, s.to_line) < 33.75f && view.to_goal > 10.0f && view.to_goal < 25.0f) return other ? 110 : 109;
    if (random.below(10) < 8) return other ? 108 : 107;
  }
  return other ? 68 : 67;
}

// Commands 15 and 16: past an opponent, to the side on which he is not.
int32_t SkillRules::passing_trick() const {
  if (view.constants.plain_passing) {
    if (s.action >= 4 && s.action <= 6) return 14;
    return column <= 1 ? 101 : column == 8 || column == 9 ? 16 : column == 16 ? 102 : 15;
  }
  int32_t trick = kNoTrick;
  const int32_t soon = frames(20, speed) + 1;
  const Vec3 ball = ball_in(soon);
  const auto place_in = [](const MoveNeighbour& n, int32_t in) { return plus(n.position, static_cast<float>(in), n.step); };
  if (const int32_t near = nearest_opponent(s, p.facing, 0.0f, 0.0f, 80.0f); near <= 21) {
    const MoveNeighbour& n = s.players[static_cast<size_t>(near)];
    const Vec3 there = place_in(n, soon);
    const float now = direction(ball, there), later = direction(ball, place_in(n, frames_of(18.0f, rate()) + soon));
    const float distance = level(ball, there), most = n.kmh >= 11.0f && std::fabs(math::turn(p.facing, math::wrapped_degrees(n.way))) < 67.5f ? 1.5f : 2.5f;
    const float share = distance > 0.5f ? distance < 2.5f ? (distance - 0.5f) * 0.5f : 1.0f : 0.0f;
    if (most >= distance && 22.5f - share * 11.25f >= std::fabs(math::turn(o.aim, later)))
      trick = std::fabs(math::turn(p.facing, now)) > std::fabs(math::turn(p.facing, o.aim)) ? 16 : 15;
  }
  if (const int32_t near = nearest_opponent(s, p.facing, 0.0f, 0.0f, 157.5f); near <= 21) {
    const MoveNeighbour& n = s.players[static_cast<size_t>(near)];
    const Vec3 there = place_in(n, soon);
    const float distance = level(ball, there), most = n.kmh >= 11.0f && std::fabs(math::turn(p.facing, math::wrapped_degrees(n.way))) < 45.0f ? 3.0f : 4.0f;
    const float share = distance > 0.0f ? distance < 4.0f ? distance * 0.25f : 1.0f : 0.0f;
    if (most >= distance && 45.0f - share * 11.25f >= std::fabs(math::turn(o.aim, direction(ball, there)))) {
      if (column <= 4) return 101;
      if (column >= 13) return 102;
    }
  }
  return trick;
}

int32_t SkillRules::better_trick(int32_t trick) const {
  const float ahead = opponent_soon(30.0f).distance;
  const bool left = view.left_footed, runs = pace == SkillPace::running || pace == SkillPace::sprinting, turns = has(Skill::MarseilleTurn);
  const auto drags = [&] { return stands() && (view.number == kDragsBack || (has(Skill::Sombrero) && turns && has(Skill::FlipFlap))); };
  switch (trick) {
    case 22: return ahead < 9.0f || opponent_soon(180.0f).distance < 6.0f || view.to_goal < 30.0f ? 23 : 22;
    case 45:
      if (turns && runs && (column == 1 || column == 2)) return 125;
      if (turns && column >= 3 && column <= 5) return 61;
      return view.weak_foot_use < 1 && left ? 48 : 45;
    case 46:
      if (turns && runs && (column == 15 || column == 16)) return 126;
      if (turns && column >= 12 && column <= 14) return 62;
      return view.weak_foot_use < 1 && !left ? 47 : 46;
    case 53: return special() ? 75 : 53;
    case 54: return special() ? 76 : 54;
    case 73: return special() ? 77 : 73;
    case 74: return special() ? 78 : 74;
    case 63: case 64: {  // the same for both sides, the columns seen from the other one
      const bool other = trick == 64, near = ahead <= 4.0f && has(Skill::StepOnSkillControl);
      const int32_t col = other ? 17 - column : column;
      const bool all = has(Skill::ScissorsFeint) && has(Skill::CutBehindAndTurn) && has(Skill::StepOnSkillControl);
      if (has(Skill::DoubleTouch)) {
        trick = other ? 130 : 129;
        if (col != 11 && col != 12 && has(Skill::StepOnSkillControl) && has(Skill::FlipFlap)) trick = other ? 132 : 131;
      }
      if ((col == 11 || col == 12) && near) return other ? 132 : 131;
      if (stands() && (col == 13 || col == 14) && all && has(Skill::Rabona)) return other ? 116 : 115;
      if ((col == 5 || col == 6) && all) return col == 6 && has(Skill::Rabona) && left == other ? (other ? 120 : 119) : other ? 116 : 115;
      return trick;
    }
    case 83: return view.number == kOwnElastico ? 147 : has(Skill::FlipFlap) ? 81 : 83;
    case 84: return view.number == kOwnElastico || view.constants.everyone_special ? 148 : has(Skill::FlipFlap) ? 82 : 84;
    case 85: return has(Skill::FlipFlap) ? 79 : 85;
    case 86: return has(Skill::FlipFlap) ? 80 : 86;
    case 91: return drags() ? 127 : 91;
    case 92: return drags() ? 128 : 92;
    case 97:
      if (listed(kBallRoulette) && ahead <= 4.0f && column >= 7 && column <= 10) return 105;
      if (column >= 13 && has(Skill::CutBehindAndTurn)) return 99;
      return column >= 6 && column <= 10 && has(Skill::ScotchMove) ? 95 : 97;
    case 98:
      if (listed(kBallRoulette) && ahead <= 4.0f && column >= 7 && column <= 10) return 106;
      if (column <= 4 && has(Skill::CutBehindAndTurn)) return 100;
      return column >= 7 && column <= 11 && has(Skill::ScotchMove) ? 96 : 98;
    default: return trick;
  }
}

bool SkillRules::possible(int32_t trick) const {
  if (trick == 35 || (trick >= 107 && trick <= 110)) return (s.action != 5 || (view.column >= 3 && view.column <= 14)) && ball_kmh() < 8.0f && owns_ball();
  if (trick != 1 && !(trick >= 6 && trick <= 11) && !is_scissors(trick)) return true;
  if (view.hand_over ? angle(p.facing, math::direction_degrees(p.position - p.position_before)) > 150.0f : s.action == 5 && (view.column < 3 || view.column > 14)) return false;
  const float ball = ball_kmh();
  const bool ahead = view.column >= 7 && view.column <= 10;
  bool can = owns_ball();
  if (ball < 8.0f) {
    if (ball < 5.5f && s.kmh >= 11.0f && trick != 9 && !one_of(trick, {53, 54, 75, 76})) can = false;
  } else {
    const float way = direction(ball_in(0), ball_in(10)), aside = math::turn(p.facing, way);
    const float off = math::turn(direction(p.position_before, p.position), way);
    if ((p.spins ? 45.0f : 20.0f) >= std::fabs(off) && std::fabs(aside) <= 20.0f) can = true;
    else if (s.action != 5 || ahead) can = (s.action == 4 && ahead) || s.action == 18;
    else can = std::fabs(aside) < 140.0f;
  }
  if ((trick == 9 || (trick >= 53 && trick <= 58) || trick == 75 || trick == 76) && s.action == 5 && !ahead && ball < 9.0f && !view.constants.strict) return false;
  return can;
}

SkillDecision choose_skill(const SkillOrder& order, const PlayerMovement& motion, const SkillView& view, SkillDraw& draw, MatchRandom& random) {
  return SkillRules(order, motion, view, draw, random).decide();
}

}  // namespace pes::match
