#include "screens/dialog_view.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "ui/shared_parts.h"

namespace pes::screens {
namespace {

const std::string kPage = "main/window/pageGroup", kLines = kPage + "/switch_text/text_str", kAnswers = kPage + "/switch_dialog";
constexpr size_t kMostLines = 8, kMostAnswers = 13;
constexpr float kCannotBeTaken = 0.4f;   // strength of such an answer, as in the menus
// The script's numbers.
constexpr float kMargin = 54, kLinePitch = 45, kTextToAnswers = 18, kWideAnswer = 87, kTitle = 87, kAnswerPitch = 51, kAnswerGap = 9;
// The plate first gets the height of a dialog with nothing but a text, 285, while it is still a bare rectangle; every later height is set as a
// share of what it then measures with its border of 3 on each side. Both plates captured (337.89 and 428.97) agree to 0.01.
constexpr float kPlateShare = 285.0f / (285 + 2 * 3);

}  // namespace

DialogView::DialogView(ui::Library& lib, Question question, uint32_t now)
    : lib_(lib), q_(std::move(question)), side_by_side_(q_.title.empty() && !q_.answers.empty() && q_.answers.size() <= 2), scene_(lib, "cmnDialog") {
  const auto put = [&](const std::string& p, const std::string& t) { scene_.part(p).text = t; };
  const auto play = [&](const std::string& p, const std::string& label) { scene_.part(p).label = label; };
  const auto boxes = scene_.boxes(0);
  const auto top = [&](const std::string& p) { return boxes.at(p).y0 - boxes.at(kPage).y0; };
  const auto put_at = [&](const std::string& p, float y) { scene_.part(p).move.second = y - top(p); };

  ui::TextStyle style;
  style.wrap = true;
  const ui::Box& line = boxes.at(kLines + "/c_text_0/text");
  lines_ = q_.text.empty() ? std::vector<std::string>{} : ui::wrapped_lines(q_.text, line.x1 - line.x0, style, [&](int n) { return lib.font(n); });
  const size_t count = std::min(lines_.size(), kMostLines);
  play(kPage + "/switch_text", "text_on");
  play(kLines, lines_.size() > kMostLines ? "text_8_more" : "text_" + std::to_string(std::max<size_t>(count, 1)));
  show_lines();
  scene_.part("fullHDChecker").visible = false;

  // The script (setHeight). A short text stands in the middle of the room for the fewest lines that this kind has.
  const bool below = !side_by_side_ && !q_.answers.empty();
  const size_t fewest = below ? 2 : side_by_side_ ? 1 : 3;
  const size_t room = count ? std::max(count, fewest) : 0;
  float y = below ? kTitle : kMargin;
  put_at(kPage + "/switch_text", y + float(room - count) / 2 * kLinePitch);
  if (room || !below) y += kLinePitch * float(room + 1);
  if (room) y -= 3;
  if (side_by_side_) y += kTextToAnswers;
  if (!q_.answers.empty()) put_at(kAnswers, y);
  if (side_by_side_) y += kWideAnswer;
  if (below) y += kAnswerPitch * float(q_.answers.size()) - kAnswerGap;
  y += kMargin;
  scene_.part(kPage + "/plate/plate").height = y * kPlateShare;
  scene_.part(kPage).move.second = std::round(-y / 2 - 30);

  scene_.part(kPage + "/headline").visible = below;
  if (below) {
    put(kPage + "/headline/btnV_headline", q_.title);
    scene_.part(kPage + "/headline/btnV_headline").text_colour = ui::kDialogTitle;
  }
  const std::string wide = kAnswers + "/p_btnH", narrow = kAnswers + "/p_btnV", how_many = "btnH_" + std::to_string(q_.answers.size());
  play(kAnswers, q_.answers.empty() ? "dialog_text" : below ? "dialog_btnV" : "dialog_btnH");
  scene_.part(wide).visible = side_by_side_;
  scene_.part(narrow).visible = below;
  if (side_by_side_) for (const std::string& p : {wide, wide + "/c_btnH_0", wide + "/c_btnH_1"}) play(p, how_many);
  if (below) play(narrow, "btnV_" + std::to_string(q_.answers.size()));
  for (size_t i = 0; i < (below ? kMostAnswers : 2); ++i) {
    scene_.part(answer(i)).visible = i < q_.answers.size();
    if (i >= q_.answers.size()) continue;
    put(answer(i) + (below ? "/btnV_str" : "/btnH_str"), q_.answers[i].text);
    scene_.part(answer(i)).alpha = q_.answers[i].available ? 1 : kCannotBeTaken;
  }
  show_focus(now);
}

std::string DialogView::answer(size_t i) const { return kAnswers + (side_by_side_ ? "/p_btnH/c_btnH_" : "/p_btnV/c_btnV_") + std::to_string(i); }

void DialogView::show_lines() {
  for (size_t i = 0; i < kMostLines; ++i) {
    const std::string line = kLines + "/c_text_" + std::to_string(i);
    scene_.part(line).visible = first_ + i < lines_.size();
    scene_.part(line + "/text").text = first_ + i < lines_.size() ? lines_[first_ + i] : "";
  }
  ui::scroll_bar(scene_, kLines + "/scroll", lines_.size(), kMostLines, first_);
}

void DialogView::show_focus(uint32_t now) {
  for (size_t i = 0; i < q_.answers.size(); ++i) {
    const bool here = i == q_.focus;
    const std::string plate = answer(i) + "/plate", label = here ? "cursorOver" : "cursorOut";
    if (scene_.part(plate).label == label) continue;
    scene_.part(plate).label = label;
    scene_.part(plate).since = now;
    auto& colour = scene_.part(answer(i) + (side_by_side_ ? "/btnH_str" : "/btnV_str")).text_colour;
    if (here) colour = ui::kFocusedText; else colour.reset();
  }
}

bool DialogView::move(ui::Step step, uint32_t now) {
  if (lines_.size() > kMostLines && side_by_side_ && (step.direction == ui::Direction::up || step.direction == ui::Direction::down)) {
    const size_t to = step.direction == ui::Direction::down ? std::min(first_ + 1, lines_.size() - kMostLines) : first_ - (first_ > 0);
    if (to == first_) return false;
    first_ = to;
    show_lines();
    return true;
  }
  const auto parts = scene_.boxes(now);
  std::vector<ui::Box> boxes;
  std::vector<size_t> which;
  size_t from = 0;
  for (size_t i = 0; i < q_.answers.size(); ++i) {
    if (!q_.answers[i].available && i != q_.focus) continue;
    if (i == q_.focus) from = boxes.size();
    boxes.push_back(parts.at(answer(i)));
    which.push_back(i);
  }
  const auto to = boxes.empty() ? std::nullopt : ui::next_choice(boxes, from, step, true);
  if (!to) return false;
  q_.focus = which[*to];
  show_focus(now);
  return true;
}

ui::DrawList DialogView::draw(uint32_t now, ui::SceneReport* report, bool covered) const {
  if (covered) return ui::draw_covered(scene_, now, report);
  ui::DrawList out{ui::veil()}, own = scene_.draw(now, report);
  out.insert(out.end(), std::make_move_iterator(own.begin()), std::make_move_iterator(own.end()));
  return out;
}

}  // namespace pes::screens
