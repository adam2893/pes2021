// The news report (ml/news.h): which of the stories found it keeps and in which order, and that the original's table of stories is read whole.
// The part with the table skips (77) without PES_DATA.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "ml/news.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

using namespace pes::ml;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

namespace {

NewsItem story(int number, int picture) {
  NewsItem n;
  n.story = number;
  n.picture = picture;
  n.title.text = 1;
  return n;
}

// Ten stories with their number as priority; the category of each by `categories`.
NewsTables tables(const std::vector<int>& categories) {
  NewsTables t;
  for (size_t i = 0; i < categories.size(); ++i) {
    NewsTables::Row r;
    r.category = categories[i];
    r.priority = int(i);
    r.priority_again = int(100 + i);
    t.stories.push_back({r});
  }
  return t;
}

std::vector<int> kept(const NewsTables& t, std::vector<NewsItem> found, std::vector<int> told = {}) {
  pes::competition::Xorshift128 rng{{1, 2, 3, 4}};
  std::vector<int> out;
  for (const NewsItem& n : detail::select_news(t, std::move(found), told, rng)) out.push_back(n.story);
  return out;
}

void selection() {
  using P = NewsPicture;
  const NewsTables t = tables({1, 2, 3, 28, 18, 5, 6, 7, 8, 9, 10, 11});
  // Of a match day's stories and the season's end one stays, an interview only when nothing in front of it has a scene.
  CHECK(kept(t, {story(4, 5), story(1, 2), story(0, 1), story(3, 7), story(2, 3)}) == (std::vector<int>{0, 2}));
  CHECK(kept(t, {story(3, 7)}) == (std::vector<int>{3}));
  // A story told before comes after the new ones.
  CHECK(kept(t, {story(0, 1), story(1, 1)}, {0}) == (std::vector<int>{1}));
  // Two competitions at most, and they come first; then one late scene, one other, the badges, and the rest of the scenes.
  CHECK(kept(t, {story(5, 1), story(6, 1), story(7, P::kTeam), story(8, 40), story(9, 40), story(10, P::kCompetition), story(11, P::kCompetition), story(2, P::kCompetition)}) ==
        (std::vector<int>{2, 10, 8, 5, 7, 6}));
  // A story without a picture or with one of a match that nobody filmed is left out.
  CHECK(kept(t, {story(5, P::kNone), story(6, P::kMatch)}).empty());
  std::vector<NewsItem> many;
  for (int i = 0; i < 12; ++i) many.push_back(story(i, P::kTeam));
  CHECK(kept(t, many) == (std::vector<int>{0, 1, 2, 3, 4, 5, 6, 7}));
}

}  // namespace

int main() {
  selection();
  const char *data = std::getenv("PES_DATA");
  if (!data) { std::printf(fails ? "failed\n" : "SKIP: PES_DATA is not set\n"); return fails ? 1 : 77; }
  const MlTables t = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  CHECK(t.news.complete());
  size_t rows = 0;
  for (const auto& s : t.news.stories) rows += s.size();
  CHECK(rows == 671);
  std::printf(fails ? "%d failed\n" : "ok\n", fails);
  return fails != 0;
}
