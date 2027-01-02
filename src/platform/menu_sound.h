// The sound of the menus from the game's own files: the pages ask for sounds and music by the original's numbers, and this finds the cue, loads its waves
// and gives it to the mixer. It opens no loudspeaker (audio_output.h does) and makes no sound without one.
#pragma once
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "audio/mixer.h"
#include "audio/music.h"
#include "formats/acb/acb.h"
#include "formats/playlist/playlist.h"
#include "menu/system_settings.h"
#include "pc/exe_tables.h"
#include "vfs/vfs.h"

namespace pes::platform {

class MenuSound {
 public:
  // files outlives this. seed: of the order of the songs. What cannot be read is left out and named in failed(); throws acb::Error without the project file.
  MenuSound(const vfs::Vfs& files, SoundTables tables, uint32_t seed);

  void follow(const menu::SystemSettings& settings);   // the volumes and the songs with a tick
  // Once for each picture. asked: numbers of sounds; music: number of a kind.
  void step(std::span<const int> asked, int music, uint32_t now);
  void play_song(std::optional<int> id, uint32_t fade_ms);   // Pages::play_song
  const playlist::Song* song() const;                  // of the list, when one plays
  const playlist::Song* begun() const { return begun_; }   // the same, only after the call of step with which it began to be heard
  const playlist::Playlist& songs() const { return playlist_; }

  audio::Mixer& mixer() { return mixer_; }
  const std::vector<std::string>& failed() const { return failed_; }
  std::optional<audio::Sound> find(const std::string& cue) const;   // with its waves; nothing when it is not there

 private:
  struct Bank { acb::Bank bank; std::string stream; acb::WaveList own, streamed; };   // stream: path of the .awb

  const vfs::Vfs& files_;
  SoundTables tables_;
  std::vector<Bank> banks_;
  playlist::Playlist playlist_;
  audio::Mixer mixer_;
  audio::Music music_;
  std::map<int, std::optional<audio::Sound>> loaded_;   // of the numbers asked for so far
  std::array<std::set<int>, menu::SystemSettings::kTrackLists> silent_;
  bool lists_set_ = false;
  const playlist::Song* begun_ = nullptr;
  audio::Mixer::Handle named_ = 0, alone_ = 0;
  std::vector<std::string> failed_;
};

}  // namespace pes::platform
