// One menu screen: a layout of the game, what the game puts into it, and what that draws at a moment.
//
// The layout names its parts (main/window/page/choice_0/item); a part whose class is a menu component is filled from
// the shared layouts: uirText with a text, uirPlate... with a nine-slice plate stretched to the part's size,
// uirHeadline with the headline, uirHelpBox with the help box, uirSlider with a bar, uirAbilityNumber, uirSelector and uirArrow with their layouts, and a part with the setting SwfName with the movie of that name. Everything else about
// a screen (which text, which picture, what has the focus) is the caller's and goes into part().
// Rules and their evidence: FINDINGS 2026-12-28 (interface).
//
// Placement: x' = sx*u + rc*v + x, y' = rb*u + sy*v + y, inner transform first. Colour: c*mul + add, inner first,
// the result cut to n/127 as in the original's draws.
// Time: every clip has its own clock from its birth. A clip with labels plays the segment of the label it was given and
// stays on its last frame; without one it stays in the segment at frame 0. A clip without labels repeats.
#pragma once
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "ui/draw_list.h"
#include "ui/library.h"
#include "ui/text.h"

namespace pes::ui {

struct Part {
  std::optional<std::string> text;
  std::optional<int> text_colour;       // palette id, instead of the layout's
  int font = 0;                         // font number, instead of the layout's (0 = the layout's)
  std::optional<float> text_scale;      // of the font, instead of the layout's
  std::string movie;                    // a layout drawn in the part's place
  std::string picture;                  // a named plate stretched over the part
  std::string file;                     // a picture file stretched over the part (Library::file)
  std::optional<uint32_t> scroll_since; // a text of the running kind that is too long begins to run at this frame; without it, it stands
  uint32_t scroll_every = 0;            // and again so many frames after each beginning (the kind that runs once each time)
  float squeeze_up_to = 0;              // up to this much too long it is made narrower instead of running
  std::string label;                    // what the part (or the movie in it) plays, from frame `since` of its life on
  uint32_t since = 0;
  std::optional<uint32_t> frame;        // the frame the movie in it stands on (a gauge of single pictures), instead of playing
  std::optional<Colour> tint;           // instead of the layout's own colour factor (a club's colour)
  std::optional<Colour> dye;            // every point of it in this colour, only its own alpha counts (a script's ColorTransform.color)
  std::pair<float, float> move{0, 0};   // added to the layout's position
  std::optional<float> height;          // of a plate, instead of the layout's
  float stretch = 1;                    // of any other part, downwards from its own point
  float widen = 1;                      // of a text's room or of any other part but a plate, to the right from its own point
  std::optional<int> align;             // of a text, instead of the layout's: 0 left, 1 in the middle, 2 right
  std::optional<float> alpha;           // its strength in place of the layout's, 0 to 1
  struct Spot { std::optional<float> x, y, width; float turn = 0; };   // width: its content's; turn: in radians, instead of the layout's own size and slant
  std::optional<Spot> spot;             // where a layout's script puts it, in the units of what it stands in
  struct Bar { double value = 0, most = 1; Colour colour{0, 170, 140, 255}; bool grip = false; float beside = 0; bool stepped = false, adjusts = false; };
  std::optional<Bar> bar;               // of a uirSlider: how far it is filled, the filling's colour, whether a grip shows its end, what is left for a number at its right;
                                        // adjusts: the player sets it, though the layout does not say so; stepped: the same, in as many blocks as its most
  std::vector<std::pair<float, float>> outline;   // of a clip: an area drawn over it, in its own units, in the colour `area`
  Colour area{0, 0, 0, 0};
  bool flat = false;                    // an emblem drawn as a plain picture, not on its flat model: whole pixels by rounding
  bool softens = false;                 // a uirBlurRound whose page blurs what lies under it (Draw::softens)
  bool lowest = false;                  // drawn before everything else of its clip, whatever its depth (there from the clip's beginning, outside masks)
  bool visible = true;
};

struct Box { float x0 = 0, y0 = 0, x1 = 0, y1 = 0; };

struct SceneReport {
  std::vector<std::string> unresolved;   // parts whose movie, plate or picture no opened package has
  std::vector<std::string> too_wide;     // texts that do not fit (see ui/text.h)
  int missing_letters = 0;
};

class Scene {
 public:
  Scene(Library& library, std::string movie);   // throws std::runtime_error if no opened package has the movie
  // The caller's say over a part, by its path of names from the movie's root. Unknown paths have no effect.
  Library& library() const { return library_; }
  Part& part(const std::string& path) { return parts_[path]; }
  void play(const std::string& instead_of, const std::string& label, uint32_t since) { for (auto& [_, p] : parts_) if (p.label == instead_of) p.label = label, p.since = since; }
  void pictures(std::string from, std::string to) { pictures_.from = std::move(from); pictures_.to = std::move(to); }   // those whose names begin with `from`: the ones with `to` instead
  void pictures_of(std::string package) { pictures_.package = std::move(package); }   // an opened package, where others have pictures of the same names
  struct Pictures { std::string from, to, package; };
  void restart(const std::string& label, uint32_t now) { for (auto& [_, p] : parts_) if (p.label == label) p.since = now; }   // every part that plays it
  DrawList draw(uint32_t frame, SceneReport* report = nullptr) const;
  // Where the named parts lie at a frame, by path: the part's point on the screen and the size of what it holds in its first frame.
  std::map<std::string, Box> boxes(uint32_t frame) const;

 private:
  Library& library_;
  std::string movie_;
  std::map<std::string, Part> parts_;
  Pictures pictures_;
};

// Where a clip is `age` frames after it was told to play `label` ("" or a label it does not have = its first frame): it plays on
// until one of its scripts stops it or sends it to a label; without scripts it starts again after its last frame.
struct Played {
  uint32_t frame = 0;
  uint32_t from = 0;      // the frame it was last sent to
  uint32_t first = 0;     // the frame it began at
};
Played played(const afp::Clip& c, const afp::FrameScripts& scripts, uint32_t age, const std::string& label);

}  // namespace pes::ui
