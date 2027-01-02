// Who plays on which side, by which controller (flow CmnSideSelect / CmnCoopSettings). Evidence: FINDINGS 2027-01-02 (matches outside the career).
#pragma once
#include <cstdint>

#include "menu/side_choice.h"
#include "menu_pages.h"
#include "option_pages.h"
#include "screens/side_choice_view.h"

namespace pes::platform {

class SideChoicePage : public Page {
 public:
  void act(const MenuInput& in, uint32_t now) override;
  void again(uint32_t now) override;
  ui::DrawList draw(uint32_t now, bool covered) const override { return view_.draw(now, nullptr, covered); }
  Behind behind() const override { return Behind::moving; }
  std::optional<int> comes_with() const override { return kSidesCome; }   // 0x140ABEAD0
  std::vector<ui::ButtonHint> hints() const override;

 protected:
  SideChoicePage(Pages& pages, menu::SideChoice& sides, const UserSettings& user, uint32_t now);   // all of them outlive the page
  virtual void next(uint32_t now) = 0;
  virtual void back(uint32_t now) = 0;
  virtual void returned(uint32_t) {}   // from a page over it other than that of a preset

 private:
  bool press(size_t pad, int sideways, bool y, int trigger);
  screens::SideChoiceView::Names names() const;

  Pages& pages_;
  menu::SideChoice& sides_;
  const UserSettings& user_;
  screens::SideChoiceView view_;
  bool edits_ = false;   // the page of a preset lies over this one
};

}  // namespace pes::platform
