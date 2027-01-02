#include "ml/career_texts.h"

#include <algorithm>
#include <cstdlib>
#include <iterator>
#include <utility>

#include "competition/derby.h"
#include "ml/date.h"
#include "ml/messages.h"
#include "ml/ml_tables.h"
#include "ml/player_card.h"

namespace pes::ml {
namespace {

using Kind = TextValue::Kind;

constexpr uint32_t kDash = 0x6C0062;     // "-"
constexpr uint32_t kPosition = 0x190098;  // what the original writes for a place beyond the 30th

TextValue text_of(const std::vector<TextTables::Name>& names, int key) {
  const auto it = std::find_if(names.begin(), names.end(), [&](const TextTables::Name& n) { return n.key == key; });
  return {Kind::Text, it == names.end() ? kDash : it->text};
}

// MailStringSetting's value of a kind (0x140EBC8F0), the kinds the mails of ported messages use.
TextValue value(const MlTables& tables, const Mail& m, int kind) {
  const TextTables& t = tables.texts;
  switch (kind) {
    case 0: return {Kind::Team, m.team};
    case 1: return {Kind::Coach, m.coach};
    case 2: {   // an award by its number
      static constexpr uint32_t kAwards[] = {0, 60948528, 60948576, 60948577, 0, 0, 0, 1639022};
      return {Kind::Text, m.code < std::size(kAwards) && kAwards[m.code] ? kAwards[m.code] : 42008664};
    }
    case 3: case 7: return {Kind::Player, m.players[0]};  // 7: all players of the mail
    case 5: return {Kind::Competition, m.reg};
    case 9: return text_of(t.injuries, m.code);
    case 10: return {Kind::Month, m.date};
    case 11: return {Kind::Text, player_field_text(m.number)};
    case 12: return {Kind::Text, view::style_key_text(size_t(m.number))};
    case 15: return {Kind::Text, m.code < t.roles.size() && t.roles[m.code] != 0 && t.roles[m.code] != ~0u ? t.roles[m.code] : kDash};
    case 16: return {Kind::Date, m.date};
    case 18: return {Kind::Number, uint64_t(m.number == -1 ? 0 : m.number)};
    case 19: {
      const auto* row = tables.competitions.kickoff.find(m.reg);
      return row ? TextValue{Kind::Text, row->title} : TextValue{};
    }
    case 21: return m.number == 0 ? TextValue{Kind::Team, m.team} : text_of(t.statuses, m.number);
    case 22: return {Kind::Money, uint64_t(int64_t(m.money))};
    case TextTables::kSum: return {Kind::Money, uint64_t(int64_t(m.number))};
    case 23: return {Kind::Country, uint64_t(m.number)};
    case 24: return {Kind::Text, uint32_t(m.number) > t.places.size() ? kPosition : m.number == 0 ? kDash : t.places[size_t(m.number) - 1]};
    default: return {};
  }
}

const Player* player_of(const World& w, uint64_t ref) {
  const size_t idx = ref & 0xFFFF;
  return (ref >> 32) != 0 && idx < w.players.size() ? &w.players[idx] : nullptr;
}

int32_t amount_of(const World::Message& m) { return int32_t(uint32_t(m.w28) | uint32_t(m.w2a) << 16); }

// 0x1413B41C0: the day the injury ends, and the club of the first derby the injured player misses (variant 1).
void injury(const World& w, const CompetitionTables& t, const World::Message& m, Mail& out) {
  const Player* p = player_of(w, m.a);
  const Team* user = w.user_team();
  if (!p || !user) return;
  out.code = uint8_t(m.w28);
  out.date = date_from_day_number(day_number(w.date) + p->days_out);
  uint32_t first = 0;
  for (const Match& x : w.matches) {
    if (x.home != user->handle && x.away != user->handle) continue;
    if (!date_before(w.date, x.date) || date_before(out.date, x.date) || (first != 0 && !date_before(x.date, first))) continue;
    const uint32_t other = x.home == user->handle ? x.away : x.home;
    if (!pes::competition::get_relation(t.derbies, user->handle, other)) continue;
    first = x.date;
    out.variant = 1;
    out.team = other;
  }
}

// ---- scenes ----

enum When : uint8_t {
  kAlways,
  kLost, kSmall, kLarge,                                  // the scene's number (a goal difference): below -3, -3 to 3, 4 and more
  kOutcome1, kOutcomeNot1, kOutcome2, kOutcomeOther,      // scene 109, SceneRecord::last_outcome
  kDraw0, kDraw1, kDraw2, kDraw3, kDraw4, kDraw5, kDraw6, kDraw7, kDrawOther
};
struct Arg {
  enum Of : uint8_t { None, Coach, Player, Team, Competition, Place, Value, Size, Date, Month, Fee, Text, Chapter } of = None;
  uint32_t n = 0;
};
struct Row { uint8_t scene; When when; uint8_t line, style; uint32_t text; Arg args[4] = {}; };

constexpr Arg kCoach{Arg::Coach}, kValue{Arg::Value}, kSize{Arg::Size}, kDate{Arg::Date}, kMonth{Arg::Month}, kFee{Arg::Fee};
constexpr Arg player(uint32_t n) { return {Arg::Player, n}; }
constexpr Arg team(uint32_t n) { return {Arg::Team, n}; }
constexpr Arg comp(uint32_t n) { return {Arg::Competition, n}; }
constexpr Arg place(uint32_t n) { return {Arg::Place, n}; }
constexpr Arg text(uint32_t n) { return {Arg::Text, n}; }
constexpr Arg chapter(uint32_t n) { return {Arg::Chapter, n}; }

#include "ml/scene_text_rows.h"

bool holds(When when, const SceneRecord& r, int draw) {
  const int v = r.values[0];
  switch (when) {
    case kAlways: return true;
    case kLost: return v <= -4;
    case kSmall: return v > -4 && v < 4;
    case kLarge: return v >= 4;
    case kOutcome1: return r.last_outcome == 1;
    case kOutcomeNot1: return r.last_outcome != 1;
    case kOutcome2: return r.last_outcome == 2;
    case kOutcomeOther: return r.last_outcome != 1 && r.last_outcome != 2;
    case kDrawOther: return draw < 1 || draw > 7;
    default: return draw == when - kDraw0;
  }
}

TextValue value(const TextTables& t, const SceneRecord& r, const std::array<uint16_t, 3>& competitions, const Arg& a) {
  switch (a.of) {
    case Arg::Coach: return {Kind::Coach, 0};
    case Arg::Player: return {Kind::Player, r.players[a.n]};
    case Arg::Team: return {Kind::Team, r.teams[a.n]};
    case Arg::Competition: return {Kind::Competition, competitions[a.n]};
    case Arg::Place: {
      const size_t p = r.places[a.n];
      return {Kind::Text, p >= 1 && p <= t.places.size() ? t.places[p - 1] : 0};
    }
    case Arg::Value: return {Kind::Number, uint64_t(int64_t(r.values[0]))};
    case Arg::Size: return {Kind::Number, uint64_t(std::abs(int64_t(r.values[0])))};
    case Arg::Date: return {Kind::Date, r.dates[0]};
    case Arg::Month: return {Kind::Month, r.dates[0]};
    case Arg::Fee: return {Kind::Money, 0};  // record +0x30, which SceneRecord does not hold: only the closed scenes 67 and 83 name it
    case Arg::Text: return {Kind::Text, a.n};
    case Arg::Chapter: return {Kind::Text, uint64_t(a.n) << 32 | 0x3300AA};
    case Arg::None: break;
  }
  return {};
}

}  // namespace

std::optional<Mail> mail_of(const World& w, const CompetitionTables& t, const World::Message& m) {
  Mail out;
  const auto mail = [&](int row, int variant = 0) { out.mail = row; out.variant = variant; return out; };
  const auto of_player = [&](int row, int variant = 0) { out.players[0] = m.a; return mail(row, variant); };
  switch (m.id) {
    case msg::kRetirement: return of_player(41);
    case msg::kInjuryUser: injury(w, t, m, out); return of_player(19, out.variant);
    case msg::kInjuryMatch: case msg::kInjuryMatchSecond: case msg::kInjuryMatchLight: {
      const Team* user = w.user_team();
      const Player* p = player_of(w, m.a);
      if (!p || !user || p->team0 != user->handle) return std::nullopt;
      injury(w, t, m, out);
      return of_player(m.id == msg::kInjuryMatch ? 17 : 18, out.variant);
    }
    case msg::kInjuryHealed: return of_player(20);
    case msg::kScoutedNobody: return mail(40);
    case msg::kBestPlayer: out.reg = m.w30; return of_player(85);
    case msg::kYouthListed: return of_player(m.w28 >= 6 ? 7 : 6);
    case msg::kLoanEnded: return of_player(34);
    case msg::kPlayerLeft: return of_player(33);
    case msg::kNewSigning: return of_player(35);  // and once in a career mail 5, how a signing trains
    case msg::kScoutedSpecial: {
      const Player* p = player_of(w, m.a);
      out.team = m.team;
      out.number = p ? int32_t(p->w13c & 15) : -1;
      if (m.w28 == 6) out.code = uint8_t(m.w2a);
      return of_player(25, m.w28 == 6 ? 0 : m.w28 == 7 ? 1 : 2);
    }
    case msg::kBackTired: case msg::kBackTiredQualifier: case msg::kBackTiredContinental: case msg::kBackTiredWorldCup: return mail(11);
    case msg::kScoutedPlayers:
      if (m.w28 < 2) return of_player(26);
      out.number = m.w28;
      return mail(26, 1);
    case msg::kGrowthSpurt: {
      const Player* p = player_of(w, m.a);
      const Team* user = w.user_team();
      if (!p || !user) return std::nullopt;
      if (p->team0 == user->handle) return of_player(81);
      if (p->loan_owner != user->handle) return std::nullopt;
      out.team = p->team0;
      return of_player(82);
    }
    case msg::kRoleChanged:  // not for the roles before the first and the three later ones
      if (m.w28 == 1 || m.w28 == 2 || (m.w28 >= 20 && m.w28 <= 22)) return std::nullopt;
      out.code = uint8_t(m.w28);
      return of_player(90);
    case msg::kClubRanking: out.team = m.team; out.number = m.w28; return mail(8);
    case msg::kReviewDone: return mail(9);
    case msg::kEmergencySigning: if (m.team != w.manager_club) return std::nullopt; return mail(39);
    case msg::kRequestRefused: out.team = m.team; return mail(31);
    case msg::kLowOfferValue: out.players = {m.a, m.b, m.c}; return mail(36);
    case msg::kFeeCapOffer: out.team = m.team; out.money = amount_of(m); return of_player(98);
    case msg::kFreeAgreement: out.team = m.team; return of_player(99);
    case msg::kInvited: return mail(12);
    case msg::kMonthlyEleven:
      out.players = {m.a, m.b, m.c}; out.number = m.w28; out.reg = m.w30; out.date = m.w2c;
      return mail(84, m.w28 != 0 ? 2 : (m.a >> 32) != 0 ? 1 : 0);
    case msg::kRenewalsDue: return mail(43, m.w2a == 0 ? 0 : m.w28 == 0 ? 1 : 2);
    case msg::kTalksClosedDeadline: return mail(97);
    case msg::kOwnerReward: out.money = amount_of(m); return mail(94);
    case msg::kObjectiveTalk: return mail(96);
    default: return std::nullopt;
  }
}

TextLine mail_line(const MlTables& t, const Mail& m, const TextTables::Line& l) {
  TextLine out{l.text, {}};
  for (const int kind : l.values) if (kind != TextTables::kNoValue) out.values.push_back(value(t, m, kind));
  return out;
}
TextLine mail_title(const MlTables& t, const Mail& m) { return mail_line(t, m, t.texts.mails.at(size_t(m.mail)).title); }
TextLine mail_body(const MlTables& t, const Mail& m) { return mail_line(t, m, t.texts.mails.at(size_t(m.mail)).body.at(size_t(m.variant))); }

std::vector<TextLine> talks_text(const MlTables& t, const Mail& m) {
  std::vector<TextLine> out;
  for (const uint8_t row : m.talks) if (row < t.texts.talks.size()) out.push_back(mail_line(t, m, t.texts.talks[row]));
  return out;
}

std::vector<TextLine> training_report_text(const std::vector<TrainingNews>& report) {
  constexpr uint32_t kUp = 14812117, kUpBy = 14812118, kDown = 14812112, kDownBy = 14812119, kSkillSoon = 14812113;
  std::vector<TextLine> out;
  const auto changed = [&](uint8_t kind, uint32_t heading, uint32_t text, int sign) {
    bool first = true;
    for (const TrainingNews& n : report) {
      if (n.kind != kind) continue;
      if (std::exchange(first, false)) out.push_back({heading, {}});
      out.push_back({text, {{Kind::Player, n.player}, {Kind::Number, uint64_t(n.old + sign * n.by)}, {Kind::Number, uint64_t(n.by)}}});
    }
  };
  changed(TrainingNews::RatingUp, kUp, kUpBy, 1);
  changed(TrainingNews::RatingDown, kDown, kDownBy, -1);
  for (const TrainingNews& n : report)
    if (n.kind == TrainingNews::SkillSoon) out.push_back({kSkillSoon, {{Kind::Player, n.player}, {Kind::Text, player_field_text(n.what)}}});
  return out;
}

int scene_text_draw(int scene) { return scene == 180 || scene == 181 ? 3 : scene == 184 ? 8 : 0; }

std::vector<SceneLine> scene_lines(const World& w, const MlTables& t, int scene, const SceneRecord& r, int draw) {
  std::vector<SceneLine> out;
  const auto competitions = scene_competitions(w, t, scene, r);
  for (const Row& row : kRows) {
    if (row.scene != scene || !holds(row.when, r, draw)) continue;
    SceneLine l{row.line, row.style, {row.text, {}}};
    for (const Arg& a : row.args) if (a.of != Arg::None) l.text.values.push_back(value(t.texts, r, competitions, a));
    out.push_back(std::move(l));
  }
  return out;
}

uint32_t training_kind_text(int kind) {
  static constexpr uint32_t kTexts[] = {1704358,  23068693, 23068694, 23068699, 2424834, 2424926,  2424927, 2424937, 2424938, 23068681, 2424928, 2424929,
                                        2424930, 2424939,  2424933,  23068731, 2424940, 2424932, 2424934,  3342405, 2424935, 2424936,  3342467};
  return kind >= 0 && kind < int(std::size(kTexts)) ? kTexts[kind] : 0;
}

uint32_t training_area_text(int area) {
  static constexpr uint32_t kTexts[] = {1901072, 1901073, 1572866, 2359298, 1704111, 1835111, 1835251};
  return area >= 0 && area < int(std::size(kTexts)) ? kTexts[area] : 0;
}

uint32_t player_field_text(int field) {
  static constexpr uint32_t kTexts[] = {
      0x22000A, 0x650020, 0x650031, 0x65003E, 0x65003F, 0x65001C, 0x650012, 0x650014, 0x650040, 0x650041, 0x650006, 0x650042,
      0x650043, 0x650000, 0x240071, 0x240072, 0x240073, 0x2300B3, 0x240074, 0x240097, 0x240075, 0x240093, 0x240092, 0x240026,
      0x240078, 0x240098, 0x24006C, 0x24002C, 0x1C0095, 0x1C0096, 0x1C0097, 0x1C0098, 0x240046, 0x24005E, 0x240096, 0x240095,
      0x24006B, 0x24006A, 0x240028, 0x240006, 0x240048, 0x24007B, 0x23001E, 0x33003D, 0x240044, 0x230005, 0x230002, 0x230163,
      0x33003D, 0x33003D, 0x6600D6, 0x33003D, 0x33003D, 0x33003D, 0x33003D, 0x33003D, 0x33003D, 0x33003D, 0x230115, 0x33003D,
      0x160000B, 0x160000D, 0x160004C, 0x1600012, 0x160004D, 0x160000F, 0x1600013, 0x160004E, 0x160002C, 0x160004F, 0x1600050, 0x160005E,
      0x160005F, 0x1600061, 0x160003D, 0x1600042, 0x1600052, 0x1600062, 0x1600053, 0x1600054, 0x1600055, 0x1600056, 0x1600057, 0x1600063,
      0x1600064, 0x1600058, 0x25001B, 0x160004B, 0x1600065, 0x250023, 0x160003F, 0x1600066, 0x1600059, 0x1600030, 0x1600060, 0x160006D,
      0x160006F, 0x1600070, 0x160006A, 0x1600069, 0x160006B, 0x160006C, 0x160006E, 0x1600071, 0x1600067, 0x1600068, 0x1600072, 0x1600073,
  };
  return field >= 0 && field < int(std::size(kTexts)) ? kTexts[field] : 0x33003D;
}

namespace {
constexpr uint32_t kMatchday = 0x3A20012, kLastMatchday = 0x190024, kGroupStage = 0x3A20011, kGroupStageLong = 0x3A2005F, kPlayoffs = 0x3A20010, kQualifying = 0x3A2005E,
                   kFirstLeg = 0x3A20015, kSecondLeg = 0x3A20016, kTwoTexts = 0x4E0116, kFirstKnockout = 0x3A20017, kRoundOf32 = 0x3A20018, kRoundOf16 = 0x3A20019,
                   kRoundOf16Later = 0x3A2001A, kQuarter = 0x3A2001B, kSemi = 0x3A2001C, kFinal = 0x3A2001D, kThirdPlace = 0x190021, kRound1 = 0x190000, kRound2 = 0x190001,
                   kRound3 = 0x19026B, kRoundN = 0x19008F;

TextLine numbered(uint32_t text, int n) { return {text, {{TextValue::Kind::Number, uint64_t(n)}}}; }

// Rounds of a knockout by their codes. `teams` play in the competition; `follows`: another stage of it came before.
TextLine knockout_round(int round, int competition, uint32_t teams, bool follows, bool one_match) {
  switch (round) {
    case 0x2E:
      switch (competition) {
        case 2: return {kFirstKnockout, {}};
        case 3: return {kRoundOf32, {}};
        case 5: case 6: case 8: case 48: case 91: return {kRoundOf16, {}};
        case 65: return numbered(kRoundN, 3);
        case 70: case 71: return {kSemi, {}};
        case 72: return {teams > 4 ? kQuarter : teams > 2 ? kSemi : kFinal, {}};
        default: break;
      }
      if (teams == 32) return {follows ? kRoundOf32 : kRound1, {}};
      if (teams > 8) return {follows ? kFirstKnockout : kRound1, {}};
      return {teams > 4 ? kQuarter : kSemi, {}};
    case 0x2F: return competition == 65 ? numbered(kRoundN, 4) : TextLine{follows ? kRoundOf16Later : kRound2, {}};
    case 0x30: return {kRound3, {}};
    case 0x31: return numbered(kRoundN, 4);
    case 0x32: return numbered(kRoundN, 5);
    case 0x33: return {kQuarter, {}};
    case 0x34: return {kSemi, {}};
    case 0x35: return {one_match ? 0 : kFinal, {}};
    case 0x36: return {kThirdPlace, {}};
    default: return {};
  }
}
}  // namespace

namespace {
// leg: 0 the first, 1 the second, any other value a round without legs. planned: with the teams the competition is made for instead of those it has.
TextLine round_line(const World& w, int reg, int of_round, int leg, bool planned) {
  const auto own = w.reg_words.find(reg);
  if (own == w.reg_words.end()) return {};
  const int main_id = own->second.w76 != -1 ? own->second.w76 : reg;
  const auto found = w.reg_words.find(main_id);
  const World::RegWords& main = found == w.reg_words.end() ? own->second : found->second;
  if (main.type == 4 || main.kind == 103) return {};
  const auto joined = [](TextLine first, uint32_t second, int n) {
    if (first.text == 0) return first;
    const uint64_t number = first.values.empty() ? 0 : first.values[0].value;
    return TextLine{kTwoTexts, {{TextValue::Kind::Text, number << 32 | first.text}, {TextValue::Kind::Text, uint64_t(n) << 32 | second}}};
  };
  if (main.type == 3) {
    const bool follows = std::any_of(w.reg_words.begin(), w.reg_words.end(), [&](const auto& r) { return r.second.next == main_id; });
    const int period = own->second.period();
    const TextLine round = knockout_round(of_round, main.kind, main.live_teams() && !planned ? main.live_teams() : main.places(), follows, period == 3 || period == 31);
    return leg == 0 || leg == 1 ? joined(round, leg == 0 ? kFirstLeg : kSecondLeg, 0) : round;
  }
  if (main.type == 2) {
    static constexpr std::array<int, 12> kPlayoffRegulations{2, 8, 76, 11, 12, 100, 101, 69, 70, 71, 72, 73};
    if (std::find(kPlayoffRegulations.begin(), kPlayoffRegulations.end(), main_id) == kPlayoffRegulations.end())
      return joined({main.kind == 5 || main.kind == 48 ? kGroupStageLong : kGroupStage, {}}, kMatchday, of_round + 1);
    if (main.kind == 5 || main.kind == 48 || main_id == 11 || main_id == 100) return {kQualifying, {}};
    return {main_id == 12 || main_id == 101 ? kGroupStageLong : kPlayoffs, {}};
  }
  return of_round + 1 == int(own->second.w300 >> 19 & 0x3F) ? TextLine{kLastMatchday, {}} : numbered(kMatchday, of_round + 1);
}
}  // namespace

TextLine round_text(const World& w, const Match& m, bool leg) {
  const bool two_legs = leg && std::any_of(w.matches.begin(), w.matches.end(), [&](const Match& other) { return legs_of_one_tie(m, other); });
  return round_line(w, m.reg, int(m.round), two_legs ? (m.rules.leg == 0 ? 0 : 1) : -1, false);
}

TextLine expected_round_text(const World& w, int reg, int round, int leg) { return round_line(w, reg, round, leg, true); }

}  // namespace pes::ml
