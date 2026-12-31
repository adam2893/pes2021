// The tables that the game picks body clips from (common/anime/AnimeTable/bin). Little-endian, records without a header. Layouts from the game's parsers
// (0x1406AA440, 0x1406AB6A0, 0x1406B2950); docs/me/animation.md. fidelity: every cell equals the original's readers (motion_data_check).
#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <span>
#include <string_view>
#include <vector>

#include "formats/anim/clip.h"

namespace pes::anim {

struct Choice {
  int clip = -1;  // -1: none
  bool mirrored = false;
};

// Animetable: rows by kind of movement, columns mostly by direction. The code that wants a clip knows row and column.
class ClipChoices {
 public:
  static constexpr int kColumns = 18;
  ClipChoices() = default;
  explicit ClipChoices(std::span<const uint8_t> file);
  Choice at(int row, int column) const;

 private:
  std::vector<Choice> cells_;
};

// Idletable and Movetable: which row of Animetable holds the movements for a kick, by its type (1 to 150) and by how high the ball is met (0 to 11), for a
// player who stands and for one who runs. The game reads them as one table (0x1406AA590, 0x1406ABBB0).
class KickRows {
 public:
  static constexpr int kTypes = 151, kHeights = 12;
  KickRows() = default;
  KickRows(std::span<const uint8_t> standing, std::span<const uint8_t> running);
  int at(int type, int height, bool in_run) const;  // -1: none

 private:
  std::vector<int16_t> rows_;  // standing and running next to each other
};

// Derivationdatatable: the movements that single players, or all with the same chosen free kick style, have in place of the common one. The file has six lists of
// fixed length without a header; which one is asked depends on the action. Kicks in open play ask `lofted` by the player and `set_kick` by the style, penalties `penalty` by both; the
// other lists are read, their use is not established.
class PersonalClips {
 public:
  enum class List : uint8_t { first, set_kick, third, lofted, penalty, sixth };
  PersonalClips() = default;
  explicit PersonalClips(std::span<const uint8_t> file);
  // The clip to play instead of `clip`; `clip` itself when there is none. `player`: his number in the game's data, not 0.
  int of_player(List list, int clip, uint32_t player) const;  // 0x1406B3560
  int of_style(List list, int clip, int style) const;         // 0x1406B3780; styles count from 0

 private:
  struct Record {
    uint32_t player = 0;       // 0: for a style
    int clip = 0, own = 0, style = 0;
  };
  static constexpr int kLists = 6;
  template <typename Match>
  int find(List list, int clip, Match&& match) const;
  std::array<std::vector<Record>, kLists> lists_;
};

// Definedatatable: which of the kinds of personal movements a player has. The kinds that skill moves ask for are 1, 17, 18 and 23.
class PersonalTricks {
 public:
  PersonalTricks() = default;
  explicit PersonalTricks(std::span<const uint8_t> file);
  bool has(uint32_t player, int kind) const;  // 0x1406B3920

 private:
  struct Record {
    uint32_t player = 0;
    int kind = 0;
  };
  std::vector<Record> all_;
};

// Slidedribble: movements with the ball. The record's number is made of digits: how he stands to his way before (one or two) and after (two), the foot (one)
// and the side he goes to (two). Names are given where the meaning is established (from the clips' own names, and from their touches); docs/me/slice-c.md.
struct DribbleClip {
  // What his pace does. "Sprint" is the fastest of the three.
  enum Pace : uint8_t { stands, starts, stops, speeds_up, slows_down, runs_on, starts_sprint, stops_sprint, into_sprint, sprints_on };
  enum Use : uint8_t { usual, use_1, feint, trap };
  int number = 0;
  int clip = 0;
  bool mirrored = false;
  uint8_t touch = 0;         // which touch of the clip the row is for
  float added_turn = 0;      // degrees that the body turns besides the clip's own turn
  float ball_ahead = 0;      // metres, at the touch
  float ball_kmh = 0;        // that the touch gives the ball (probable)
  float word_5 = 0, word_6 = 0;  // of the record by their place; meaning not established
  Pace pace = stands;
  Use use = usual;
  uint8_t from = 0, to = 0;  // how he stands to his way before and after, 0 to 12: 0 to 3 and 8 look along it, 7 and 12 go backwards
  uint8_t strain = 0;        // 1, 2: his speed may be bent less than usual for it
  bool other_foot = false;   // the last digit but two (which foot is which is probable)
  bool keeps_facing = false; // the body does not turn with the clip
  bool bit_8_4 = false, bit_8_5 = false;  // of the third word; meaning not established
};
class DribbleClips {
 public:
  DribbleClips() = default;
  explicit DribbleClips(std::span<const uint8_t> file);
  std::span<const DribbleClip> all() const { return records_; }
  // Records whose numbers differ in no digit but the first: a and b 0 to 12, d 0 or 1, last 0 to 17.
  std::span<const DribbleClip> group(int a, int b, bool d, int last) const;

 private:
  struct Range {
    uint32_t first = 0, count = 0;
  };
  static constexpr int kSide = 13, kLast = 18;
  std::vector<DribbleClip> records_;
  std::vector<Range> groups_;
};

// Parametricblendtable: sets of clips that are mixed by a value, such as the runs from slow to fast.
struct BlendPart {
  int clip = 0;
  float at = 0;
  bool mirrored = false;  // probable
};
std::vector<std::vector<BlendPart>> read_blends(std::span<const uint8_t> file);

}  // namespace pes::anim
