#include "ui/shared_parts.h"

#include <stdexcept>

#include "ui/text.h"

namespace pes::ui {
namespace {

// The texts hold a code for the button; the program turns it into a letter of the picture font.
std::string pad_picture(std::string_view code) {
  if (code == "\x11ja") return "\xEE\x80\x81";   // confirm: A
  if (code == "\x11jb") return "\xEE\x80\x80";   // return: B
  throw std::runtime_error("no picture known for this button code");
}

}  // namespace

void footer_hints(Scene& s, Library& lib, const std::vector<ButtonHint>& hints) {
  const auto boxes = s.boxes(0);
  const auto size = boxes.find("footer/size");
  const float room = size == boxes.end() ? 0 : size->second.x1 - size->second.x0;
  const auto width = [&](const std::string& t) {
    return layout_text(t, 0, 0, 0, {}, [&](int n) { return lib.font(n); }).line_width.front();
  };
  float at = 0;
  for (size_t i = 0; i < hints.size() && i < 7; ++i) {
    const auto code = lib.text(hints[i].button_text);
    if (!code) throw std::runtime_error("no text for the button hint");
    const std::string picture = pad_picture(*code);
    const float first = width(picture) + 6, second = width(hints[i].label) + 12;
    if (at + first + second > room) break;
    const std::string b = "footer/button_" + std::to_string(i);
    s.part(b + "/padIcon").text = picture;
    s.part(b + "/padIcon").move = {at, 0};
    s.part(b + "/text").text = hints[i].label;
    s.part(b + "/text").move = {at + first, 0};
    at += first + second;
  }
}

void choice_plates(Scene& s, const std::string& page, int count, int columns) {
  for (int i = 0; i < count; ++i)
    for (int k = 0; k < 9; ++k)
      s.part(page + "/choice_" + std::to_string(i) + "/plate/plate_slice_/plate_slice_" + std::to_string(k)).label =
          (i / columns + i % columns) % 2 ? "color_1" : "color_0";
}

void focus_choice(Scene& s, const std::string& choice, const std::vector<std::string>& texts, uint32_t since) {
  for (const std::string& p : {choice, choice + "/plate"}) {
    s.part(p).label = "cursorOver";
    s.part(p).since = since;
  }
  for (const auto& t : texts) s.part(choice + "/" + t).text_colour = kFocusedText;
}

}  // namespace pes::ui
