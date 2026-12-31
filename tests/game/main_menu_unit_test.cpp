// The main menu's rows and moving in and out of its pages (no game data).
#include <cstdio>
#include <set>

#include "menu/main_menu.h"

using namespace pes::menu;
static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)

int main() {
  using Kind = MainChoice::Kind;
  std::set<int> ids, parents{kFirstPage};
  for (const MainChoice& c : main_choices()) { ids.insert(c.id); if (c.kind == Kind::submenu) parents.insert(c.id); }
  CHECK(main_choices().size() == 48 && ids.size() == 48 && *ids.begin() == 0 && *ids.rbegin() == 47);
  for (const MainChoice& c : main_choices()) {
    CHECK(parents.count(c.parent));
    CHECK((c.kind == Kind::mode || c.kind == Kind::mode_from) == (c.mode != 0));
    CHECK((c.parent == kFirstPage) == (c.description != 0));
  }
  bool automatic_save = false;
  MainMenu m([&](const MainChoice& c) {
    return c.kind == Kind::submenu || c.kind == Kind::quit || (c.mode == kModeMasterLeague && (c.from != MainChoice::From::automatic_save || automatic_save));
  });
  CHECK(m.page().size() == 7 && !m.in_submenu() && !m.submenu() && !m.back());
  m.set_focus(5);
  CHECK(m.focus() == 5 && !m.confirm() && m.in_submenu());
  CHECK(m.submenu() && m.submenu()->id == 39 && m.page().size() == 3);
  CHECK(m.focus() == 1);                         // no automatic save: "New" is the first that can be taken
  m.set_focus(0);
  CHECK(m.focus() == 1);
  const MainChoice* c = m.confirm();
  CHECK(c && c->mode == kModeMasterLeague && c->from == MainChoice::From::beginning && m.in_submenu());
  CHECK(m.back() && m.focus() == 5 && !m.in_submenu());
  automatic_save = true;
  CHECK(!m.confirm() && m.focus() == 0);
  c = m.confirm();
  CHECK(c && c->from == MainChoice::From::automatic_save);
  m.back();
  m.set_focus(0);                                // Kick Off, then League inside it: two levels
  CHECK(!m.confirm());
  CHECK(m.page().size() == 10);
  for (size_t i = 0; i < m.page().size(); ++i) if (m.page()[i]->id == 5) m.set_focus(i);
  CHECK(!m.confirm() && m.submenu()->id == 5 && m.page().size() == 3);
  CHECK(m.focus() == 3 && !m.confirm());         // nothing in there can be taken
  CHECK(m.back() && m.submenu()->id == 0 && m.back() && !m.back());
  std::printf("main menu: %s\n", failures ? "FAILED" : "ok");
  return failures != 0;
}
