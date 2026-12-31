// "Game Plan" by the buttons of its pages, each visit written down as the typed commands for the same change (UI-5, acceptance 3).
//   menu_game_plan_test <saves folder with a career in slot 1> <commands file> <unused>      needs PES_DATA; 77 without it
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <string>

#include "button_player.h"
#include "ml/career_view.h"
#include "ml/game_plan.h"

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
    press({Key::back, Key::left});
  }
  void same_as(std::initializer_list<std::string> commands) {   // what somebody would type for the same
    for (const std::string& c : commands) typed << "plan " << c << '\n';
    check();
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
    open(), tile(3), press({Key::take, Key::down, Key::take});
    leave();
    same_as({"store 2"});
    open(), tile(1), press({Key::take, Key::up, Key::take});
    leave();
    same_as({"captain #" + std::to_string(club().roster[club().captain])});
    open(), tile(3, 1), press({Key::take, Key::down, Key::take});
    leave();
    same_as({"load 2"});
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
  p.typed << "chance 7\nload 1\n";
  p.go_through();
  p.tactics(), p.advanced(), p.fluid(), p.end_of_drag(), p.men(), p.support(), p.simple(), p.stored();
  std::printf("%d pictures\n", p.drawn);
  return 0;
} catch (const std::exception& e) {
  std::printf("menu_game_plan: %s\n", e.what());
  return 1;
}
