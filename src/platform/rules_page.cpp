#include "rules_page.h"

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "ml/rules_view.h"
#include "screens/rules_view.h"

namespace pes::platform {
namespace {

namespace view = ml::view;
using screens::RulesView;
constexpr uint32_t kReturn = 0x6C0029;   // a text of the game

std::string words(const CareerNames& names, const view::RuleValue& v) {
  if (const int* n = std::get_if<int>(&v)) return std::to_string(*n);
  if (const auto* c = std::get_if<view::RuleCompetition>(&v)) return names.competition(c->regulation);
  return names.team(std::get<view::RuleClub>(v).team);
}

std::vector<RulesView::Topic> topics(const CareerSession& s, const view::ListedCompetition& c) {
  std::vector<RulesView::Topic> out;
  for (const view::RuleTopic& topic : view::competition_rules(s.career.world, s.tables, c)) {
    RulesView::Topic& t = out.emplace_back();
    t.title = s.names.text(topic.title);
    t.cards = topic.yellow != 0;
    if (t.cards) t.yellow = s.names.text(topic.yellow), t.red = s.names.text(topic.red);
    for (const view::RuleText& line : topic.texts) {
      std::vector<std::string> values;
      for (const view::RuleValue& v : line.values) values.push_back(words(s.names, v));
      if (!t.text.empty()) t.text.append(size_t(line.lines_before), '\n');
      t.text += line.text ? s.names.text(line.text, values) : values.empty() ? std::string() : values.front();
    }
  }
  return out;
}

class RulesPage : public HeadedPage {
 public:
  RulesPage(Pages& pages, ui::PageHead head, std::vector<RulesView::Topic> topics, uint32_t now) : HeadedPage(std::move(head)), pages_(pages), view_(pages.lib(), std::move(topics), now) {}

  void act(const MenuInput& in, uint32_t now) override {
    if (in.back) pages_.close(now);
    else if (in.step) view_.move(*in.step, now);
  }
  ui::DrawList draw(uint32_t now, bool) const override { return under_head(view_.draw(now), now); }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kReturnButton, pages_.text(kReturn)}}; }

 private:
  Pages& pages_;
  RulesView view_;
};

}  // namespace

void open_rules(Pages& pages, const CareerSession& session, const view::ListedCompetition& competition, ui::PageHead head, uint32_t now) {
  pages.open(std::make_shared<RulesPage>(pages, std::move(head), topics(session, competition), now));
}

}  // namespace pes::platform
