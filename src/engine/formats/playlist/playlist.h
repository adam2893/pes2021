// The game's list of songs (common/sound/menu/playlist/Playlist.xml): what each is called, and which of them a place plays. Written by a converter of the
// original, one element to a line: <Label ... Id="" Title="" Artist=""/> inside <CueList>, then <List ListName=""> with <Label Id=""/>.
#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace pes::playlist {

struct Song {
  int id = 0;
  std::string title, artist, cue;   // cue: of the sound bank BGM_P2P
  uint32_t offset_ms = 0, remain_ms = 0, fade_ms = 0, wait_ms = 0;   // audio::Song
};
struct Playlist {
  std::vector<Song> songs;
  struct List { std::string name; std::vector<int> ids; bool within = false; };   // within: it begins within its first song
  std::vector<List> lists;

  const Song* song(int id) const;
  const List* list(std::string_view name) const;
};
// Elements it does not know are passed over. Throws std::runtime_error if there is no song in it.
Playlist parse(std::string_view xml);

}  // namespace pes::playlist
