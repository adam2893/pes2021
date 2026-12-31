#include "sort_page.h"

#include <array>
#include <memory>
#include <utility>

#include "screens/sort_dialog_view.h"

namespace pes::platform {
namespace {

using ml::view::SquadOrder;

// Texts of the game.
constexpr uint32_t kReturn = 0x6C0029, kSort = 0x280066, kCategory = 0x33006D, kOrder = 0x33006E, kAscending = 0x33006F, kDescending = 0x330070;
constexpr std::array<std::pair<uint32_t, SquadOrder>, 9> kOrders{{   // as the dialog turns through them
    {0x33003D, SquadOrder::none}, {0x1901FD, SquadOrder::rating}, {0x1D00F0, SquadOrder::value}, {0x1D00C7, SquadOrder::contract}, {0x210000, SquadOrder::name},
    {0x330071, SquadOrder::nationality}, {0x230002, SquadOrder::height}, {0x1901FA, SquadOrder::age}, {0x330036, SquadOrder::position}}};


class SortPage : public Page {
 public:
  SortPage(Pages& pages, Sorting at, std::function<void(Sorting, uint32_t)> taken, uint32_t now) : pages_(pages), taken_(std::move(taken)), view_(pages.lib(), pages.text(kSort), rows(pages, at), now) {}

  void act(const MenuInput& in, uint32_t now) override {
    if (in.step) { view_.move(*in.step, now); return; }
    if (in.back) { pages_.close(now); return; }
    if (!in.confirm || !view_.on_button()) return;
    const Sorting chosen{view_.at(0), view_.at(1) == 1};
    const auto taken = taken_;   // closing ends this page
    pages_.close(now);
    taken(chosen, now);
  }
  ui::DrawList draw(uint32_t now, bool) const override { return view_.draw(now); }
  std::vector<ui::ButtonHint> hints() const override { return {{ui::kReturnButton, pages_.text(kReturn)}}; }
  Behind behind() const override { return Behind::page; }

 private:
  static std::vector<screens::SortDialogView::Row> rows(const Pages& pages, Sorting at) {
    std::vector<std::string> words;
    for (const auto& [text, order] : kOrders) words.push_back(pages.text(text));
    return {{pages.text(kCategory), std::move(words), at.by}, {pages.text(kOrder), {pages.text(kDescending), pages.text(kAscending)}, at.ascending ? size_t(1) : 0}};
  }

  Pages& pages_;
  std::function<void(Sorting, uint32_t)> taken_;
  screens::SortDialogView view_;
};

}  // namespace

void open_sorting(Pages& pages, Sorting at, std::function<void(Sorting, uint32_t)> taken, uint32_t now) {
  pages.open(std::make_shared<SortPage>(pages, at, std::move(taken), now));
}

void sort_players(const CareerSession& session, std::vector<ml::view::PlayerCard>& list, Sorting by) {
  ml::view::sort_squad(list, kOrders[by.by].second, by.ascending, [&](uint32_t p) { return session.names.listed_player(session.career.world, p); });
}

}  // namespace pes::platform
