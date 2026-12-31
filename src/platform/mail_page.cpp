#include "mail_page.h"

#include <memory>
#include <vector>

#include "ml/mailbox.h"

namespace pes::platform {
namespace {

constexpr uint32_t kReturn = 0x6C0029;   // text of the game

class MailPage : public Page {
 public:
  MailPage(Pages& pages, CareerSession& session, const CareerScreens& contents, uint32_t now)
      : pages_(pages), s_(session), contents_(contents), box_(ml::mailbox_order(session.career.world)), view_(pages.lib(), contents.mails(box_), now) { read(); }

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step && view_.move(*in.step, now)) { read(); return; }
    if (in.back) pages_.close(now);
  }
  ui::DrawList draw(uint32_t now, bool) const override { return view_.draw(now); }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kReturnButton, pages_.text(kReturn)}}; }

 private:
  // The original marks a mail as read when it gets the focus (0x140B43AD0); the first one as the page opens (seen in the running original, 30 December 2026).
  void read() {
    if (box_.empty()) return;
    const size_t at = box_[view_.focus()];
    view_.body(contents_.mail(at));
    ml::MailboxItem& mail = s_.career.world.mailbox[at];
    if (!mail.unread) return;
    mail.unread = false;
    s_.unsaved = true;
  }

  Pages& pages_;
  CareerSession& s_;
  const CareerScreens& contents_;
  std::vector<size_t> box_;   // positions in the career's mailbox, in the order shown
  screens::MailView view_;
};

}  // namespace

void open_mailbox(Pages& pages, CareerSession& session, const CareerScreens& contents, uint32_t now) { pages.open(std::make_shared<MailPage>(pages, session, contents, now)); }

}  // namespace pes::platform
