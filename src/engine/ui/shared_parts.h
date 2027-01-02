// The parts of a screen that the original's program arranges itself, the same way on every menu.
#pragma once
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "ui/scene.h"

namespace pes::ui {

constexpr float kUnavailable = 0.4f;   // the strength of a choice that cannot be taken now (captured: 50/127, which is 0.4 cut to the draws' steps)

// Which button a hint at the foot of the screen shows, and what it does.
struct ButtonHint { uint32_t button_text; std::string label; uint32_t second_button = 0; };   // the second one beside the first, where two do it
constexpr uint32_t kHelpButton = 0x670003, kMenuButton = 0x670004, kConfirmButton = 0x670012, kReturnButton = 0x670013, kXButton = 0x670008, kYButton = 0x670005, kLeftTrigger = 0x67000B, kRightTrigger = 0x67000C, kRightStick = 0x670032, kRightStickPressed = 0x670053, kCrossUp = 0x67009B, kCrossDown = 0x67009C;   // the original shows them in this order

// A text with the letters of the picture font in place of its codes for buttons; indents and colours stay for layout_text. Throws std::runtime_error for a code that is not known.
std::string pad_text(std::string_view text);

// Fills cmnFooter (or another movie with footer/button_n/{padIcon,text}): each hint starts where the one before ends;
// the picture takes its width + 6, the label its width + 12. At most seven, and none that would leave the part "size".
// Throws std::runtime_error for a button text whose picture is not known.
void footer_hints(Scene& footer, Library& lib, const std::vector<ButtonHint>& hints);

// Confirm and return, as every dialog has them.
std::vector<ButtonHint> dialog_hints(Library& lib);

// The hints as a scene of their own at the foot of the screen, at rest.
DrawList footer(Library& lib, const std::vector<ButtonHint>& hints, SceneReport* report = nullptr);
constexpr uint32_t kFooterFade = 12;   // pictures in which the original's comes in (cmnFooter)

// What the original puts behind most of its menus: the moving coloured background, and the game's name at the top left.
Scene moving_background(Library& lib, int set = 0);   // set: of its pictures and its ground's colour, 0 to 3
struct PageHead { Scene scene; std::shared_ptr<const Scene> backdrop; bool european = false; };   // what a page has instead of the usual: its head and, if not null, the background; european: the nations of Europe have their other flags (Library::european_flags)
Scene picture_background(Library& lib, const std::string& name);   // a picture in its place, of the game's folder for these
Scene header(Library& lib);

// The bar at the top right of a career's page (movie cmnInformationParts): the date where there is one, then at most three amounts, the last one at the right edge.
struct BarItem { std::string label, value; };
Scene information_bar(Library& lib, const std::string& date, const std::vector<BarItem>& items);
// The same bar with a team alone: the one that is being put in another place. emblem: a picture of the game, for a place kTeamBarEmblem wide.
inline constexpr float kTeamBarEmblem = 39;
Scene team_bar(Library& lib, const std::string& emblem, const std::string& name);

// The head of a window, `width` stage pixels wide: its layout is 1422 wide and only the plate and the title's room follow the window.
void headline(Scene& s, const std::string& part, std::string title, float width, bool centred = false);

// At the right end of such a head: the buttons that turn the pages, and which of them this is (from 1). triggers: the lower pair of
// shoulder buttons turns them.
void page_switch(Scene& s, const std::string& part, float width, size_t page, size_t pages, bool triggers = false);
// The letters that are pictures of the buttons (texts 0x67008F to 0x670092): the shoulder buttons, the triggers; each left and right.
constexpr const char *kShoulderLetters[] = {"\xEE\x83\x98", "\xEE\x83\x99"}, *kTriggerLetters[] = {"\xEE\x83\x9A", "\xEE\x83\x9B"};
// The same where the layout has a place for them.
void page_buttons(Scene& s, const std::string& place, size_t page, size_t pages, bool triggers = false);

// Neighbouring choices of a page have two slightly different plates, like a chess board. `choice`: how the layout calls them, before their number; `plate`:
// how it calls their plate.
void choice_plates(Scene& s, const std::string& page, int count, int columns, const std::string& choice = "choice_", size_t first = 0, const std::string& plate = "plate");

// The focus on a choice: its plate glows and its texts turn green.
void focus_choice(Scene& s, const std::string& choice, const std::vector<std::string>& texts, uint32_t since = 0);

// cmnSelector as its script lays it out for the room it gets: an arrow at each end, the word in the middle.
void selector_room(Scene& s, const std::string& part, float width);
// The same of a uirSlider to adjust: its arrows; the bar itself is Part::bar. number: with its value written at the right (main/text), for which the bar
// leaves kSliderNumber (Part::Bar::beside).
constexpr float kSliderNumber = 66;
void slider_room(Scene& s, const std::string& part, float width, bool number = false);

// cmnSelectorJump, a value with the sign that it opens something, at the right end; and its room.
void jump_room(Scene& s, const std::string& part, float width);

// cmnTextInput for one word to type: the word between two margins, the sign of a keyboard at the right end; and its room.
void typed_room(Scene& s, const std::string& part, float width);

// Whether a part shows that the focus is on it: the change begins now. The arrows of a selector or slider and the sign of a jump are seen only then.
void look(Scene& s, const std::string& part, bool here, uint32_t now);
void look_arrows(Scene& s, const std::string& selector, bool here, uint32_t now);
void look_jump(Scene& s, const std::string& jump, bool here, uint32_t now);
// The plate of a choice in a list: its glow begins again when the focus comes.
void choice_plate(Scene& s, const std::string& choice, bool here, uint32_t now);
inline std::optional<int> look_colour(bool here) { return here ? std::optional(kFocusedText) : std::nullopt; }

// The bar beside a list (uirScroll): `total` rows, `visible` of them on the page, `first` the one on top. Without more rows than places there is none.
// The original's rule (0x140E7E380, 0x140E7E4B0): the grip is the visible share of the bar but at least its own drawn height, and travels the rest.
void scroll_bar(Scene& s, const std::string& part, size_t total, size_t visible, size_t first);

// How the original's pages come and go (the movie cmnFrameAnime): a new page comes from the right, the one before it leaves to the left; on the way back
// the other way round. The page is moved and faded as a whole.
enum class Movement : uint8_t { in, out, back_in, back_out };
// dialog: the movie cmnFrameAnimeDialog, by which what lies over a page comes and goes.
struct Place { float x = 0, y = 0, strength = 1, scale = 1; };   // scaled about the middle of the stage: a window begins 1.2 times as large
uint32_t movement_length(Library& lib, Movement m, bool dialog = false);                // in pictures
Place movement_place(Library& lib, Movement m, uint32_t age, bool dialog = false);      // `age` pictures after it began; it stays as the last one leaves it
void move_page(Library& lib, Part& page, Movement m, uint32_t age);
DrawList put(DrawList what, const Place& at);                                          // all of it, moved and faded

// A page under an open question: the glow of its focus stands at its beginning (all three captures of such a page).
DrawList draw_covered(Scene page, uint32_t now, SceneReport* report = nullptr);

// The dark sheet that the original lays over a screen below an open list or question, and how strong it is `age` pictures after it began to come or to
// go (the movie cmnBlind).
Draw veil(uint8_t strength = 102);
constexpr uint32_t kVeilFade = 10;   // pictures until it is there or gone
Place veil_place(Library& lib, bool comes, uint32_t age);

}  // namespace pes::ui
