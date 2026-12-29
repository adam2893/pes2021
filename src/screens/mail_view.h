// The original's mailbox of a career (layout mail): five mails on the left, the one with the focus on the right, either as a text or as the list of a
// month's days. It knows no career; the words come from outside.
// Evidence: FINDINGS 2026-12-29 (the mailbox).
#pragma once
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "ui/focus.h"
#include "ui/scene.h"
#include "ui/shared_parts.h"

namespace pes::screens {

struct MailRow {
  std::string subject, sender, date;
  bool unread = false;                                          // as the box was when the page was opened: its dot stays until then
};

struct MailBody {
  std::string text;                                             // or, for a month:
  std::string month;                                            // the line above the list
  std::vector<std::pair<std::string, std::string>> days;        // day and what happens; one day may have several
};

class MailView {
 public:
  // Times are pictures at 60 a second. Opens the page's package; the shared ones (cmn...) must be open.
  MailView(ui::Library& lib, std::vector<MailRow> rows, uint32_t now);

  bool move(ui::Step step, uint32_t now);                       // whether another mail has the focus: `body` has to be called then
  size_t focus() const { return at_.focus; }
  void body(const MailBody& b);                                 // of the mail with the focus
  ui::DrawList draw(uint32_t now, ui::SceneReport* report = nullptr) const { return scene_.draw(now, report); }

 private:
  void show(uint32_t now);

  std::vector<MailRow> rows_;
  ui::ListFocus at_;
  ui::Scene scene_;
};

}  // namespace pes::screens
