// The sports director's comments beside open talks and on the page of an offer's conditions (UI-9). The original runs a list of rules over the talks about a
// player (0x140F227E0 with the 49 rules at 0x1434C5D10, for an offer being written 0x140F22A00 with the 11 at 0x1434C5EA0); each rule that applies says one
// thing, and 0x140F8FBC0 chooses among them. Here the rules give numbers of the installed game's texts; who shows them writes the texts and lets
// `choose_comments` choose, which needs them written.
// fidelity: static, probable (decompile, the rounds each rule compares from the assembly). Nothing here changes the career.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "competition/league_order.h"
#include "ml/career_texts.h"
#include "ml/ml_day.h"
#include "ml/offer_sheet.h"

namespace pes::ml {

struct Comment {
  int kind = 0;                 // 0 the player (only where nothing else is said), 1 the other club, 2 a renewal, 3 and 4 the terms of a purchase or sale and of a renewal, 5 and 6 an offer being written
  std::vector<TextLine> text;   // with a space between two
  uint32_t order = ~0u;         // among those of a kind, the lowest first
  bool alone = false;           // silences every comment that is not
};

enum class CommentPage : uint8_t { my_team, other_teams, youth };

// `rng`: a copy of the career's generator. A club's chance for a player with a pending event takes a draw in the original (S1b-M8).
std::vector<Comment> talks_comments(const World& w, const MlTables& t, CommentPage page, uint32_t player, pes::competition::Xorshift128 rng, std::vector<std::string>& issues);
// `own`: beside the contract with the player, else beside that with the other club. Each has its comment.
std::vector<Comment> offer_comments(const World& w, const MlTables& t, const OfferSheet& sheet, bool own, pes::competition::Xorshift128 rng, std::vector<std::string>& issues);

struct WrittenComment { int kind = 0; uint32_t order = ~0u; bool alone = false; std::string text; };
// How many a page shows (0x1427F9830).
constexpr size_t comment_limit(CommentPage page) { return page == CommentPage::my_team ? 3 : 2; }
constexpr size_t kOfferComments = 1;
std::vector<std::string> choose_comments(std::vector<WrittenComment> all, size_t limit);

}  // namespace pes::ml
