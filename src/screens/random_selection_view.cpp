#include "screens/random_selection_view.h"

#include <algorithm>
#include <iterator>
#include <utility>

#include "screens/emblems.h"
#include "screens/player_parts.h"

namespace pes::screens {
namespace {

constexpr float kSideWidth = 702, kLineEmblem = 101, kHeadEmblem = 96;
constexpr const char* kPlaces[] = {"main/main/teamSelect_home", "main/main/teamSelect_away"};
constexpr uint32_t kOneAfterAnother = 18, kArrives = 7, kLeaves = 57;   // pictures: between two players; until one stands there; until one is gone (the layout's labels)
constexpr uint32_t kFirstArrives = 30;                                  // of the first, after the page

ui::Library& with(ui::Library& lib, std::initializer_list<const char*> packages) {
  for (const char* p : packages) lib.open(std::string("common/menu/") + p + ".bin");
  return lib;
}

std::string line(const std::string& place, size_t i) { return place + "/window/p_list/c_list_" + std::to_string(i); }

// The colour of the word for his position: goal, defence, midfield, attack.
const char* group_of(int position) { return position == 0 ? "GK" : position <= 3 ? "DF" : position <= 8 ? "MF" : "FW"; }

// at: where his parts stand; picture: that of his portrait.
void player(ui::Scene& s, const std::string& at, const std::string& picture, const SquadPlayer& p, const std::string& label = "position_") {
  s.part(picture).file = player_picture(s.library(), p.id);
  s.part(at + "/playerName").text = p.name;
  s.part(at + "/playerOverall").text = std::to_string(p.rating);
  s.part(at + "/position").label = label + group_of(p.position);
  s.part(at + "/position/playerPosition").text = p.position_name;
}

void head(ui::Scene& s, const std::string& at, const SquadHead& h) {
  s.part(at + "/pageHeader/emblem").file = team_emblem(s.library(), h.team, kHeadEmblem);
  s.part(at + "/pageHeader/teamName").text = h.name;
  s.part(at + "/titleHeadline/titleHeadlineText").text = h.line;
}

void chess(ui::Scene& s, const std::string& plate, size_t i, size_t columns) {
  s.part(plate + "/plate_slice_/plate_slice_4").label = (i / columns + i % columns) % 2 ? "color_1" : "color_0";
}

}  // namespace

// ---- the categories

CategoryPairView::CategoryPairView(ui::Library& lib, std::array<std::string, 2> titles)
    : lib_(with(lib, {"general/teamSelectRandomMatch", "parts/teamSelectSet", "parts/teamSelectCategory", "parts/cmnTeamSelect"})), titles_(std::move(titles)) {
  lib_.open(lib_.language() + "/menu/system/cmnIcon.bin");
}

ui::Scene& CategoryPairView::place(Side side, Shows what, const char* movie) {
  Half& h = sides_[side];
  if (!h.scene || h.shows != what) {
    h.scene.emplace(lib_, "teamSelectRandomMatch");
    h.shows = what;
    h.scene->part(kPlaces[side]).movie = movie;
    const std::string top = std::string(kPlaces[side]) + "/window/headline/headline";
    ui::headline(*h.scene, top, titles_[side], kSideWidth);
    h.scene->part(top + "/title").align = 1;
  }
  return *h.scene;
}

void CategoryPairView::plate(Side side, const Plate& p, uint32_t now) {
  ui::Scene& s = place(side, Shows::plate, "teamSelectSet");
  const std::string at = kPlaces[side], ok = at + "/window/p_btn/c_btn";
  s.part(at + "/window/headline/setList").text = "";
  for (size_t i = 0; i < kLines; ++i) {
    const Line& l = p.lines[i];
    const std::string c = line(at, i);
    const bool here = p.focus == i, cup = l.kind == Line::Kind::competition;
    s.part(c).label = cup ? "emblemCompe" : "emblemTeam";
    s.part(c).alpha = p.settled ? std::optional(ui::kUnavailable) : std::nullopt;
    chess(s, c + "/plate", i, 1);
    ui::look(s, c + "/plate", here, now);
    ui::Part& emblem = s.part(c + (cup ? "/emblemCompe" : "/emblem"));
    emblem.file = cup ? competition_emblem(lib_, l.number, kLineEmblem, Ground::light)
                      : l.kind == Line::Kind::country ? flag_picture(l.number, kLineEmblem) : team_emblem(lib_, l.kind == Line::Kind::any ? 0 : l.number, kLineEmblem, Ground::light);
    ui::Part& name = s.part(c + "/teamNameText");
    name.text = l.name;
    name.text_colour = ui::look_colour(here);
  }
  const bool here = p.focus == kOk;
  s.part(ok + "/c_btn_text_ok").text_colour = ui::look_colour(here);
  ui::look(s, ok + "/plate", here, now);
}

void CategoryPairView::kinds(Side side, std::string above, const std::array<std::string, kKinds>& words, size_t focus, uint32_t now) {
  static constexpr const char* kSigns[] = {"icon_team", "icon_league", "icon_country"};
  ui::Scene& s = place(side, Shows::kinds, "teamSelectCategory");
  const std::string at = kPlaces[side];
  s.part(at + "/window/headline/categoryList").text = std::move(above);
  for (size_t i = 0; i < kKinds; ++i) {
    const std::string c = line(at, i);
    chess(s, c + "/plate", i, 1);
    s.part(c + "/icon").label = kSigns[i];
    s.part(c + "/text").text = words[i];
    s.part(c + "/text").text_colour = ui::look_colour(i == focus);
    ui::look(s, c, i == focus, now);
    ui::look(s, c + "/plate", i == focus, now);
  }
}

void CategoryPairView::wheel(Side side, std::string above, std::vector<TeamWheel::Card> cards, size_t focus, uint32_t now) {
  ui::Scene& s = place(side, Shows::wheel, "cmnTeamSelect");
  sides_[side].wheel.fill(s, kPlaces[side], titles_[side], std::move(above), std::move(cards), focus, now);
}

ui::DrawList CategoryPairView::draw(uint32_t now, bool covered) const {
  ui::DrawList out;
  for (const Half& h : sides_) {
    if (!h.scene) continue;
    ui::DrawList half = covered ? ui::draw_covered(*h.scene, now) : h.scene->draw(now);
    std::move(half.begin(), half.end(), std::back_inserter(out));
  }
  return out;
}

// ---- the squads

namespace {
std::string page_of(size_t side) { return "main/window/page_" + std::to_string(side); }
constexpr int kThere = 9;                    // the last picture of "event_start"
std::string cell(size_t side, size_t place) { return page_of(side) + "/pagePlayer/duplicate_" + std::to_string(place); }
}  // namespace

DrawnSquadsView::DrawnSquadsView(ui::Library& lib, const std::array<SquadHead, 2>& heads, const Squads& squads) : scene_(with(lib, {"general/playerLotteryResult"}), "playerLotteryResult") {
  for (size_t side = 0; side < 2; ++side) {
    head(scene_, page_of(side), heads[side]);
    for (size_t i = 0; i < squads[side].size(); ++i) {
      const std::string c = cell(side, i);
      scene_.part(c).frame = kThere;
      player(scene_, c, c + "/image/playerImage", squads[side][i]);
    }
  }
}

void DrawnSquadsView::reveal(uint32_t now) {
  uint32_t last = now;
  for (size_t side = 0; side < 2; ++side)
    for (size_t i = 0; i < TradeChoiceView::kPlaces; ++i) {
      ui::Part& c = scene_.part(cell(side, i));
      c.frame.reset();
      c.label = "event_wait", c.since = now;
      last = std::max(last, now + kFirstArrives + uint32_t(TradeChoiceView::kPlaces - 1 - i) * kOneAfterAnother + kArrives);
    }
  begins_ = now;
  until_ = last;
}

void DrawnSquadsView::all_there(uint32_t now) {
  for (size_t side = 0; side < 2; ++side)
    for (size_t i = 0; i < TradeChoiceView::kPlaces; ++i) scene_.part(cell(side, i)).frame = kThere;
  begins_.reset();
  until_ = now;
}

void DrawnSquadsView::trade(const std::array<size_t, 2>& places, const std::array<SquadPlayer, 2>& come, uint32_t now) {
  for (size_t side = 0; side < 2; ++side) {
    ui::Part& c = scene_.part(cell(side, places[side]));
    c.frame.reset();
    c.label = "trade_out", c.since = now;
  }
  coming_ = Coming{now + kLeaves, places, come};
  until_ = now + 2 * kLeaves;
}

void DrawnSquadsView::go(uint32_t now) {
  if (begins_ && now >= *begins_ + kFirstArrives) {
    const size_t there = std::min<size_t>((now - *begins_ - kFirstArrives) / kOneAfterAnother + 1, TradeChoiceView::kPlaces);
    for (; shown_ < there; ++shown_)
      for (size_t side = 0; side < 2; ++side) {
        ui::Part& c = scene_.part(cell(side, TradeChoiceView::kPlaces - 1 - shown_));
        c.label = "event_start", c.since = now;
      }
  }
  if (!coming_ || now < coming_->at) return;
  for (size_t side = 0; side < 2; ++side) {
    const std::string c = cell(side, coming_->places[side]);
    player(scene_, c, c + "/image/playerImage", coming_->who[side]);
    scene_.part(c).label = "trade_in", scene_.part(c).since = now;
  }
  coming_.reset();
}

// ---- the choice

namespace {
constexpr const char* kChoosing[] = {"main/playerTrade/playerTrade_home", "main/playerTrade/playerTrade_away"};
const std::string kInfo = "/windowGroup/window/p_teamInfo", kButton = std::string(kChoosing[0]) + "/windowGroup/window/p_btn/c_btn";
std::string choice(size_t side, size_t place) { return kChoosing[side] + kInfo + "/pagePlayer/choice_" + std::to_string(place); }

void squad(ui::Scene& s, size_t side, const SquadHead& h, const std::vector<SquadPlayer>& men) {   // only the one at the left is chosen from
  const std::string at = kChoosing[side];
  s.part(at).movie = "playerTradeSelect";
  head(s, at + kInfo, h);
  for (size_t i = 0; i < TradeChoiceView::kPlaces; ++i) {
    const std::string c = choice(side, i);
    s.part(c).visible = i < men.size();
    if (i >= men.size()) continue;
    chess(s, c + "/plate", i, 4);
    s.part(c + "/checkbox").visible = side == 0;
    player(s, c + "/player", c + "/player/playerImage/playerImage", men[i]);
    s.part(c + "/player/playerSilhouette").visible = false;
  }
  if (side == 1) s.part(at + "/windowGroup/window/p_btn").visible = false;
}
}  // namespace

TradeChoiceView::TradeChoiceView(ui::Library& lib, const std::array<SquadHead, 2>& heads, const DrawnSquadsView::Squads& squads, std::optional<size_t> barred, uint32_t now)
    : scene_(with(lib, {"general/playerTrade"}), "playerTrade"), barred_(barred), focus_(barred == 0u ? 1 : 0) {
  for (size_t side = 0; side < 2; ++side) squad(scene_, side, heads[side], squads[side]);
  if (barred_) scene_.part(choice(0, *barred_)).alpha = ui::kUnavailable;
  show(now);
}

std::vector<std::string> TradeChoiceView::choices() const {
  std::vector<std::string> out;
  for (size_t i = 0; i < kPlaces; ++i) out.push_back(choice(0, i) + "/plate");
  out.push_back(kButton + "/plate");
  return out;
}

bool TradeChoiceView::move(ui::Step step, uint32_t now) {
  const auto boxes = scene_.boxes(0);
  const std::vector<std::string> all = choices();
  std::vector<ui::Box> there;
  std::vector<size_t> which;
  size_t from = 0;
  for (size_t i = 0; i < all.size(); ++i) {
    if (barred_ == i || (i == kOk && !ticked_)) continue;
    if (i == focus_) from = there.size();
    there.push_back(boxes.at(all[i]));
    which.push_back(i);
  }
  const std::optional<size_t> to = ui::next_choice(there, from, step, true);
  if (!to) return false;
  focus_ = which[*to];
  show(now);
  return true;
}

void TradeChoiceView::tick(std::optional<size_t> place, uint32_t now) {
  ticked_ = place;
  show(now);
}

void TradeChoiceView::show(uint32_t now) {
  for (size_t i = 0; i < kPlaces; ++i) {
    const std::string c = choice(0, i);
    const bool here = i == focus_;
    ui::look(scene_, c + "/plate", here, now);
    scene_.part(c + "/checkbox").picture = ticked_ == i ? "cmnCheckbox-1" : "cmnCheckbox-0";
    for (const char* text : {"/player/playerName", "/player/playerOverall"}) scene_.part(c + text).text_colour = ui::look_colour(here);
  }
  const bool here = focus_ == kOk;
  scene_.part(kButton).alpha = ticked_ ? std::nullopt : std::optional(ui::kUnavailable);
  ui::look(scene_, kButton + "/plate", here, now);
  scene_.part(kButton + "/c_btn_text_ok").text_colour = ui::look_colour(here);
}

// ---- his details

ui::Scene trade_details(ui::Library& lib, const TradeDetails& d, uint32_t since) {
  ui::Scene s(with(lib, {"general/playerTrade", "parts/playerGraph", "parts/playerFavorFootSmall", "parts/playerStrength", "parts/playerPositionArea", "parts/cmnParamNum"}), "playerTrade");
  squad(s, 1, d.beside, d.others);
  s.part(kChoosing[0]).movie = "playerTradeDetail";
  const std::string w = std::string(kChoosing[0]) + "/window", list = w + "/p_playerList", basic = w + "/playerBasicInfo", pages = w + "/pageGroup_player";
  s.part(w + "/tactics").text = d.side;
  s.part(w + "/tacticsButtonL").text = ui::kShoulderLetters[0];
  s.part(w + "/tacticsButtonR").text = ui::kShoulderLetters[1];
  s.part(w + "/titleHeadlineText").text = d.title;
  ui::page_buttons(s, w + "/lrSwitch", d.page + 1, TradeDetails::kPages, true);
  s.part(list + "/scroll").visible = false;              // as the captures show it
  for (size_t i = 0; i < TradeDetails::kRows; ++i) {
    const std::string c = list + "/c_playerList_" + std::to_string(i);
    const size_t n = d.first + i;
    s.part(c).visible = n < d.list.size();
    if (n >= d.list.size()) continue;
    chess(s, c + "/plate", n, 1);
    player(s, c + "/player", c + "/player/playerImage/playerImage", d.list[n], "positionColor_");
    ui::look(s, c + "/plate", n == d.focus, since);
    for (const char* text : {"/player/playerName", "/player/playerOverall"}) s.part(c + text).text_colour = ui::look_colour(n == d.focus);
  }
  const SquadPlayer& p = d.list.at(d.focus);
  s.part(basic + "/playerName").text = p.name;
  s.part(basic + "/playerImage").file = player_picture(s.library(), p.id);
  position_icon(s, basic + "/iconPosition", p.position);
  s.part(basic + "/overall").text = std::to_string(p.rating);
  for (const char* letters : {"SHT", "PAS", "PHY", "DEF", "SPD", "DRI"}) s.part(basic + "/playerGraph/main/text_" + letters).alpha = 0.6f;
  player_graph(s, basic + "/playerGraph/main", d.man.judged.graph, std::nullopt);
  static constexpr const char* kLabels[] = {"playerDetail", "playerAbility1", "playerAbility2", "playingStyle"};
  s.part(pages).label = kLabels[d.page];
  if (d.page == 0) {
    const std::string at = pages + "/p_playerDetail";
    const PlanDetails::Facts& f = d.man.facts;
    static constexpr const char* kItems[] = {"/age_item", "/height_item", "/weight_item", "/favorFoot_item"};
    for (size_t i = 0; i < d.items.size(); ++i) s.part(at + kItems[i]).text = d.items[i];
    s.part(at + "/age_value").text = f.age, s.part(at + "/height_value").text = f.height, s.part(at + "/weight_value").text = f.weight;
    s.part(at + "/playeStyle").text = f.style;
    player_foot(s, at + "/favorFoot/main", f.foot);
    player_pitch(s, at + "/playerPositionArea/main", f.pitch);
    s.part(at + "/playerStrength_listHeader").text = d.inspire;
    for (size_t i = 0; i < d.inspires.size(); ++i) inspire(s, at + "/playerStrength_item_" + std::to_string(i), at + "/playerStrength_" + std::to_string(i), {d.inspires[i], f.inspires[i]});
  } else if (d.page < 3) {
    const std::string page = std::to_string(d.page), at = pages + "/p_playerAbility" + page + "/d_playerAbility" + page + "_";
    for (size_t i = 0; i < 17; ++i) {
      const std::string row = at + std::to_string(i);
      s.part(row).visible = i < d.names.size();
      if (i >= d.names.size()) continue;
      s.part(row + "/choiceContents/itemName").text = d.names[i];
      ability_number(s, row + "/choiceContents/abilityNumber_0", d.man.abilities.at(i).value, d.man.abilities[i].good);
    }
  } else {
    const std::string at = pages + "/p_playingStyle", rows = at + "/d_playingStyle_0";
    for (size_t i = 0; i < d.lists.size(); ++i) s.part(at + "/subHead_text_" + std::to_string(i)).text = d.lists[i];
    const auto fill = [&](const char* name, size_t count, const std::vector<std::string>& words) {
      for (size_t i = 0; i < count; ++i) s.part(rows + name + std::to_string(i)).text = i < words.size() ? words[i] : "-";
    };
    fill("/skill_", 10, d.man.skills);
    fill("/playStyleCom_", 5, d.man.styles);
  }
  return s;
}

// ---- the windows

TradeNoticeView::TradeNoticeView(ui::Library& lib, const TradeNotice& n, uint32_t now)
    : scene_(with(lib, {"general/explanationDialog", "general/playerTradeDialog"}), n.icon ? "explanationDialog" : "playerTradeDialog") {
  static constexpr const char* kIcons[] = {"icon_playerTrade_get", "icon_playerTrade_release", "icon_playerTrade_lock"};
  const std::string main = n.icon ? "main/window/popupMain" : "main/window/pageGroup_trade", button = main + (n.icon ? "/p_btn/c_btn" : "/p_btn/c_button"), word = button + (n.icon ? "/btn_text" : "/text");
  scene_.part(word).text = n.button;
  scene_.part(word).text_colour = ui::kFocusedText;
  ui::look(scene_, button + "/plate", true, now);
  if (n.icon) {
    scene_.part(main + "/headline/caption").text = n.title;
    scene_.part(main + "/headline/caption").text_colour = ui::kDialogTitle;
    scene_.part(main + "/icon").label = kIcons[size_t(*n.icon)];
    scene_.part(main + "/description").text = n.text;
    return;
  }
  scene_.part(main + "/promotionText").text = n.text;
  if (!n.result) return;
  const TradeNotice::Result& r = *n.result;
  ui::Part& trade = scene_.part(main + "/trade");
  trade.label = !r.done ? "player_confirm" : r.kept[0] && r.kept[1] ? "player_locked_all_0" : r.kept[0] ? "player_locked_l_0" : r.kept[1] ? "player_locked_r_0" : "player_tradable";
  trade.since = now;
  static constexpr const char* kSides[] = {"Home", "Away"};
  for (size_t side = 0; side < 2; ++side)
    for (const bool second : {false, true}) {
      const std::string name = kSides[side] + std::string(second ? "_1" : "_0"), c = main + "/trade/dGroup_player" + name + "/d_player" + name;
      player(scene_, c, c + "/playerImage/playerImage", second && r.kept[side] ? r.instead[side] : r.players[side]);
    }
}

ui::DrawList TradeNoticeView::draw(uint32_t now, bool covered) const {
  ui::DrawList out = covered ? ui::DrawList{} : ui::DrawList{ui::veil()};
  ui::DrawList window = scene_.draw(now);
  std::move(window.begin(), window.end(), std::back_inserter(out));
  return out;
}

}  // namespace pes::screens
