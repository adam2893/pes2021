#include "formats/playlist/playlist.h"

#include <algorithm>
#include <charconv>
#include <optional>
#include <stdexcept>
#include <utility>

namespace pes::playlist {
namespace {

std::string plain(std::string_view s) {
  static constexpr std::pair<std::string_view, char> kSigns[]{{"&amp;", '&'}, {"&lt;", '<'}, {"&gt;", '>'}, {"&quot;", '"'}, {"&apos;", '\''}};
  std::string out;
  while (!s.empty()) {
    const auto sign = std::find_if(std::begin(kSigns), std::end(kSigns), [&](const auto& k) { return s.starts_with(k.first); });
    out += sign == std::end(kSigns) ? s.front() : sign->second;
    s.remove_prefix(sign == std::end(kSigns) ? 1 : sign->first.size());
  }
  return out;
}

// The value of ` name="..."` in an element.
std::optional<std::string> attribute(std::string_view element, std::string_view name) {
  const std::string key = " " + std::string(name) + "=\"";
  const size_t at = element.find(key);
  if (at == std::string_view::npos) return std::nullopt;
  const size_t from = at + key.size(), to = element.find('"', from);
  if (to == std::string_view::npos) return std::nullopt;
  return plain(element.substr(from, to - from));
}

std::optional<int> number(std::string_view element, std::string_view name = "Id") {
  const auto text = attribute(element, name);
  int v = 0;
  if (!text || std::from_chars(text->data(), text->data() + text->size(), v).ec != std::errc{}) return std::nullopt;
  return v;
}

}  // namespace

const Song* Playlist::song(int id) const {
  const auto at = std::find_if(songs.begin(), songs.end(), [id](const Song& s) { return s.id == id; });
  return at == songs.end() ? nullptr : &*at;
}

const Playlist::List* Playlist::list(std::string_view name) const {
  const auto at = std::find_if(lists.begin(), lists.end(), [name](const List& l) { return l.name == name; });
  return at == lists.end() ? nullptr : &*at;
}

Playlist parse(std::string_view xml) {
  Playlist out;
  bool in_songs = false, in_list = false;
  for (size_t from = xml.find('<'); from != std::string_view::npos;) {
    size_t to = from + 1;   // a ">" between quotes does not end the element
    for (bool quoted = false; to < xml.size() && (quoted || xml[to] != '>'); ++to) quoted ^= xml[to] == '"';
    const std::string_view element = xml.substr(from, to - from);
    if (element.starts_with("<CueList")) in_songs = true;
    else if (element.starts_with("</CueList")) in_songs = false;
    else if (element.starts_with("<List ")) { in_list = true; out.lists.push_back({attribute(element, "ListName").value_or(""), {}, number(element, "OffsetStart").value_or(0) != 0}); }
    else if (element.starts_with("</List")) in_list = false;
    else if (element.starts_with("<Label"))
      if (const auto id = number(element)) {
        const auto ms = [&](std::string_view name) { return uint32_t(std::max(0, number(element, name).value_or(0))); };
        if (in_songs) out.songs.push_back({*id, attribute(element, "Title").value_or(""), attribute(element, "Artist").value_or(""), attribute(element, "CueName").value_or(""),
                                           ms("Offset"), ms("RemainTimeForFadeoutStart"), ms("FadeoutTime"), ms("FadeoutWaitTime")});
        else if (in_list) out.lists.back().ids.push_back(*id);
      }
    from = to < xml.size() ? xml.find('<', to) : std::string_view::npos;
  }
  if (out.songs.empty()) throw std::runtime_error("the list of songs has none");
  return out;
}

}  // namespace pes::playlist
