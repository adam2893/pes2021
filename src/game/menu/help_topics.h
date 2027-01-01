// What the original explains in the career: its chapter "Master League", and the topics of single pages. Numbers of texts only.
// Evidence: FINDINGS 2026-12-31 (the help window).
#pragma once
#include <cstdint>
#include <span>

namespace pes::menu {

struct HelpTopic {
  uint32_t title, text;   // numbers in the game's text files
};
struct HelpChapter {
  uint32_t title;
  std::span<const HelpTopic> topics;   // in the original's order, at least one
};

inline constexpr HelpTopic kMasterLeagueTopics[] = {   // 0x1427CD0C0
    {18284814, 17957601}, {3342472, 7930167}, {7864749, 7930140}, {7864656, 7929896}, {7864677, 7930085}, {7864696, 7930083}, {7864718, 7930141},
    {7864676, 7930114}, {7864709, 7930131}, {7864660, 7929897}, {7864697, 7930115}, {7864710, 7930132}, {7864662, 7929975}, {7864698, 7930138},
    {7864713, 18219721}, {7864699, 7930117}, {7864661, 17957622}, {7864673, 7930077}, {7864659, 7930067}, {7864663, 17957624}, {7864711, 7930133},
    {7864657, 7930070}, {7864658, 7930071}, {7864715, 7930137}, {7864665, 7930068}, {7864666, 7930069}, {1704339, 7930134}, {17039435, 7930135}};
inline constexpr HelpChapter kMasterLeagueHelp{7864357, kMasterLeagueTopics};

// What a page of the career explains by itself.
namespace page_help {
inline constexpr uint32_t kTitle = 7077936;   // of the window, for each of them
inline constexpr HelpTopic kPlayerRecords{1704242, 7995397}, kAdvancedSearch{3342419, 7995570}, kTraining{7864364, 14745684}, kYouthTeam{1638887, 14745707},
    kPlayerStatus{1704572, 14745687}, kPlayersToWatch{1901168, 14745682}, kFavouritePlayers{4915262, 14745699}, kSkillTraining{1704263, 14745691},
    kTrainingMenu{851973, 14745704}, kManagementCareer{4915275, 14745692}, kClubOffer{1901081, 17957719},
    kNationalOffer{1966363, 17957724};
}  // namespace page_help

}  // namespace pes::menu
