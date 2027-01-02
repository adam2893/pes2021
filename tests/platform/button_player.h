// A person at the buttons of the program with menus, who writes down the commands somebody would type instead. For the tests that compare the two.
#pragma once
#include <cinttypes>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <initializer_list>
#include <stdexcept>
#include <string>

#include "menu_app.h"
#include "ml/explained.h"
#include "ml/ml_day.h"
#include "ml/scenes.h"
#include "ml/world_save.h"

using pes::platform::MenuApp;
using pes::platform::MenuInput;
using pes::ui::Direction;

inline constexpr size_t kCareer = 2;   // pages: the main menu and the career's over it
enum class Key { down, up, right, left, take, back, messages, sort, list, page, help, menu };

struct ButtonPlayer {
  MenuApp app;
  std::ofstream typed;
  uint32_t now = 90;
  int drawn = 0;

  // The program goes on after a fault and says so in its title; what it names as not there yet and the word about the stand-in are no faults.
  void no_fault() const {
    const std::string title = app.title();
    for (const char* known : {"not available in this program yet", "decided by a stand-in"}) if (title.find(known) != std::string::npos) return;
    if (title != "PES 2021") throw std::runtime_error(title);
  }
  void press(std::initializer_list<Key> keys) {
    for (const Key k : keys) {
      MenuInput in;
      if (k == Key::take) in.confirm = true;
      else if (k == Key::back) in.back = true;
      else if (k == Key::messages) in.y = true;
      else if (k == Key::sort) in.x = true;
      else if (k == Key::list) in.trigger = 1;
      else if (k == Key::page) in.turn = 1;
      else if (k == Key::help) in.help = true;
      else if (k == Key::menu) in.menu = true;
      else in.step = pes::ui::Step{k == Key::down ? Direction::down : k == Key::up ? Direction::up : k == Key::right ? Direction::right : Direction::left, true};
      if (in.step) in.down[size_t(in.step->direction)] = true;
      const uint32_t told = explained();
      if (!app.act(in, now)) throw std::runtime_error("the program has ended");
      no_fault();
      now += 90;
      if (explained() != told) press({Key::take}), ++letters;   // the staff's letter of a first visit lies over the page
      if (app.draw(now).empty()) throw std::runtime_error("an empty picture");
      ++drawn;
    }
  }
  void press(Key key, size_t times) { while (times--) press({key}); }
  static constexpr size_t kLoading = 120;   // pictures until the window of "Load" and the list have gone and the career's menu is there
  void wait(size_t pictures) {   // for what goes on by itself
    const uint32_t told = explained();
    while (pictures--) if (!app.act({}, now++)) throw std::runtime_error("the program has ended");
    no_fault();
    if (explained() != told) press({Key::take}), ++letters;
  }
  void type(const std::string& text) {   // into a page that takes letters
    MenuInput in;
    in.typed = text;
    if (!app.act(in, now)) throw std::runtime_error("the program has ended");
    now += 90;
  }
  const pes::ml::Career& career() const { return app.career()->career; }
  // "Skip Match" explains itself in a question with an answer of its own.
  uint32_t explained() const { return app.career() ? career().world.explained & ~(1u << uint32_t(pes::ml::Explained::skip_match)) : 0; }
  void check() {
    char b[32];
    pes::ml::World w = career().world;
    w.explained = 0, w.simple_plan = false, w.auto_save = false;   // the staff explains pages, and commands have none; typed careers never save themselves
    std::snprintf(b, sizeof b, "check %016" PRIx64, session_fingerprint(w, career().rng, career().alt));
    typed << b << '\n';
  }
  // Whatever lies over the career's page: scenes, which get their first answer, replies, results, tables. An answer is a command to be typed.
  void go_through() {
    for (int n = 0; app.depth() > kCareer; ++n) {
      if (n > 200) throw std::runtime_error("a page cannot be left");
      const auto& waiting = career().world.scene_wait.open;
      const int scene = waiting.empty() ? -1 : waiting.front();
      press({Key::take});
      if (scene < 0 || (!waiting.empty() && waiting.front() == scene)) continue;   // a page over the scenes, or none waits
      if (!scene_asks(app.career()->tables.scenes, scene)) continue;
      typed << (pes::ml::scene_asks_again(scene) ? "answer 1\nanswer 1\n" : "answer 1\n");
      ++answers;
    }
    check();
  }
  int answers = 0, letters = 0;
};
