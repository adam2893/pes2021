// The Master League's story scenes: 205 records of the season (first press conference, season objective, derbies, title race, ...), each with a
// condition, up to three answers and an effect on the career. Catalogue: docs/s1d-scenes.tsv; reading: FINDINGS "S1d packages E and F".
//
// The rules live here; showing a scene (its film, its text, the buttons) is the host's work: a shown record says which scene and who is in it.
// As in the game the career waits at each scene until the manager closes it: next_scene, then close_scene with his answer. No answer is
// assumed here; a career that runs without a person brings its own policy (ml/scene_automation.h).
// fidelity: the conditions are compared with the original program (src/tools/oracle/spec_scenes.py), except scene 71 (reading and unit test: no
// capture holds the negotiation objects). Ids without a condition here (scene_ported) stay closed; docs/s1d-scenes.tsv says why.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "competition/league_order.h"
#include "ml/date.h"

namespace pes::ml {

struct World;
struct MlTables;
struct ObjectiveMatch;

inline constexpr size_t kSceneCount = 205;
inline constexpr int kNoSeries = 39;  // a series index past the last one: "the line ends here"

// ScenarioRecord (0x88 bytes in the runtime block, one per scene id; the series and the next series come from the table). Fields no scene writes
// are not held: +0x10 0, +0x30 0 (an amount in scenes 67 and 83, not ported), +0x38 1, +0x3C -1, +0x78 three bytes 0xFF.
struct SceneRecord {
  enum State : uint32_t { Open = 0, Shown = 1, Repeated = 2, SiblingShown = 3, Locked = 4 };  // nothing read writes 2; the readers take it as shown
  static constexpr uint32_t kNoAnswer = 3;
  uint32_t state = Open;                 // +0xC
  uint32_t answer = kNoAnswer;           // +0x14: 0..2
  uint32_t second_answer = kNoAnswer;    // +0x18: to the second question of the first press conference (scene_asks_again); only the news report reads it
  uint64_t player = 0xFFFF;              // +0x1C squad ref
  uint32_t team = 0xFFFFFFFFu;           // +0x24
  uint16_t reg = 0xFFFF;                 // +0x28
  uint32_t date = kDateInvalid;          // +0x2C the day it was shown
  int32_t last_outcome = 4;              // +0x34 scene 109: how the last league derby ended
  bool objective_changed = false;        // +0x39 series 2: the season objective was replaced at mid-season
  std::array<uint8_t, 2> places{0xFF, 0xFF};                  // +0x3A, +0x3B table places the text and the answers use
  std::array<uint64_t, 3> players{0xFFFF, 0xFFFF, 0xFFFF};    // +0x40
  std::array<uint32_t, 3> teams{0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu};  // +0x58
  std::array<uint16_t, 3> regs{0xFFFF, 0xFFFF, 0xFFFF};       // +0x64
  std::array<int32_t, 3> values{-1, -1, -1};                  // +0x6C
  std::array<uint32_t, 3> dates{kDateInvalid, kDateInvalid, kDateInvalid};  // +0x7C
  bool operator==(const SceneRecord&) const = default;
};

// The scenes' tables in the exe (platform/pc/exe_tables.cpp).
struct SceneTables {
  struct Row { int series = 0, next = 0; bool open = false; int pass = 0; };  // 0x1427EE8A0, by id
  struct Effect {                                                             // 0x1427EFEF0, by id
    int type = 0;     // 1: the default effect applies the columns below
    int answers = 0;  // 3, or 0: the scene asks nothing and its values stand in the first column
    std::array<float, 3> followers{};  // percent of the follower total
    std::array<int32_t, 3> points{};   // World::Finance::point_factor
    std::array<int32_t, 3> morale{};   // of the record's player
    int credit = 0;                    // whom the new followers came for: 1 the record's team, 2 its player
  };
  struct KeyId { int key = 0, id = 0; };
  std::vector<Row> rows;
  std::vector<Effect> effects;
  std::vector<KeyId> objective_keys;        // 0x1427FD6A0: season objective id -> reward key
  std::vector<uint16_t> points_band;        // 0x1427EFC10: league points after three rounds, by club band * 4 + squad band
  std::array<int32_t, 16> ultimatum_points{};  // 0x142BFF300: the most points after five rounds that bring the ultimatum, by the same bands; 0 never
  std::array<float, 10> follower_rank{};    // 0x142991130: followers of a new career by the club-ranking byte
  std::array<int32_t, 3> star_followers{};  // 0x1429910C8: the followers a player of class 6 or more brings, ranking byte from 8
  std::array<int32_t, 3> star_followers_low{};  // 0x1429910D8: the same below 8
  bool complete() const {
    return rows.size() == kSceneCount && effects.size() == kSceneCount && objective_keys.size() == 35 && points_band.size() == 16;
  }
};

// Where the career stands in the stop's scenes. Transient: nothing is saved and no day passes before the last one is closed.
struct SceneWait {
  std::vector<int> open;  // still to be closed, the next one first: the reverse of the order in which they were judged
  int passes_left = 0;    // of InfoEventML_ShowScenes' two
  bool operator==(const SceneWait&) const = default;
};

// Who answers a scene that asks: 0..2, called when the scene is the next to close.
using SceneAnswer = std::function<int(const World&, int id, const SceneRecord&)>;

struct SceneReport {
  std::vector<int> shown;                // in the order shown
  std::vector<std::string> unsupported;  // a condition that could not be decided
  std::vector<int> dismissals;           // scenes that dismissed him, or would have under a policy that keeps his post (ml/manager_automation.h)
};

// ScenarioManager_ResetSeason (0x140F44970): every record cleared; the first series of each line open, the others locked. At the career setup
// and on calendar event 1 (1 July).
void scenes_reset_season(World& w, const SceneTables& t);

// The scene the career waits for at today's stop, -1 when none is left. InfoEventML_ShowScenes (0x141338290) judges every scene of a pass before
// the first one is seen, and its second pass comes when the first one's scenes are closed; once per date (World::scenes_day), none on the creation
// day of a career that starts in August, without records (World::scenes empty) or after a dismissal. A host calls it when the stop is reached.
int next_scene(World& w, const MlTables& t, SceneReport& rep);
// Whether the scene asks the manager for one of three answers; the others are only watched.
bool scene_asks(const SceneTables& t, int id);
// The first press conference, scenes 0 to 5, goes on with a second question: the football he wants to see, which is the only one of scene 6.
bool scene_asks_again(int id);
// The manager closes the scene he sees; its effect on the career comes now, as when the game's screen closes. False, and nothing changes, when no
// scene is open or the answer does not fit: 0..2 for a scene that asks, none for one that does not. One draw when it dismisses a manager who has a national
// team (ml/manager_posts.h). second: his other answer, where the scene asks again; a career nobody plays gives none.
bool close_scene(World& w, const MlTables& t, std::optional<int> answer, pes::competition::Xorshift128& rng, std::optional<int> second = {});
// The scene shown in a series this season (0x140F46370).
std::optional<int> shown_scene(const World& w, const SceneTables& t, int series);
// The football he spoke up for at his first press conference (0 clean, 1 a show, 2 hard work), once a scene of it has been shown this season.
std::optional<int> promised_style(const World& w, const SceneTables& t);
// Whether closing the scene dismisses the manager.
bool scene_dismisses(int id);
bool scenes_waiting(const World& w);
// The competitions the scene's texts name (0x140F44B30): the record's, or for the talks about the season's objective those of the club as it stands today.
std::array<uint16_t, 3> scene_competitions(const World& w, const MlTables& t, int id, const SceneRecord& r);

// Followers of the club (EditData +0x1798B80..+0x1798BA4).
// Club_Followers_ComputeTotal (0x141589E90), at the career setup: the club's popularity counter times its ranking's factor, plus the squad's stars.
void followers_setup(World& w, const MlTables& t);
// Club_Followers_Add: `gained` followers more, credited to a player or a club when one is given; nothing for 0 or fewer.
void followers_add(World& w, int32_t gained, uint64_t player, uint32_t team);
// What is left of a gain by a story of the news report: less above 50 million followers, a thousandth above 100 million (0x1415892C0 with its flag).
int32_t followers_damped(const World& w, int32_t gained);
// The copy of the total as the user proceeds (0x1412FE5D0, from ML_UserMatch_PostFlow's 0x1412FD300; not while the August-start flag is set).
void followers_proceed(World& w);

// One condition: what function 2 of the scene's class returns on this state, with the record it fills and the message it posts.
struct SceneOutcome {
  bool shown = false;
  bool unsupported = false;  // not ported, or an input the World does not hold
  uint32_t message = 0;      // 0x73, or 0x74 with the scene's id; 0 none
  SceneRecord record;
};
bool scene_ported(int id);  // false: the condition is not decided here and the scene stays open
SceneOutcome scene_test(const World& w, const MlTables& t, const ObjectiveMatch& match, int id);

}  // namespace pes::ml
