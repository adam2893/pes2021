#include "menu_sound.h"

#include <algorithm>
#include <exception>
#include <memory>
#include <utility>

namespace pes::platform {
namespace {

const std::string kFolder = "common/sound/menu/";
// The banks of the menus in the order in which the program looks for a cue: the two of its data packs before the others, and of equals the one loaded last.
// Sound mods add music to DP that BGM holds too. In the plain game DP and DP_Mode hold one cue without waves each, which hides "SE_SYS_ERROR" and
// "SE_OL_MATCHING_NG" of the others: silent, as the original's own search makes them (FINDINGS 3 January 2027).
constexpr const char* kBanks[] = {"DP_Mode", "DP", "BGM", "BGM_P2P", "SE_Mode", "SE_System"};
// The lists of the playlist in the order of the program's kinds of music, which is that of the settings.
constexpr const char* kLists[menu::SystemSettings::kTrackLists] = {"Menu", "Highlight"};

acb::WaveList streamed_waves(const vfs::Vfs& files, const std::string& path) {
  const uint64_t whole = files.size(path);
  const auto first = files.read_part(path, 0, std::min<uint64_t>(whole, 16));
  const auto head = files.read_part(path, 0, std::min<uint64_t>(whole, acb::wave_list_size(first.data(), first.size())));
  return acb::parse_wave_list(head.data(), head.size(), whole);
}

}  // namespace

MenuSound::MenuSound(const vfs::Vfs& files, SoundTables tables, uint32_t seed)
    : files_(files), tables_(std::move(tables)), mixer_(acb::parse_project(files.read(kFolder + "PES2021.acf"))), music_(mixer_, [this](const std::string& cue) { return find(cue); }, seed) {
  for (const std::string name : kBanks) {
    Bank b;
    const std::string path = kFolder + "acb/" + name + ".acb";
    try {
      b.bank = acb::parse_bank(files.read(path));
      if (!b.bank.own.empty()) b.own = acb::parse_wave_list(b.bank.own.data(), b.bank.own.size(), b.bank.own.size());
      if (std::any_of(b.bank.waves.begin(), b.bank.waves.end(), [](const acb::Wave& w) { return w.streamed; })) {
        b.stream = kFolder + "awb/" + name + ".awb";
        b.streamed = streamed_waves(files, b.stream);
      }
      banks_.push_back(std::move(b));
    } catch (const std::exception& e) {
      failed_.push_back(path + ": " + e.what());
    }
  }
  const std::string path = kFolder + "playlist/Playlist.xml";
  try {
    const auto bytes = files.read(path);
    playlist_ = playlist::parse({reinterpret_cast<const char*>(bytes.data()), bytes.size()});
  } catch (const std::exception& e) {
    failed_.push_back(path + ": " + e.what());
  }
}

std::optional<audio::Sound> MenuSound::find(const std::string& name) const {
  for (const Bank& b : banks_) {
    const acb::Cue* cue = b.bank.cue(name);
    if (!cue) continue;
    audio::Sound out{*cue, {}};
    std::map<size_t, hca::Bytes> read;   // a wave that two voices share is there once
    for (const acb::Voice& v : cue->voices) {
      hca::Bytes& wave = read[v.wave];
      if (!wave) {
        const acb::Wave& w = b.bank.waves[v.wave];
        const auto& waves = (w.streamed ? b.streamed : b.own).waves;
        const auto at = waves.find(w.number);
        if (at == waves.end()) return std::nullopt;
        const auto [from, size] = at->second;
        try {
          wave = std::make_shared<const std::vector<uint8_t>>(w.streamed ? files_.read_part(b.stream, from, size)
                                                                         : std::vector<uint8_t>(b.bank.own.begin() + std::ptrdiff_t(from), b.bank.own.begin() + std::ptrdiff_t(from + size)));
        } catch (const std::exception&) {
          return std::nullopt;
        }
      }
      out.waves.push_back(wave);
    }
    return out;
  }
  return std::nullopt;
}

void MenuSound::follow(const menu::SystemSettings& settings) {
  const auto volume = [&](menu::Volume v) { return float(settings.get(menu::SettingPage::audio, v)) / float(menu::info(menu::SettingPage::audio).rows[size_t(v)].most); };
  mixer_.set_volume("OptVol_Menu_SFX", volume(menu::Volume::menu_effects));
  mixer_.set_volume("OptVol_Menu_Music", volume(menu::Volume::music));
  if (lists_set_ && settings.silent == silent_) return;
  silent_ = settings.silent;
  lists_set_ = true;
  std::vector<audio::SongList> lists;
  for (size_t i = 0; i < std::size(kLists); ++i) {
    audio::SongList& out = lists.emplace_back();
    const auto* list = playlist_.list(kLists[i]);
    if (!list) continue;
    out.within = list->within;
    for (const int id : list->ids)
      if (const playlist::Song* s = playlist_.song(id); s && !silent_[i].contains(id)) out.songs.push_back({s->cue, s->id, s->offset_ms, s->remain_ms, s->fade_ms, s->wait_ms});
  }
  music_.set_lists(std::move(lists));
}

void MenuSound::step(std::span<const int> asked, int music, uint32_t now) {
  for (const int number : asked) {
    if (number < 0 || size_t(number) >= tables_.cues.size()) continue;
    auto [at, fresh] = loaded_.try_emplace(number);
    if (fresh) at->second = find(tables_.cues[size_t(number)]);
    if (!at->second) continue;
    try { mixer_.start(*at->second); } catch (const hca::Error&) { at->second.reset(); }   // a damaged wave of a mod: silence
  }
  if (music >= 0 && size_t(music) < tables_.music.size()) music_.ask(tables_.music[size_t(music)]);
  music_.step(uint32_t(uint64_t(now) * 1000 / 60));
  begun_ = song();
  if (begun_ && std::exchange(named_, music_.handle()) == music_.handle()) begun_ = nullptr;
}

void MenuSound::play_song(std::optional<int> id, uint32_t fade_ms) {
  mixer_.stop(std::exchange(alone_, 0), fade_ms);
  const playlist::Song* s = id ? playlist_.song(*id) : nullptr;
  const auto sound = s ? find(s->cue) : std::nullopt;
  if (!sound) return;
  try { alone_ = mixer_.start(*sound); } catch (const hca::Error&) {}   // a damaged song of a mod: silence
}

const playlist::Song* MenuSound::song() const {
  const auto id = music_.song();
  return id ? playlist_.song(*id) : nullptr;
}

}  // namespace pes::platform
