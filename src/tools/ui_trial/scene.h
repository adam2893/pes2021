// Stage UI-2, trial (UI-R1): a made-up 3D load for both libraries: 25 bodies with 64 bones, a shadow, a stand of 20,000 instances, two targets with floating point, a stencil mask, a
// blur and a tone curve, with original compressed textures. Every number of the load is an assumption of this trial, not a measurement of the original's match picture.
#pragma once
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#include <dxgi1_4.h>
#include <psapi.h>
#else
#include <mach/mach.h>
#include <sys/resource.h>
#endif

namespace pes::ui::trial {

inline constexpr uint32_t kWide = 1920, kHigh = 1080, kShadow = 2048, kBodies = 25, kStand = 20000, kBones = 64, kLevel = 256;

struct Corner { float at[3], normal[3], uv[2]; uint8_t bone[4], weight[4]; };
struct Instance { float place[4], tint[4]; };   // place: middle and half size
using Row = std::array<float, 4>;
using Block = std::array<Row, 8 + kBones * 3>;  // view 4, light 4, bones 3 each

inline float dot3(const float* a, const float* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

// Rows of a matrix that looks from `eye` to `to`; perspective with `zoom`, or parallel with the half width 1 / zoom.
inline void look(Row* out, std::array<float, 3> eye, std::array<float, 3> to, float zoom, float aspect, float front, float back, bool parallel) {
  float f[3], r[3], u[3];
  for (int i = 0; i < 3; ++i) f[i] = to[size_t(i)] - eye[size_t(i)];
  const float n = std::sqrt(dot3(f, f));
  for (float& v : f) v /= n;
  const float m = std::sqrt(f[2] * f[2] + f[0] * f[0]);
  r[0] = f[2] / m; r[1] = 0; r[2] = -f[0] / m;
  u[0] = f[1] * r[2] - f[2] * r[1]; u[1] = f[2] * r[0] - f[0] * r[2]; u[2] = f[0] * r[1] - f[1] * r[0];
  const float* e = eye.data();
  out[0] = {r[0] * zoom / aspect, r[1] * zoom / aspect, r[2] * zoom / aspect, -dot3(r, e) * zoom / aspect};
  out[1] = {u[0] * zoom, u[1] * zoom, u[2] * zoom, -dot3(u, e) * zoom};
  const float k = parallel ? 1 / (back - front) : back / (back - front);
  out[2] = {f[0] * k, f[1] * k, f[2] * k, -dot3(f, e) * k - front * k};
  out[3] = parallel ? Row{0, 0, 0, 1} : Row{f[0], f[1], f[2], -dot3(f, e)};
}

struct Scene {
  std::vector<Corner> corners;        // body, field, box
  std::vector<uint32_t> places;
  struct Part { uint32_t first, count; } body, field, box;
  std::vector<Instance> stand;

  Scene() {
    constexpr uint32_t kLimbs = 16, kRings = 31, kAround = 16;
    for (uint32_t l = 0; l < kLimbs; ++l) {
      const float x = (float(l % 4) - 1.5f) * 0.22f, y = float(l / 4) * 0.46f;
      const uint32_t base = uint32_t(corners.size());
      for (uint32_t r = 0; r < kRings; ++r)
        for (uint32_t a = 0; a <= kAround; ++a) {
          const float t = float(r) / (kRings - 1), w = 6.2831853f * float(a) / kAround, joint = t * 3, thick = 0.09f * std::sqrt(1 - 0.9f * (2 * t - 1) * (2 * t - 1));
          const uint32_t j = std::min(uint32_t(joint), 2u);
          const uint8_t second = uint8_t(std::lround((joint - float(j)) * 255));
          corners.push_back({{x + thick * std::cos(w), y + t * 0.44f, thick * std::sin(w)}, {std::cos(w), 0, std::sin(w)}, {float(a) / kAround, t},
                             {uint8_t(l * 4 + j), uint8_t(l * 4 + j + 1), 0, 0}, {uint8_t(255 - second), second, 0, 0}});
        }
      for (uint32_t r = 0; r + 1 < kRings; ++r)
        for (uint32_t a = 0; a < kAround; ++a) {
          const uint32_t p = base + r * (kAround + 1) + a, q = p + kAround + 1;
          places.insert(places.end(), {p, q, p + 1, p + 1, q, q + 1});
        }
    }
    body = {0, uint32_t(places.size())};
    uint32_t base = uint32_t(corners.size());
    for (int k = 0; k < 4; ++k) corners.push_back({{k & 1 ? 52.f : -52.f, 0, k & 2 ? 34.f : -34.f}, {0, 1, 0}, {k & 1 ? 13.f : 0, k & 2 ? 8.f : 0}, {}, {255, 0, 0, 0}});
    field = {uint32_t(places.size()), 6};
    places.insert(places.end(), {base, base + 2, base + 1, base + 1, base + 2, base + 3});
    base = uint32_t(corners.size());
    box = {uint32_t(places.size()), 36};
    for (uint32_t s = 0; s < 6; ++s) {
      for (int k = 0; k < 4; ++k) {
        Corner c{};
        const float side = s & 1 ? 1.f : -1.f;
        c.at[s / 2] = c.normal[s / 2] = side; c.at[(s / 2 + 1) % 3] = k & 1 ? 1.f : -1.f; c.at[(s / 2 + 2) % 3] = k & 2 ? 1.f : -1.f;
        c.uv[0] = k & 1 ? 1.f : 0; c.uv[1] = k & 2 ? 1.f : 0; c.weight[0] = 255;
        corners.push_back(c);
      }
      const uint32_t p = base + s * 4;
      places.insert(places.end(), {p, p + 1, p + 2, p + 2, p + 1, p + 3});
    }
    for (uint32_t i = 0; i < kStand; ++i) {
      const uint32_t row = i / 400, k = i % 400;
      stand.push_back({{(float(k) - 199.5f) * 0.3f, 1 + float(row) * 0.45f, 38 + float(row) * 0.7f, 0.13f}, {0.3f + 0.7f * float(i * 7 % 11) / 10, 0.3f + 0.7f * float(i * 5 % 13) / 12, 0.3f + 0.7f * float(i * 3 % 17) / 16, 1}});
    }
  }

  // body < 0: things that do not move
  static Block block(int body, float time) {
    Block b{};
    look(&b[0], {0, 13, -30}, {0, 1, 4}, 1.9f, float(kWide) / float(kHigh), 0.5f, 200, false);
    look(&b[4], {-20, 40, -15}, {0, 0, 0}, 1 / 30.f, 1, 1, 100, true);
    const float px = body < 0 ? 0 : float(body % 7 - 3) * 4.5f, pz = body < 0 ? 0 : float(body / 7) * 5 - 12;
    for (uint32_t j = 0; j < kBones; ++j) {
      const uint32_t l = j / 4;
      const float a = body < 0 ? 0 : 0.5f * float(j % 4) / 3 * std::sin(time * 6 + float(l) + float(body)), c = std::cos(a), s = std::sin(a);
      const float x = (float(l % 4) - 1.5f) * 0.22f, y = float(l / 4) * 0.46f;   // turns round the lower end of its limb
      b[8 + j * 3] = {c, -s, 0, px + x - c * x + s * y};
      b[9 + j * 3] = {s, c, 0, y - s * x - c * y};
      b[10 + j * 3] = {0, 0, 1, pz};
    }
    return b;
  }
};

struct Packed {
  uint32_t format, width, height;      // the format numbers of pes::ftex::PixelFormat
  std::vector<std::vector<uint8_t>> levels;
};

inline std::vector<Packed> read_packed(const std::string& path) {
  std::ifstream f(path, std::ios::binary);
  if (!f) throw std::runtime_error("cannot open " + path);
  const auto get = [&] { uint32_t v = 0; f.read(reinterpret_cast<char*>(&v), 4); return v; };
  std::vector<Packed> out;
  for (uint32_t k = get(); f; k = get()) {
    Packed p{k, get(), get(), {}};
    p.levels.resize(get());
    for (auto& l : p.levels) { l.resize(get()); f.read(reinterpret_cast<char*>(l.data()), std::streamsize(l.size())); }
    if (!f) throw std::runtime_error("cut off: " + path);
    out.push_back(std::move(p));
  }
  return out;
}

inline std::string file(const std::string& path) {
  std::ifstream f(path, std::ios::binary);
  if (!f) throw std::runtime_error("cannot open " + path);
  return {std::istreambuf_iterator<char>(f), {}};
}
inline void save(const std::string& path, const void* data, size_t n) { std::ofstream(path, std::ios::binary).write(static_cast<const char*>(data), std::streamsize(n)); }

// Megabytes this process uses: on the Mac everything together, on Windows its own memory and what it holds on the graphics card.
inline std::array<double, 2> memory() {
#ifdef _WIN32
  PROCESS_MEMORY_COUNTERS_EX m{};
  GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&m), sizeof m);
  static IDXGIAdapter3* card = [] {
    IDXGIFactory1* f = nullptr; IDXGIAdapter1* a = nullptr; IDXGIAdapter3* c = nullptr;
    if (SUCCEEDED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&f))) && SUCCEEDED(f->EnumAdapters1(0, &a))) a->QueryInterface(__uuidof(IDXGIAdapter3), reinterpret_cast<void**>(&c));
    return c;
  }();
  DXGI_QUERY_VIDEO_MEMORY_INFO v{};
  if (card) card->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &v);
  return {double(m.PrivateUsage) / 1048576, double(v.CurrentUsage) / 1048576};
#else
  task_vm_info_data_t m{};
  mach_msg_type_number_t n = TASK_VM_INFO_COUNT;
  task_info(mach_task_self(), TASK_VM_INFO, reinterpret_cast<task_info_t>(&m), &n);
  return {double(m.phys_footprint) / 1048576, 0};
#endif
}

// Milliseconds of processor time this process has used, over all its threads.
inline double worked() {
#ifdef _WIN32
  FILETIME a, b, kernel, user;
  GetProcessTimes(GetCurrentProcess(), &a, &b, &kernel, &user);
  return double((uint64_t(kernel.dwHighDateTime) << 32 | kernel.dwLowDateTime) + (uint64_t(user.dwHighDateTime) << 32 | user.dwLowDateTime)) / 10000;
#else
  rusage r;
  getrusage(RUSAGE_SELF, &r);
  return double(r.ru_utime.tv_sec + r.ru_stime.tv_sec) * 1000 + double(r.ru_utime.tv_usec + r.ru_stime.tv_usec) / 1000;
#endif
}

inline double now() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

inline void report(const char* who, double start, double all, double cpu, int pictures, const std::array<double, 2>& empty, const std::array<double, 2>& full) {
  std::printf("%s: start and load %.0f ms; %d pictures, %.3f ms each, processor time %.3f ms each; memory before the load %.0f + %.0f MB, at the end %.0f + %.0f MB\n",
              who, start, pictures, all / pictures, cpu / pictures, empty[0], empty[1], full[0], full[1]);
}

}  // namespace pes::ui::trial
