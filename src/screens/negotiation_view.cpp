#include "screens/negotiation_view.h"

#include <algorithm>
#include <optional>
#include <tuple>
#include <utility>

#include "ui/shared_parts.h"

namespace pes::screens {
namespace {

const std::string kList = "main/window/windowLeft/p_player", kRight = "main/window/windowRight";

ui::Library& opened(ui::Library& lib) {
  lib.open("common/menu/general/negotiation.bin");
  lib.open(lib.language() + "/menu/system/cmnIcon.bin");
  for (const char* p : {"playerGraph", "playerPositionArea", "playerFavorFoot", "playerStrength", "cmnParamArrow"}) lib.open("common/menu/parts/" + std::string(p) + ".bin");
  return lib;
}

std::string choice(size_t i) { return kList + "/c_player_" + std::to_string(i); }

}  // namespace

NegotiationView::NegotiationView(ui::Library& lib, uint32_t now) : lib_(lib), scene_(opened(lib), "negotiation") {
  scene_.part("main/window/loaderSwf_cmnHeaderTeamColor").visible = false;   // the head of the page: a scene of its own (team_header)
  scene_.part("main/window/windowLeft/headline_left/headline_left").text = text(3932234);
  scene_.part(kList + "/playerListheader/playerName_item").text = text(6881289);
  scene_.part(kList + "/playerListheader/overall_item").text = text(33095878);
  show(now);
}

ui::DrawList NegotiationView::draw(uint32_t now, ui::SceneReport* report, bool covered) const {
  return covered ? ui::draw_covered(scene_, now, report) : scene_.draw(now, report);
}

void NegotiationView::rows(std::vector<NegotiationRow> rows, size_t focus, uint32_t now) {
  rows_ = std::move(rows);
  at_ = {.focus = rows_.empty() ? 0 : std::min(focus, rows_.size() - 1)};
  at_.show(kRows);
  show(now);
}

bool NegotiationView::move(ui::Step step, uint32_t now) {
  const size_t left = at_.focus;
  if (!at_.move(step, rows_.size(), kRows)) return false;
  rows_[left].fresh = false;
  show(now);
  return true;
}

void NegotiationView::show(uint32_t now) {
  static constexpr std::array<const char*, 4> kMarks{"icon_none", "icon_in", "icon_out", "icon_inOut"};
  scene_.part(kList).label = "setNumChoicesAuto_" + std::to_string(std::clamp<size_t>(rows_.size(), 1, kRows));
  ui::choice_plates(scene_, kList, int(kRows), 1, "c_player_", at_.first);
  for (size_t i = 0; i < kRows; ++i) {
    const std::string c = choice(i);
    const size_t row = at_.first + i;
    const bool there = row < rows_.size(), here = there && row == at_.focus;
    scene_.part(c).visible = there;
    const std::string label = here ? "cursorOver" : "cursorOut";
    if (auto& plate = scene_.part(c + "/plate"); plate.label != label) plate.label = label, plate.since = now;
    if (!there) continue;
    const NegotiationRow& r = rows_[row];
    position_icon(scene_, c + "/iconPosition", r.position);
    for (const auto& [part, words] : {std::pair{"/playerName", &r.name}, {"/overall", &r.rating}}) {
      ui::Part& t = scene_.part(c + part);
      t.text = *words;
      t.text_colour = here ? std::optional(ui::kFocusedText) : std::nullopt;
    }
    scene_.part(c + "/iconTransfer").label = kMarks[size_t(r.mark)];
    scene_.part(c + "/cmnIconNew").visible = r.fresh;
  }
  scene_.part(kList + "/playerCount/playerCount").text = std::to_string(rows_.empty() ? 0 : at_.focus + 1) + "/" + std::to_string(rows_.size());
  ui::scroll_bar(scene_, kList + "/scroll", rows_.size(), kRows, at_.first);
}

void NegotiationView::page(const NegotiationPage& content, std::string title, size_t number, size_t pages) {
  scene_.part(kRight + "/headline_right/headline_right").text = std::move(title);
  ui::page_buttons(scene_, kRight + "/headline_right/lRSwitch", number, pages);
  std::visit([&](const auto& c) { fill(c); }, content);
}

void NegotiationView::fill(const NegotiationOffer& o) {
  using Kind = NegotiationOffer::Kind;
  static constexpr std::array<const char*, 3> kPages{"0", "1", "2"};
  // The lines of the details and of the present contract, from the top; what a kind of offer does not have stays empty (0x140B55680, 0x140B55AE0, 0x140B55EF0).
  static const std::array<std::vector<const char*>, 3> kDetails{{
      {"offerCancellationMoney", "offerContractYears", "offerAppearanceBonus", "offerGoalBonus", "offerWinBonus", "offerResaleBonus", "offerTradePlayer"},
      {"cancellationMoney", "offerContractYears", "offerAppearanceBonus", "offerGoalBonus", "offerWinBonus"},
      {"offerResaleBonus", "offerRepurchaseBonus", "offerTradePlayer"}}};
  static const std::array<std::vector<const char*>, 3> kHeld{{
      {"currentCancellationMoney", "remainingContractYears"},
      {"currentCancellationMoney", "remainingContractYears", "currentAppearanceBonus", "currentGoalBonus", "currentWinBonus"},
      {"currentCancellationMoney", "remainingContractYears", "currentRecontractBonus"}}};
  const size_t kind = size_t(o.kind);
  const std::string which = kPages[kind], at = kRight + "/pageGroup_negotiation_" + which + "/p_negotiation_" + which + "/";
  scene_.part(kRight).label = "info_negotiation_" + which;
  const auto write = [&](const std::string& part, std::string words) { scene_.part(at + part).text = std::move(words); };
  const auto lines = [&](const std::vector<const char*>& parts, const std::vector<NegotiationOffer::Line>& given) {
    for (size_t i = 0; i < parts.size(); ++i) {
      write(std::string(parts[i]) + "_item", i < given.size() ? given[i].name : "");
      write(std::string(parts[i]) + "_value", i < given.size() ? given[i].value : "");
    }
  };
  const auto sum = [&](const std::string& part, std::string name, const NegotiationOffer::Sum& s) {
    write(part + "_item", std::move(name));
    write(part + "_value", s.text);
    write(part + "_difference", s.difference);
  };
  if (o.kind == Kind::contract) {
    write("negotiatingPlayer_item", text(1901348));
    write("negotiatingPlayer_type", o.with);
    scene_.part(at + "negotiatingPertner_playerImage").file = o.picture;
  } else {
    write("negotiatingPertner_item", text(1901348));
    write("negotiatingPertner_teamName", o.with);
    scene_.part(at + "negotiatingPertner_emblem").file = o.picture;
    scene_.part(at + "negotiatingPertner_emblem").visible = !o.picture.empty();
    sum("transferFee", text(1900798), o.fee);
    write("marketValuation_item", text(1900784));
    write("marketValuation_value", o.value);
    write("comment_item", text(1901260));
    write("comment_value", o.comment);
  }
  if (o.kind != Kind::selling) {
    sum("salary", o.salary_name, o.salary);
    write("currentSalary_item", o.held_salary_name);
    write("currentSalary_value", o.held_salary);
  }
  write("negotiatingState_item", text(1900869));
  write("negotiatingState_value", o.status);
  write("listHeader_contractCondition", text(32964795));
  write("listHeader_currentContract", text(1901196));
  lines(kDetails[kind], o.details);
  lines(kHeld[kind], o.held);
}

void NegotiationView::fill(const NegotiationPlayer& p) {
  const std::string at = kRight + "/pageGroup_playerInfo/p_playerInfo";
  scene_.part(kRight).label = "info_playerInfo";
  const auto write = [&](const std::string& part, std::string words) { scene_.part(at + "/" + part).text = std::move(words); };
  write("listHeader_totalScore", text(1638970));
  for (const auto& [part, name, value] : {std::tuple{"totalParticipation", 42008587u, &p.matches}, {"totalAverageRating", 42008591u, &p.grade}, {"totalScore", 655489u, &p.goals},
                                          {"totalAssist", 1835180u, &p.assists}, {"nationality", 2293760u, &p.facts.nationality}, {"playStyle", 23068764u, &p.facts.playing_style},
                                          {"teamRole", 1835188u, &p.role}}) {
    write(std::string(part) + "_item", text(name));
    write(std::string(part) + "_value", *value);
  }
  write("contactTeams_item", text(1900824));
  for (size_t i = 0; i < p.in_contact.size(); ++i) {
    const std::string club = "d_contactTeam_" + std::to_string(i) + "/contactTeams_";
    write(club + "value", p.in_contact[i].name);
    scene_.part(at + "/" + club + "emblem").file = p.in_contact[i].emblem;
  }
  write("listHeader_transferPlan", text(1901252));
  static constexpr std::array<std::pair<const char*, uint32_t>, 4> kPolicy{{{"currentTransferList", 1900793}, {"currentRentalList", 1900790}, {"currentOfferExpensive", 1901257}, {"currentReject", 1901255}}};
  for (size_t i = 0; i < kPolicy.size(); ++i) {
    write(std::string(kPolicy[i].first) + "_item", text(kPolicy[i].second));
    scene_.part(at + "/" + kPolicy[i].first + "_checkbox").picture = p.policy[i] ? "cmnCheckbox-1" : "cmnCheckbox-0";
  }
  player_pictures(scene_, at, p.facts);
  write("ovarall_value", p.facts.rating);
  write("listHeader_playerStrength", text(23068788));
  for (size_t i = 0; i < p.facts.inspires.size(); ++i)
    inspire(scene_, at + "/playerStrength_item_" + std::to_string(i), at + "/loaderSwf_playerStrength_" + std::to_string(i), p.facts.inspires[i]);
}

void NegotiationView::fill(const NegotiationAbilities& a) {
  constexpr size_t kMost = 34;
  const std::string at = kRight + "/pageGroup_ability/p_ability/";
  scene_.part(kRight).label = "info_ability";
  scene_.part(at + "listHeader_ability").text = text(2162696);
  for (size_t i = 0; i < kMost; ++i) {
    const std::string c = at + "d_ability_" + std::to_string(i);
    scene_.part(c).visible = i < a.rows.size();
    if (i >= a.rows.size()) continue;
    const PlayerRows::Row& r = a.rows[i];
    const bool number = r.kind == PlayerRows::Row::Kind::ability;
    scene_.part(c).label = number ? "abilityType_number" : "abilityType_value";
    scene_.part(c + "/plate").visible = i % (kMost / 2) != 0;   // the line above it; the first of a column has the header's
    scene_.part(c + "/ability_item").text = r.name;
    if (number) ability_number(scene_, c + "/ability_number", r.value, r.good);
    else scene_.part(c + "/ability_value").text = r.value;
  }
}

void NegotiationView::fill(const NegotiationSkills& s) {
  const std::string at = kRight + "/pageGroup_skill/p_skill/";
  scene_.part(kRight).label = "info_skill";
  for (const auto& [part, words] : {std::pair{"listHeader_positionAptitude", 3342470u}, {"skill_item", 23068763u}, {"playStyle_item", 23068765u}}) scene_.part(at + part).text = text(words);
  for (size_t i = 0; i < s.positions.positions.size(); ++i) mastery(scene_, at + "d_positionAptitude_" + std::to_string(i), int(i), s.positions.positions[i]);
  for (size_t i = 0; i < s.skills.size(); ++i) scene_.part(at + "d_skill_" + std::to_string(i) + "/skill").text = s.skills[i];
  for (size_t i = 0; i < s.styles.size(); ++i) scene_.part(at + "d_playStyle_" + std::to_string(i) + "/playStyle").text = s.styles[i];
}

void NegotiationView::fill(const NegotiationRole& n) {
  const PlayerRole& r = n.role;
  const std::string at = kRight + "/pageGroup_teamRole/p_teamRole";
  scene_.part(kRight).label = "info_teamRole";
  for (const auto& [part, words] : {std::pair{"/teamRole_item", 1835188u}, {"/personality_item", 1835236u}, {"/influence_item", 1835250u}, {"/influence_caption", 1835237u}, {"/listHeader_development", 1638566u}})
    scene_.part(at + part).text = text(words);
  scene_.part(at + "/teamRole_value").text = r.role;
  for (size_t i = 0; i < r.personality.size(); ++i) personality(scene_, at + "/d_personality_" + std::to_string(i), r.personality[i]);
  impact(scene_, at + "/influence_slider/slider_0", r.impact);
  impact(scene_, at + "/influence_slider/slider_1", std::min(r.impact, r.impact_joined));
  development(scene_, at + "/graph", at + "/graph/graphBase/graphDescription_", n.development);
}

}  // namespace pes::screens
