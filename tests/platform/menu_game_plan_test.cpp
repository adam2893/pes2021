// "Game Plan" by the buttons of its pages, each visit written down as the typed commands for the same change (UI-5, acceptance 3).
//   menu_game_plan_test <saves folder with a career in slot 1> <commands file> <unused>      needs PES_DATA; 77 without it
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <string>

#include "button_player.h"
#include "menu/plan_help.h"
#include "ml/career_view.h"
#include "ml/game_plan.h"
#include "profile.h"
#include "file_storage.h"

namespace {

using namespace pes::ml;
using pes::team::TacticBlock;

[[noreturn]] void wrong(const std::string& what) { throw std::runtime_error(what); }
const Team& club_of(const World& w) { return *w.team_of(view::manager_view(w).club); }

struct Visitor : ButtonPlayer {
  static constexpr size_t kPage = kCareer + 1;             // the page with the tiles
  const Team& club() const { return club_of(career().world); }
  std::string starter(size_t slot) const { return "#" + std::to_string(club().roster[club().slots[slot]]); }
  void at(size_t depth, const std::string& page) { if (app.depth() != depth) wrong("not opened or not left: " + page + ", " + std::to_string(app.depth()) + " pages"); }
  void act(const MenuInput& in, uint32_t pictures = 1) {
    app.act(in, now);
    no_fault();
    now += pictures;
    if (app.draw(now).empty()) wrong("an empty picture");
  }

  void open() { press({Key::right, Key::take, Key::take}); at(kPage, "Game Plan"); }
  void tile(int steps, size_t down = 0) {                  // from "Team Sheet", which has the focus at first; then a row of its list
    press(steps < 0 ? Key::left : Key::right, size_t(std::abs(steps)));
    press({Key::take});
    at(kPage + 1, "a tile of the game plan");
    press(Key::down, down);
  }
  void leave() {                                           // back to the career, where the plan is written
    for (int n = 0; app.depth() > kCareer; ++n) { if (n > 9) wrong("a page cannot be left"); press({Key::back}); }
    press({Key::left});
  }
  void same_as(std::initializer_list<std::string> commands) {   // what somebody would type for the same
    for (const std::string& c : commands) typed << "plan " << c << '\n';
    check();
  }

  // What the game plan shows a user once: nothing of it changes the career.
  std::string saves;
  unsigned seen() const { pes::platform::FileStorage files(saves); return pes::platform::read_profile(files).plan_seen; }
  void seen_is(unsigned bits) { if (seen() != bits) wrong("the user has seen " + std::to_string(seen()) + ", not " + std::to_string(bits)); }
  void first_visits() {
    press({Key::right, Key::take, Key::take});
    at(kPage + 1, "the question about the simple settings");
    press({Key::take});                                    // "Don't use"
    at(kPage + 1, "where to find them later");
    press({Key::take});
    at(kPage, "Game Plan");
    seen_is(1);
    press({Key::take});
    at(kPage + 1, "the explanation of the team sheet");
    press({Key::back});                                    // not before its end
    at(kPage + 1, "the explanation of the team sheet");
    press({Key::take, Key::take, Key::back});
    at(kPage, "Team Sheet");
    press({Key::left, Key::take, Key::down, Key::down, Key::down, Key::take});
    at(kPage + 2, "the explanation of the advanced instructions");
    press(Key::take, 3);
    at(kPage + 2, "Advanced Instructions");
    seen_is(7);
    press({Key::take});                                    // its list, to the instruction with the mark "New"
    press(Key::up, 10), press({Key::down, Key::back});
    seen_is(15);
    leave();
    same_as({});
    { pes::platform::FileStorage files(saves); pes::platform::write_profile(files, {{}, 14}); }
    press({Key::right, Key::take, Key::take, Key::right, Key::take});
    at(kPage, "the simple settings");
    press({Key::right, Key::take});
    at(kPage, "Game Plan");
    leave();
    same_as({});
    seen_is(15);
  }
  // Every line of the help, every text and every step of the explanations.
  void help() {
    namespace h = pes::menu::plan_help;
    open(), press({Key::help});
    const auto lines = h::lines_of(h::all, false, false);
    for (size_t i = 0; i < lines.size(); ++i) {
      const h::Line& line = h::kLines[lines[i]];
      const size_t list = app.depth();
      press({Key::take});
      if (line.list()) {
        const auto below = h::lines_of(lines[i], false, false);
        for (size_t k = 0; k < below.size(); ++k) {
          press({Key::take});
          press({Key::back, Key::down});
        }
        press({Key::back});
      } else if (line.text) press({Key::back});
      else explanation(lines[i]);
      if (app.depth() < list) press({Key::help}), press(Key::down, i);   // an explanation ends at the page it was asked at
      at(list, "the help");
      press({Key::down});
    }
    leave();
    same_as({});
  }
  void explanation(size_t line) {
    const auto steps = pes::menu::plan_help::steps_of(line);
    const size_t depth = app.depth();
    for (size_t s = steps.first; s <= steps.last; ++s) {
      at(depth, "step " + std::to_string(s) + " of an explanation");
      if (s == 4 || s == 14) press({Key::right});          // they wait for the change itself
      else if (s == 7) press({Key::down});
      else if (s == 17) { MenuInput turn; turn.flick = 1; act(turn, 90); }
      else press({Key::take});
    }
    if (app.depth() >= depth) wrong("an explanation does not end");
  }

  void tactics() {
    open(), tile(-1), press({Key::take}), press(Key::down, 2), press({Key::take});                       // the second of the list
    leave();
    same_as({"list 2"});
    open(), tile(-1, 1), press({Key::take, Key::right}), press(Key::down, 4), press({Key::left});        // "Attacking Style", "Support range"
    leave();
    same_as({std::string("switch 1 ") + (club().tactics.blocks[0].flag(0) ? "on" : "off"), "slider 1 " + std::to_string(club().tactics.blocks[0].slider(0))});
    open(), tile(-1, 2), press({Key::take}), press(Key::down, 4), press({Key::right, Key::right});       // "Compactness"
    leave();
    same_as({"slider 4 " + std::to_string(club().tactics.blocks[0].slider(3))});
  }
  void advanced() {
    open(), tile(-1, 3), press({Key::take, Key::take, Key::down, Key::take});
    if (app.depth() > kPage + 2) press({Key::take}), act({}, 30), act({}, 30);                           // it names a man of his own
    at(kPage + 2, "Advanced Instructions");
    leave();
    const TacticBlock& b = club().tactics.blocks[0];        // written now
    if (b.option(0) == 0) wrong("no instruction was taken");
    std::string c = "instruct 1 " + std::to_string(b.option(0));
    if (plan::instruction_names(b.option(0)) == plan::Names::own_player) c += " #" + std::to_string(club().roster[b.option_player(0)]);
    same_as({c});
  }
  void fluid() {
    open(), tile(-1, 4), press({Key::right}), press(Key::up, 4);
    press({Key::take, Key::down, Key::take}), press(Key::down, 6), press({Key::take});                   // "When in possession": three rows, then the list
    leave();
    same_as({"fluid on", "formation=2 list 4"});
    open();
    MenuInput turn;
    turn.flick = -1;
    act(turn);                                             // round to the third, on which he drags the left centre back
    press({Key::take, Key::up});
    drag(0.4f, 0, 6);
  }
  // Holds the button until the man under the hand is dragged, leans the stick for so many pictures, lets go.
  void drag(float right, float down, int pictures) {
    const auto before = club();
    MenuInput in;
    in.confirm = in.held = true;
    act(in, 16);
    in.confirm = false;
    act(in);
    in.stick = {right, down};
    for (int i = 0; i < pictures; ++i) act(in);
    act({});
    dragged = before;
  }
  Team dragged;
  void end_of_drag() {
    leave();
    size_t moved = 0;
    std::string c;
    static constexpr const char* kPositions[] = {"GK", "CB", "LB", "RB", "DMF", "CMF", "LMF", "RMF", "AMF", "LWF", "RWF", "SS", "CF"};
    for (size_t f = 0; f < 3; ++f)
      for (size_t s = 0; s < 11; ++s) {
        const TacticBlock &a = dragged.tactics.blocks[0], &b = club().tactics.blocks[0];
        if (a.place(f, s) == b.place(f, s)) continue;
        ++moved;
        c = "formation=" + std::to_string(f + 1) + " place " + std::to_string(s + 1) + " " + kPositions[b.position(f, s)] + " " + std::to_string(b.place(f, s)[0]) + " " + std::to_string(b.place(f, s)[1]);
      }
    if (moved != 1) wrong("dragging moved " + std::to_string(moved) + " men");
    same_as({c});
  }
  void men() {
    const auto before = club().slots;
    open(), press({Key::take, Key::up, Key::take, Key::right, Key::take});                               // two of the eleven
    leave();
    std::string c = "swap";
    for (size_t s = 0; s < 40; ++s) if (club().slots[s] != before[s]) c += " " + std::to_string(s + 1);
    if (c == "swap") wrong("nobody was exchanged");
    same_as({c});
    open(), tile(1), press({Key::take, Key::right, Key::take});                                          // the captain
    leave();
    same_as({"captain #" + std::to_string(club().roster[club().captain])});
    open(), tile(1, 6), press({Key::take, Key::left, Key::take});                                        // "PK Taker"
    leave();
    same_as({"taker 6 #" + std::to_string(club().roster[club().tactics.takers[5]])});
  }
  void support() {
    open(), tile(2, 2), press({Key::right, Key::down, Key::right, Key::down, Key::right});
    leave();
    same_as({"support 4 1", "support 5 1", "support 1 " + std::to_string(club().tactics.support.substitutions)});
    open(), tile(2, 1), press({Key::right});                                                             // "Auto-Select Lineup": by ability
    leave();
    same_as({"choose ability", "auto ability"});
    open(), press({Key::left, Key::up}), tile(0), press({Key::down, Key::down, Key::take, Key::right});  // the second of the preset tactics
    leave();
    same_as({std::string("tactics=2 switch 5 ") + (club().tactics.blocks[1].flag(4) ? "on" : "off")});
  }
  void copy() {                                            // the third of the preset tactics to the first
    open(), tile(-1, 5), press({Key::take, Key::down, Key::take});
    at(kPage + 3, "the question before a copy");
    press({Key::take});                                    // "Cancel"
    at(kPage + 2, "Copy Preset Tactics");
    press({Key::take, Key::right, Key::take, Key::take});
    at(kPage + 2, "Copy Preset Tactics");
    leave();
    same_as({"copy 3"});
  }
  void simple() {
    open(), tile(2), press({Key::take, Key::take}), press(Key::down, 4), press({Key::take});
    leave();
    same_as({"style 3", "choose ability"});
    open(), press({Key::right, Key::take});                // the page begins with the simple settings now, and the third tile leads back
    at(kPage, "Game Plan");
    leave();
    same_as({});
  }
  void stored() {
    open(), tile(3), press({Key::take, Key::down, Key::take, Key::take});                                // the last one: "Save complete."
    leave();
    same_as({"store 2"});
    open(), tile(1), press({Key::take, Key::up, Key::take});
    leave();
    same_as({"captain #" + std::to_string(club().roster[club().captain])});
    open(), tile(3), press({Key::take, Key::down, Key::take, Key::take});                                // "Overwrite data": no
    leave();
    same_as({});
    open(), tile(3, 1), press({Key::take, Key::down, Key::take, Key::take});                             // "Load complete."
    leave();
    same_as({"load 2"});
    open(), tile(1), press({Key::take, Key::down, Key::take});
    leave();
    same_as({"captain #" + std::to_string(club().roster[club().captain])});
    open(), tile(3), press({Key::take, Key::down, Key::take, Key::right, Key::take, Key::take});         // "Overwrite data": yes
    leave();
    same_as({"store 2"});
    open(), tile(3, 2), press({Key::take, Key::right, Key::take});
    leave();
    same_as({"default"});
  }
};

}  // namespace

int main(int argc, char** argv) try {
  const char* data = std::getenv("PES_DATA");
  if (!data) return 77;
  if (argc != 4) return 2;
  Visitor p{{MenuApp({data, argv[1], "use", {}, 7}), std::ofstream(argv[2])}};
  p.press({Key::down, Key::right, Key::take, Key::down, Key::down, Key::take, Key::take});
  p.wait(p.kLoading);
  p.typed << "chance 7\nload 1\n";
  p.go_through();
  p.saves = argv[1];
  p.first_visits(), p.help(), p.tactics(), p.advanced(), p.fluid(), p.end_of_drag(), p.men(), p.support(), p.copy(), p.simple(), p.stored();
  std::printf("%d pictures\n", p.drawn);
  return 0;
} catch (const std::exception& e) {
  std::printf("menu_game_plan: %s\n", e.what());
  return 1;
}
