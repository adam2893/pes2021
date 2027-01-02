#include "audio/mixer.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace pes::audio {
namespace {

constexpr uint64_t samples_of(uint64_t ms) { return ms * Mixer::kRate / 1000; }
constexpr size_t kBlock = 256;   // levels move in steps of this many samples; within one they are drawn as a line

// The band that passes, for both sides.
struct Band {
  BandPass f;
  bool on;
  float x1[2]{}, x2[2]{}, y1[2]{}, y2[2]{};
  Band(float from, float to) : f(band_pass(acb::cutoff_hz(from), acb::cutoff_hz(to), float(Mixer::kRate))), on(from > 0 || to < 1) {}
  float operator()(float x, int c) {
    if (!on) return x;
    const float y = f.b * (x - x2[c]) - f.a1 * y1[c] - f.a2 * y2[c];
    x2[c] = x1[c], x1[c] = x, y2[c] = y1[c], y1[c] = y;
    return y;
  }
};

}  // namespace

BandPass band_pass(float from_hz, float to_hz, float rate) {
  const double from = std::max(from_hz, 10.0f), to = std::min(to_hz, rate / 2 - 100);
  if (from > to - 1) return {0, 0, 0};
  const double low = std::tan(std::numbers::pi * from / rate), high = std::tan(std::numbers::pi * to / rate), width = high - low, middle = low * high, all = 1 + width + middle;
  return {float(width / all), float(2 * (middle - 1) / all), float((1 - width + middle) / all)};
}

struct Mixer::Playing {
  // One wave of the cue. It is asked for again after voice.again_ms; each time it sounds once more beside itself.
  struct Part {
    acb::Voice voice;
    hca::Bytes bytes;
    uint64_t next = 0;                // when it is asked for, in samples since the cue began
    uint32_t asked = 0;
    bool more = true;
  };
  struct Running {
    const acb::Voice* voice;
    hca::Wave wave;
    Band band;
    uint64_t begun = 0;
    std::optional<uint64_t> release_at;
    double step = 1, place = 0;       // of a wave with another rate
    float before[2]{}, after[2]{};
    bool over = false;
  };

  Handle handle = 0;
  acb::Cue cue;
  float bus = 0;
  std::vector<Part> parts;
  std::vector<std::unique_ptr<Running>> running;
  uint64_t age = 0, from_ms = 0, fade_in = 0;
  std::optional<uint64_t> stop_at;    // age at which stop() came
  uint64_t fade_out = 0;
  bool first = true;
  std::optional<uint64_t> begun_first;
  float level_before = -1;
};

Mixer::Mixer(acb::Project project) : project_(std::move(project)) {
  for (const auto& r : project_.reactions) ducks_.push_back({r});
}
Mixer::~Mixer() = default;

Mixer::Handle Mixer::start(const Sound& sound, uint32_t from_ms, uint32_t fade_ms) {
  if (sound.waves.size() != sound.cue.voices.size()) throw hca::Error("a cue without its waves");
  auto p = std::make_unique<Playing>();
  p->cue = sound.cue;
  for (const auto& [name, level] : p->cue.sends) {
    const auto bus = project_.buses.find(name), master = project_.buses.find("MasterOut");
    const float out = master == project_.buses.end() ? 1.0f : master->second;
    p->bus += level * (name == "MasterOut" ? out : (bus == project_.buses.end() ? 1.0f : bus->second) * out);
  }
  for (size_t i = 0; i < sound.waves.size(); ++i) {
    (void)hca::Wave(sound.waves[i]);   // refused now, not while it plays
    p->parts.push_back({p->cue.voices[i], sound.waves[i], samples_of(p->cue.voices[i].start_ms)});
  }
  p->from_ms = from_ms;
  p->fade_in = samples_of(fade_ms);
  const std::lock_guard hold(lock_);
  if (++last_ == 0) ++last_;
  p->handle = last_;
  playing_.push_back(std::move(p));
  return last_;
}

void Mixer::stop(Handle h, uint32_t fade_ms) {
  const std::lock_guard hold(lock_);
  for (auto& p : playing_) if (p->handle == h && !p->stop_at) {
    uint32_t own = 0;
    for (const Playing::Part& k : p->parts) own = std::max(own, k.voice.release_ms);
    p->stop_at = p->age;
    p->fade_out = samples_of(std::max(fade_ms, own));
  }
}

bool Mixer::plays(Handle h) const {
  const std::lock_guard hold(lock_);
  return h != 0 && std::any_of(playing_.begin(), playing_.end(), [h](const auto& p) { return p->handle == h && !p->stop_at; });
}

std::optional<uint32_t> Mixer::position_ms(Handle h) const {
  const std::lock_guard hold(lock_);
  for (const auto& p : playing_)
    if (p->handle == h && p->begun_first) return uint32_t(p->from_ms + (p->age - *p->begun_first) * 1000 / kRate);
  return std::nullopt;
}

void Mixer::set_volume(std::string_view category, float volume) {
  const std::lock_guard hold(lock_);
  uint32_t number = 0;
  if (project_.category(category, &number)) user_[number] = std::clamp(volume, 0.0f, 1.0f);
}

float Mixer::held(std::string_view category) const {
  const std::lock_guard hold(lock_);
  uint32_t number = 0;
  float v = 1;
  if (project_.category(category, &number)) for (const Duck& d : ducks_) if (d.rule.to == number) v *= d.now;
  return v;
}

float Mixer::level(const Playing& p) const {
  float v = p.bus;
  for (const uint32_t c : p.cue.categories) {
    if (const auto known = project_.categories.find(c); known != project_.categories.end()) v *= known->second.volume;
    if (const auto set = user_.find(c); set != user_.end()) v *= set->second;
    for (const Duck& d : ducks_) if (d.rule.to == c) v *= d.now;
  }
  if (p.fade_in && p.age < p.fade_in) v *= float(p.age) / float(p.fade_in);
  if (p.stop_at) v *= p.fade_out ? std::max(0.0f, 1 - float(p.age - *p.stop_at) / float(p.fade_out)) : 0.0f;
  return v;
}

void Mixer::step_ducks(size_t samples) {
  for (Duck& d : ducks_) {
    const bool heard = std::any_of(playing_.begin(), playing_.end(), [&](const auto& p) {
      return !p->stop_at && std::find(p->cue.categories.begin(), p->cue.categories.end(), d.rule.from) != p->cue.categories.end(); });
    if (heard) d.held_until = now_ + samples_of(d.rule.hold_ms);
    const bool down = heard || now_ < d.held_until;
    const uint64_t way = samples_of(down ? d.rule.down_ms : d.rule.up_ms);
    const float step = way ? (1 - d.rule.level) * float(samples) / float(way) : 1;
    d.now = down ? std::max(d.rule.level, d.now - std::abs(step)) : std::min(1.0f, d.now + std::abs(step));
  }
}

void Mixer::render(float* out, size_t samples) {
  const std::lock_guard hold(lock_);
  std::fill(out, out + 2 * samples, 0.0f);
  for (size_t done = 0; done < samples;) {
    const size_t n = std::min(kBlock, samples - done);
    step_ducks(n);
    for (auto& p : playing_) {
      if (p->level_before < 0) p->level_before = level(*p);
      for (Playing::Part& k : p->parts) while (k.more && k.next < p->age + n && !p->stop_at) {
        const bool busy = k.voice.alone && std::any_of(p->running.begin(), p->running.end(), [&](const auto& r) { return r->voice == &k.voice && !r->over; });
        if (!busy) {
          auto r = std::make_unique<Playing::Running>(&k.voice, hca::Wave(k.bytes), Band(k.voice.low, k.voice.high));
          r->begun = k.next;
          if (k.voice.release_ms_at) r->release_at = k.next + samples_of(*k.voice.release_ms_at - std::min(*k.voice.release_ms_at, k.voice.start_ms));
          r->step = double(r->wave.rate()) / kRate;
          if (p->first && p->from_ms) r->wave.seek(p->from_ms * r->wave.rate() / 1000);
          if (!p->begun_first) p->begun_first = k.next;
          p->running.push_back(std::move(r));
        }
        ++k.asked;
        k.more = k.voice.again_ms != 0 && (k.voice.times == 0 || k.asked < k.voice.times);
        k.next += samples_of(k.voice.again_ms);
      }
      if (!p->running.empty()) p->first = false;
      p->age += n;
      const float level_after = level(*p);
      p->age -= n;
      for (auto& r : p->running) {
        const size_t from = r->begun > p->age ? size_t(r->begun - p->age) : 0;
        const size_t ch = r->wave.channels();
        const bool same = r->step == 1;
        size_t have = n - from;
        if (same) { block_.assign((n - from) * ch, 0.0f); have = r->wave.read(block_.data(), n - from); }
        for (size_t i = 0; i < have; ++i) {
          float s[2];
          if (same) { s[0] = block_[i * ch]; s[1] = block_[i * ch + (ch > 1)]; }
          else {
            while (r->place >= 0 && !r->over) {
              float next[8]{};
              if (r->wave.read(next, 1) == 0) { r->over = true; break; }
              r->before[0] = r->after[0]; r->before[1] = r->after[1];
              r->after[0] = next[0]; r->after[1] = next[ch > 1];
              r->place -= 1;
            }
            const float w = float(r->place + 1);
            for (int c = 0; c < 2; ++c) s[c] = r->before[c] + (r->after[c] - r->before[c]) * w;
            r->place += r->step;
            if (r->over) break;
          }
          const uint64_t at = p->age + from + i, lived = at - r->begun;
          float g = r->voice->gain;
          if (const uint64_t a = samples_of(r->voice->attack_ms); lived < a) g *= float(lived) / float(a);
          if (r->release_at && at >= *r->release_at) {
            const uint64_t way = samples_of(r->voice->release_ms), gone = at - *r->release_at;
            if (gone >= way) { r->over = true; break; }
            g *= 1 - float(gone) / float(way);
          }
          // Between the level before this block and the one after it on a line.
          for (int c = 0; c < 2; ++c) s[c] = r->band(s[c], c) * g;
          float* to = out + 2 * (done + from + i);
          const float l = p->level_before + (level_after - p->level_before) * float(from + i) / float(n);
          to[0] += s[0] * l;
          to[1] += s[1] * l;
        }
        if (have < n - from) r->over = true;
      }
      std::erase_if(p->running, [](const auto& r) { return r->over; });
      p->age += n;
      p->level_before = level_after;
    }
    std::erase_if(playing_, [](const auto& p) {
      if (p->stop_at && p->age - *p->stop_at >= p->fade_out) return true;
      return p->running.empty() && std::none_of(p->parts.begin(), p->parts.end(), [](const auto& k) { return k.more; }); });
    now_ += n;
    done += n;
  }
  for (size_t i = 0; i < 2 * samples; ++i) out[i] = std::clamp(out[i], -1.0f, 1.0f);
}

}  // namespace pes::audio
