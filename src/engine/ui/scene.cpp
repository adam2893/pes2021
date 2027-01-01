#include "ui/scene.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>

#include "ui/shared_parts.h"
#include "ui/text.h"

namespace pes::ui {
namespace {

constexpr const char* kRunGap = "\x11s     \x11s";   // after each copy of a running text
constexpr double kPart = 100;   // a part's own size in its units: the layouts scale a 100 x 100 square

struct Mat { double a = 1, b = 0, c = 0, d = 1, e = 0, f = 0; };   // x' = a*u + c*v + e ; y' = b*u + d*v + f
Mat operator*(const Mat& p, const Mat& q) {
  return {p.a * q.a + p.c * q.b, p.b * q.a + p.d * q.b, p.a * q.c + p.c * q.d, p.b * q.c + p.d * q.d,
          p.a * q.e + p.c * q.f + p.e, p.b * q.e + p.d * q.f + p.f};
}
Mat of(const afp::Command& s) { return {s.sx, s.rb, s.rc, s.sy, s.x, s.y}; }

struct Tone {
  double mul[4] = {1, 1, 1, 1}, add[3] = {0, 0, 0};
  Tone inner(const afp::Command& s) const {
    Tone r;
    for (int i = 0; i < 4; ++i) r.mul[i] = mul[i] * s.mul[i] / 255.0;
    for (int i = 0; i < 3; ++i) r.add[i] = s.add[i] / 255.0 * mul[i] + add[i];
    return r;
  }
};

struct Extent { double x0 = 1e30, y0 = 1e30, x1 = -1e30, y1 = -1e30; bool empty() const { return x0 > x1; } };
void grow(Extent& e, double x, double y) {
  e.x0 = std::min(e.x0, x); e.x1 = std::max(e.x1, x); e.y0 = std::min(e.y0, y); e.y1 = std::max(e.y1, y);
}

struct Size { double w = 0, h = 0; };

class Player {
 public:
  Player(Library& lib, const std::map<std::string, Part>& parts, DrawList* out, std::map<std::string, Box>* boxes, SceneReport& rep, uint32_t now,
         const Scene::Pictures& pictures)
      : pictures_(pictures), lib_(lib), parts_(parts), out_(out), boxes_(boxes), rep_(rep), now_(now) {}

  // `stretch`: the size a plate movie is stretched to.
  void movie(const Layout& l, const Mat& m, const Tone& t, uint32_t age, const std::string& path, const Size* stretch = nullptr) {
    if (++nesting_ <= 8) clip(l, 0, l.timeline.root_clip, m, t, age, path, stretch);
    --nesting_;
  }

 private:
  std::optional<PlateImage> plate(const afp::Package& near, const std::string& name) {
    const auto& [from, to, package] = pictures_;
    return lib_.plate(near, !from.empty() && name.starts_with(from) ? to + name.substr(from.size()) : name, package);
  }

  const Part* part(const std::string& path) const {
    const auto it = parts_.find(path);
    return it == parts_.end() ? nullptr : &it->second;
  }

  void clip(const Layout& l, uint16_t id, const afp::Clip& c, const Mat& m, const Tone& t, uint32_t age, const std::string& path, const Size* stretch) {
    if (++depth_ > 32) { --depth_; return; }
    const Part* p = part(path);
    const uint32_t own = p && !p->label.empty() ? age - std::min(age, p->since) : age;
    const afp::FrameScripts& scripts = l.script.frames_of(id);
    const Played at = p && p->frame ? Played{*p->frame, *p->frame, *p->frame} : played(c, scripts, own, p ? p->label : std::string());
    if (const auto it = scripts.find(at.frame); it != scripts.end() && it->second.what == afp::FrameScript::Do::other)
      rep_.unresolved.push_back(path + " <- script of frame " + std::to_string(at.frame));
    auto list = afp::display_list(c, at.frame);
    if (stretch) stretch_slices(l, list, *stretch);
    uint16_t masked_until = 0;
    const auto lowest = [&](const afp::Command& s) {
      const Part* p = s.has(5) ? part(path.empty() ? l.timeline.name_at(s.name_off) : path + "/" + l.timeline.name_at(s.name_off)) : nullptr;
      return p && p->lowest;
    };
    for (const auto& [_, placed] : list)
      if (lowest(placed.state)) place(l, id, placed.state, m, t, age, path, stretch);
    for (const auto& [depth, placed] : list) {
      if (lowest(placed.state)) continue;
      if (masked_until && depth > masked_until) { close_mask(path); masked_until = 0; }
      // What was there when the clip was sent to a label lives on; the rest begins at its own frame each time.
      const uint32_t child_age = placed.born > at.from ? at.frame - placed.born : placed.born > at.first ? own - (placed.born - at.first) : age;
      if (const uint16_t until = placed.state.mask_until(); until && mask_ == Mask::none) {
        mask_ = Mask::open;
        place(l, id, placed.state, m, t, child_age, path, stretch);
        mask_ = Mask::inside;
        masked_until = until;
        continue;
      }
      place(l, id, placed.state, m, t, child_age, path, stretch);
    }
    if (masked_until) close_mask(path);
    --depth_;
  }

  void close_mask(const std::string& path) {
    mask_ = Mask::none;
    if (!out_) return;
    Draw d;
    d.mask = Mask::close;
    d.node = path;
    out_->push_back(std::move(d));
  }

  void place(const Layout& l, uint16_t parent, const afp::Command& s, const Mat& pm, const Tone& pt, uint32_t age, const std::string& parent_path, const Size* stretch) {
    if (!s.place() && !s.char_id) return;
    const std::string name = s.has(5) ? l.timeline.name_at(s.name_off) : std::string();
    const std::string path = name.empty() ? parent_path : parent_path.empty() ? name : parent_path + "/" + name;
    const Part* p = name.empty() ? nullptr : part(path);
    if (p && !p->visible) return;
    Mat own = of(s);
    if (p && p->spot) own = at_spot(l, s, *p->spot);
    Mat m = pm * own;
    Tone t = pt.inner(s);
    if (p) { m = Mat{1, 0, 0, 1, p->move.first, p->move.second} * m * Mat{p->widen, 0, 0, p->stretch, 0, 0}; if (p->alpha) t.mul[3] = pt.mul[3] * *p->alpha; }
    if (p && p->tint) {
      const uint8_t rgb[3] = {p->tint->r, p->tint->g, p->tint->b};
      for (int i = 0; i < 3; ++i) { t.mul[i] = pt.mul[i] * rgb[i] / 255.0; t.add[i] = pt.add[i]; }
    }
    if (p && p->dye) {
      const uint8_t rgb[3] = {p->dye->r, p->dye->g, p->dye->b};
      for (int i = 0; i < 3; ++i) { t.mul[i] = 0; t.add[i] = pt.add[i] + pt.mul[i] * rgb[i] / 255.0; }
    }
    if (boxes_ && !name.empty()) {
      const Size size = content(l, s.char_id, of(s));
      (*boxes_)[path] = {float(m.e), float(m.f), float(m.e + size.w), float(m.f + size.h)};
    }

    if (!name.empty()) {
      const auto cls = l.script.classes.find(s.char_id);
      const std::string type = cls == l.script.classes.end() ? std::string() : cls->second;
      const afp::Settings* set = l.script.of(parent, name);
      const Size size{std::hypot(s.sx, s.rb) * kPart * (p ? p->widen : 1), p && p->height ? *p->height : std::hypot(s.rc, s.sy) * kPart};
      const Mat at{pm.a, pm.b, pm.c, pm.d, m.e, m.f};   // what fills a part does not take the part's own scale
      if (type == "uirText") { text(set, p, at, size, t, path); return; }
      if (p && !p->file.empty()) {
        // An emblem is the largest square in the middle of its part's whole pixels (measured: a part of 40 x 39.999 gets one of 39, half a pixel lower when the
        // part is higher than wide; on a screen that draws it flat one of 40); another picture fills its part.
        const auto whole = [&](double v) { return p->flat ? std::round(v) : std::floor(v + 1e-4); };
        const double wide = whole(size.w), high = whole(size.h), side = std::min(wide, high);
        const bool emblem = type.rfind("uirEmblem", 0) == 0 && side > 0;
        const Mat place = emblem ? Mat{m.a, m.b, m.c, m.d, std::floor(m.e + 1e-3) + (wide - side) / 2, std::floor(m.f + 1e-3) + (high - side) / 2} : m;   // and stands on whole pixels
        if (const auto img = lib_.file(p->file)) quad({img, kPart, kPart, 0, 0, 1, 1}, place, emblem ? kPart * side / size.w : kPart, emblem ? kPart * side / size.h : kPart, t, path);
        else rep_.unresolved.push_back(path + " <- file " + p->file);
        return;
      }
      if (p && !p->picture.empty()) {
        // An icon has its own size and stands in the middle of its part, on whole pixels; another picture fills the part.
        const auto icon = [&](const std::string& name) {
          const auto found = plate(*l.package, name);
          if (!found) return false;
          const Size room = content(l, s.char_id, of(s));
          quad(*found, at * Mat{1, 0, 0, 1, std::floor((room.w - found->width) / 2 + 1e-3), std::floor((room.h - found->height) / 2 + 1e-3)}, found->width, found->height, t, path);
          return true;
        };
        const bool box = type == "uirCheckbox";
        if (box && p->picture == "cmnCheckbox-1") icon("cmnCheckbox-0");   // the tick is a picture of its own, over the empty box
        if (!(box || type.rfind("uirIcon", 0) == 0) || !icon(p->picture)) picture(*l.package, p->picture, m, t, path);
        return;
      }
      if (p && p->softens) {
        quad({nullptr, kPart, kPart, 0, 0, 1, 1}, m, kPart, kPart, t, path);
        if (out_) out_->back().softens = true;
        return;
      }
      if (type == "uirSlider") {
        const bool stepped = p && p->bar && p->bar->stepped, adjustable = stepped || (p && p->bar && p->bar->adjusts) || (set && afp::number(*set, "Control", 1) == 0);
        if (p && p->bar) slider(*l.package, *p, stepped || (set && afp::number(*set, "Divide", 0) != 0), adjustable, at, size.w, t, path);
        if (const Layout* arrows = adjustable ? lib_.layout("cmnSlider") : nullptr) movie(*arrows, at, t, age, path);   // shared_parts.h slider_room leaves its arrows alone
        return;
      }
      std::string fill = p ? p->movie : std::string();
      if (fill.empty() && set) fill = afp::text(*set, "SwfName");
      const bool plate = fill.empty() && type.rfind("uirPlate", 0) == 0;
      if (plate) fill = "cmn" + type.substr(3);
      if (fill.empty() && (type.rfind("uirHeadline", 0) == 0 || type.rfind("uirHelpBox", 0) == 0)) fill = "cmn" + type.substr(3);
      static const std::map<std::string, std::string> kLayoutOf{{"uirAbilityNumber", "cmnAbilityNumber"}, {"uirSelector", "cmnSelector"}, {"uirArrow", "cmnArrowH"},
                                                          {"uirIconPosition", "cmnIconPosition"}, {"uirIconAbsence", "cmnIconAbsence"}, {"uirIconPenaltyCard", "cmnIconPenaltyCard"}};
      if (const auto of_class = kLayoutOf.find(type); fill.empty() && of_class != kLayoutOf.end()) fill = of_class->second;
      if (type == "uirArrow" && set && afp::number(*set, "Type", 0) >= 2) fill = "cmnArrowV";   // up and down
      if (!fill.empty()) {
        if (const Layout* f = lib_.layout(fill)) movie(*f, at, t, age, path, plate ? &size : nullptr);
        else rep_.unresolved.push_back(path + " <- " + fill);
        return;
      }
    }
    if (const auto it = l.timeline.clips.find(s.char_id); it != l.timeline.clips.end()) {
      clip(l, s.char_id, it->second, m, t, age, path, stretch);
      if (p && !p->outline.empty()) area(*p, m, t, path);
      return;
    }
    if (const auto n = l.timeline.char_names.find(s.char_id); n != l.timeline.char_names.end())
      if (const auto pl = plate(*l.package, n->second)) { quad(*pl, m, pl->width, pl->height, t, path); return; }
    if (const auto sh = l.shapes.find(s.char_id); sh != l.shapes.end()) { shape(sh->second, m, t, path); return; }
    rep_.unresolved.push_back(path + " <- character " + std::to_string(s.char_id));
  }

  // What a layout's script sets: x, y, width and rotation of a part.
  Mat at_spot(const Layout& l, const afp::Command& s, const Part::Spot& spot) {
    Mat m = of(s);
    if (spot.x) m.e = *spot.x;
    if (spot.y) m.f = *spot.y;
    if (spot.width) {
      const double w = content(l, s.char_id).w, along = w > 0 ? *spot.width / w : 0, across = std::hypot(m.c, m.d), c = std::cos(spot.turn), n = std::sin(spot.turn);
      m = {along * c, along * n, -across * n, across * c, m.e, m.f};
    }
    return m;
  }

  // The bar of cmnSlider as its script builds it (Slider.create, setValueMax, setValue), at the size for 1080 lines: a track with round ends that stands 3
  // out of the part on either side, and in it one piece as long as the value, or as many blocks as the most it can be, each lit or not. One to adjust leaves
  // room for an arrow at either end.
  void slider(const afp::Package& near, const Part& p, bool blocks, bool adjustable, const Mat& part, double part_width, const Tone& t, const std::string& path) {
    constexpr double kEnd = 9, kHeight = 18, kEdge = 3, kCap = 6, kInner = 12, kLeast = 2 * kCap + 6, kTop = 12, kArrow = 36;
    const double left = adjustable ? kArrow : 0, width = std::floor(part_width) - 2 * left - p.bar->beside;   // PesUtils.getIntegerPixcels; measured: 458.9 gives a track of 464
    const Mat at = part * Mat{1, 0, 0, 1, left, kTop};
    const auto piece = [&](const char* name, double x, double y, double w, double h, bool mirrored, const Tone& tone) {
      const auto image = plate(near, name);
      if (!image) { rep_.unresolved.push_back(path + " <- picture " + name); return; }
      quad(*image, at * Mat{mirrored ? -1.0 : 1.0, 0, 0, 1, mirrored ? x + w : x, y}, w, h, tone, path);
    };
    const auto run = [&](double x, double y, double w, double h, double cap, const char* end, const char* middle, bool left, bool right, const Tone& tone) {
      if (left) piece(end, x, y, cap, h, false, tone);
      piece(middle, x + (left ? cap : 0), y, w - cap * (left + right), h, false, tone);
      if (right) piece(end, x + w - cap, y, cap, h, true, tone);
    };
    run(-kEdge, 0, width + 2 * kEdge, kHeight, kEnd, "cmnSlider-small-0-0", "cmnSlider-small-0-1", true, true, t);
    const Colour lit = p.bar->colour;
    Tone on = t, off = t;
    const double rgb[3] = {lit.r / 255.0, lit.g / 255.0, lit.b / 255.0};
    for (int i = 0; i < 3; ++i) { on.mul[i] *= rgb[i]; off.mul[i] *= 0.5; }
    off.mul[3] *= 0.5;
    const double value = std::clamp(p.bar->value, 0.0, p.bar->most);
    constexpr const char *kFillEnd = "cmnSlider-small-2-0", *kFill = "cmnSlider-small-2-1";
    if (!blocks) {
      const double filled = kLeast + (width - kLeast) * value / p.bar->most;
      if (value > 0) run(0, kEdge, filled, kInner, kCap, kFillEnd, kFill, true, true, on);
      if (p.bar->grip) piece("cmnSlider-2", filled - kLeast, 0, kLeast, kLeast, false, t);
      return;
    }
    const int n = int(p.bar->most);
    // All blocks are equally wide in whole pixels; what is left over adds up until it makes a pixel. The width the script reads must be a hair under the
    // whole number: in all bars measured (15 in three captures: 3 blocks in 266 pixels, 11 and 12 in 134) the last pixel is not reached.
    constexpr double kPixel = 1.001;
    const double each = (width - 2 * kEdge + kEdge) / n - kEdge, over = each - std::floor(each);
    double left_over = 0;
    double x = kEdge;
    for (int i = 0; i < n; ++i) {
      left_over += over;
      double w = std::floor(each);
      if (left_over >= kPixel) { left_over -= 1; w += 1; }
      const double from = i == 0 ? x - kEdge : x, to = i == n - 1 ? x + w + kEdge : x + w;
      run(from, kEdge, to - from, kInner, kCap, kFillEnd, kFill, i == 0, i == n - 1, i < value ? on : off);
      x += w + kEdge;
    }
  }

  void area(const Part& p, const Mat& m, const Tone& t, const std::string& path) {
    if (!out_) return;
    Draw d = start(t, path);
    const auto corner = [&](size_t i) {
      const auto& [u, v] = p.outline[i];
      return Vertex{float(m.a * u + m.c * v + m.e), float(m.b * u + m.d * v + m.f), 0, 0, {p.area.r, p.area.g, p.area.b, p.area.a}};
    };
    for (size_t i = 1; i + 1 < p.outline.size(); ++i) for (const size_t k : {size_t(0), i, i + 1}) d.vertices.push_back(corner(k));
    out_->push_back(std::move(d));
  }

  // A plate is nine pieces <prefix>0..8 (corners, edges, middle) around the part `size`: the right and lower pieces move
  // by the difference in size, the middle ones are scaled to reach them, and corners shrink if the space is too small.
  void stretch_slices(const Layout& l, std::map<uint16_t, afp::Placed>& list, const Size& want) {
    std::array<afp::Command*, 9> piece{};
    int found = 0;
    for (auto& [depth, placed] : list) {
      const std::string n = placed.state.has(5) ? l.timeline.name_at(placed.state.name_off) : std::string();
      const size_t cut = n.rfind("_slice_");
      if (cut == std::string::npos || cut + 8 != n.size() || n.back() < '0' || n.back() > '8') continue;
      piece[size_t(n.back() - '0')] = &placed.state;
      ++found;
    }
    if (found != 9 && found != 3) return;
    const Size base{double(l.width), double(l.height)};
    std::array<Size, 9> own{};   // unscaled size of each piece's content
    for (int i = 0; i < 9; ++i) if (piece[i]) own[i] = content(l, piece[i]->char_id);
    const auto span = [](afp::Command* a, afp::Command* b, double width, double grow, double afp::Command::* pos, double afp::Command::* scale) {
      b->*pos += grow;                                              // the far piece
      if (width > 0) a->*scale = std::max(0.0, (b->*pos - a->*pos) / width);   // the middle piece reaches it
      return b->*pos - a->*pos;
    };
    if (found == 3) { span(piece[1], piece[2], own[1].w, want.w - base.w, &afp::Command::x, &afp::Command::sx); return; }
    const double dw = want.w - base.w, dh = want.h - base.h;
    const double mid_w = span(piece[1], piece[2], own[1].w, dw, &afp::Command::x, &afp::Command::sx);
    const double mid_h = span(piece[3], piece[6], own[3].h, dh, &afp::Command::y, &afp::Command::sy);
    if (mid_w < 0)
      for (const auto& [left, right] : {std::pair{0, 2}, {3, 5}, {6, 8}}) {
        shrink(piece[left]->sx, own[left].w, mid_w / 2);
        shrink(piece[right]->sx, own[right].w, mid_w / 2);
        if (left == 0) piece[2]->x = piece[0]->x + piece[0]->sx * own[0].w;
      }
    if (mid_h < 0)
      for (const auto& [top, bottom] : {std::pair{0, 6}, {1, 7}, {2, 8}}) {
        shrink(piece[top]->sy, own[top].h, mid_h / 2);
        shrink(piece[bottom]->sy, own[bottom].h, mid_h / 2);
        if (top == 0) piece[6]->y = piece[0]->y + piece[0]->sy * own[0].h;
      }
    piece[4]->sx = piece[7]->sx = piece[1]->sx;
    piece[4]->sy = piece[5]->sy = piece[3]->sy;
    piece[5]->x = piece[8]->x = piece[2]->x;
    piece[7]->y = piece[8]->y = piece[6]->y;
  }
  static void shrink(double& scale, double width, double by) { if (width > 0) scale = std::max(0.0, (width + by) / width); }

  // Size of a character (unscaled, or as placed by `m`): the extent of everything in its first frame, visible or not.
  Size content(const Layout& l, uint16_t id, const Mat& m = {}) {
    Extent e;
    extent(l, id, m, e, 0);
    return e.empty() ? Size{} : Size{e.x1 - e.x0, e.y1 - e.y0};
  }
  void extent(const Layout& l, uint16_t id, const Mat& m, Extent& e, int depth) {
    const auto corner = [&](double u, double v) { grow(e, m.a * u + m.c * v + m.e, m.b * u + m.d * v + m.f); };
    if (const auto it = l.timeline.clips.find(id); it != l.timeline.clips.end()) {
      if (depth < 16) for (const auto& [d, p] : afp::display_list(it->second, 0)) extent(l, p.state.char_id, m * of(p.state), e, depth + 1);
      return;
    }
    if (const auto n = l.timeline.char_names.find(id); n != l.timeline.char_names.end())
      if (const auto pl = plate(*l.package, n->second)) { corner(0, 0); corner(pl->width, 0); corner(0, pl->height); corner(pl->width, pl->height); return; }
    if (const auto sh = l.shapes.find(id); sh != l.shapes.end())
      for (size_t i = 0; i + 1 < sh->second.xy.size(); i += 2) corner(sh->second.xy[i], sh->second.xy[i + 1]);
  }

  Draw start(const Tone& t, const std::string& path) const {
    Draw d;
    d.mask = mask_;
    d.node = path;
    for (int i = 0; i < 4; ++i) d.mul[i] = whole_step(t.mul[i]);
    for (int i = 0; i < 3; ++i) d.add[i] = whole_step(t.add[i]);
    return d;
  }

  void quad(const PlateImage& p, const Mat& m, double w, double h, const Tone& t, const std::string& path) {
    if (!out_) return;
    Draw d = start(t, path);
    d.image = p.image;
    const auto at = [&](double u, double v, float tu, float tv) { return Vertex{float(m.a * u + m.c * v + m.e), float(m.b * u + m.d * v + m.f), tu, tv, {255, 255, 255, 255}}; };
    const Vertex a = at(0, 0, p.u0, p.v0), b = at(w, 0, p.u1, p.v0), c = at(0, h, p.u0, p.v1), e = at(w, h, p.u1, p.v1);
    d.vertices = {a, b, c, c, b, e};
    out_->push_back(std::move(d));
  }

  void picture(const afp::Package& near, const std::string& name, const Mat& m, const Tone& t, const std::string& path) {
    if (const auto p = plate(near, name)) quad(*p, m, kPart, kPart, t, path);
    else rep_.unresolved.push_back(path + " <- picture " + name);
  }

  void shape(const afp::ShapeGeom& g, const Mat& m, const Tone& t, const std::string& path) {
    const bool own = !g.vertex_colour.empty() && g.vertex_colour.size() * 2 >= g.xy.size();
    if (!out_ || (mask_ != Mask::open && !own && (g.colour & 255) == 0)) return;   // see-through shapes only mark places
    Draw d = start(t, path);
    for (const uint16_t i : g.index) {
      const uint32_t c = own ? g.vertex_colour[i] : g.colour;
      const double u = g.xy[2 * size_t(i)], v = g.xy[2 * size_t(i) + 1];
      d.vertices.push_back({float(m.a * u + m.c * v + m.e), float(m.b * u + m.d * v + m.f), 0, 0, {uint8_t(c >> 24), uint8_t(c >> 16), uint8_t(c >> 8), uint8_t(c)}});
    }
    out_->push_back(std::move(d));
  }

  void text(const afp::Settings* set, const Part* p, const Mat& m, const Size& size, const Tone& t, const std::string& path) {
    static const afp::Settings none;
    static const Part unset;
    const afp::Settings& s = set ? *set : none;
    if (!out_) return;
    if (!p) p = &unset;
    // A text nobody sets is the one the layout names, unless that is the place for a word or a number ("%s", "%d"): then it stays empty.
    std::string words;
    if (p->text) words = *p->text;
    else if (const uint32_t id = uint32_t(afp::number(s, "TextID", 0)); id && id != 0x670000 && id != 0x670001) words = pad_text(lib_.text(id).value_or(""));
    if (words.empty()) return;
    TextStyle st;
    st.font = p->font ? p->font : int(afp::number(s, "Font", 0));
    if (st.font == 0) st.font = kDefaultFont;
    const float outer = float(std::hypot(m.a, m.b));
    st.scale = (p->text_scale ? *p->text_scale : float(afp::number(s, "FontScale", 1))) * outer;
    st.align = p->align ? *p->align : int(afp::number(s, "AlignH", 0));
    st.wrap = afp::number(s, "WidthOver", 0) == 1;
    st.squeeze = afp::number(s, "WidthOver", 0) == 0;
    if (afp::number(s, "FontPitch", 0) == 1) st.pitch = 42;
    st.margin = afp::number(s, "Decoration", 0) == 2 ? 2 : 1;
    const float left = float(m.e), room = float(size.w) * outer;
    const auto lay_out = [&](const std::string& what, float x, float width) { return layout_text(what, x, float(m.f), width, st, [&](int n) { return lib_.font(n); }); };
    TextLayout lay;
    const bool runs = afp::number(s, "ScrollType", 0) != 0;
    if (runs) {
      // One line; the layout has a mask around such a part. A text that does not fit is there twice, five spaces after each, and runs to the
      // left when it is told to; the kind 3 stops when the second one has taken the place of the first (0x140E49BB0).
      st.wrap = false;
      lay = lay_out(words, left, room);
      if (const float wide = lay.line_width.at(0); wide >= room && wide < room + p->squeeze_up_to) {
        st.squeeze = true;
        lay = lay_out(words, left, room);
      } else if (wide >= room) {
        const std::string twice = words + kRunGap + words + kRunGap;
        const float half = lay_out(twice, 0, 0).line_width.at(0) / 2;
        uint32_t age = p->scroll_since && now_ > *p->scroll_since ? now_ - *p->scroll_since : 0;
        if (p->scroll_every) age %= p->scroll_every;
        const float run = float(std::max(0.0, age / 60.0 - afp::number(s, "TimeUntilStartScroll", 0)) * afp::number(s, "ScrollSpeed", 0));
        st.align = 0;
        lay = lay_out(twice, left - (afp::number(s, "ScrollType", 0) != 3 ? std::fmod(run, half) : run < half ? run : 0), 0);
      }
    } else {
      lay = lay_out(words, left, room);
    }
    if (lay.too_wide && !runs) rep_.too_wide.push_back(path);
    rep_.missing_letters += lay.missing;
    const Colour c = palette(p->text_colour ? *p->text_colour : font_colour_id(int(afp::number(s, "FontColor", 0))));
    Tone letters = t, pictures = t;   // letters that are little pictures keep their own colours, only the alpha counts
    const auto dye = [](Tone tone, const Colour& by) {
      const uint8_t rgba[4] = {by.r, by.g, by.b, by.a};
      for (int i = 0; i < 4; ++i) tone.mul[i] *= rgba[i] / 255.0;
      return tone;
    };
    letters = dye(t, c);
    pictures.mul[3] = letters.mul[3];
    for (int i = 0; i < 3; ++i) pictures.mul[i] = 1;   // also where the layout makes its letters black (pad buttons on the two control types, capture)
    const float high = outer > 0 ? float(std::hypot(m.c, m.d)) / outer : 1;   // a text in a part that is higher than wide, or lower, is laid out first
    const auto down = [&](float y) { return std::abs(high - 1) < 1e-4f ? y : float(m.f) + (y - float(m.f)) * high; };
    for (const PlacedGlyph& g : lay.glyphs) {
      Draw d = start(lib_.font(g.font)->bpp() == 32 ? pictures : g.colour ? dye(t, *g.colour) : letters, path);
      d.image = lib_.glyph(g.font, *g.glyph, st.margin);
      const auto at = [&](float x, float y, float u, float v) { return Vertex{x, y, u, v, {255, 255, 255, 255}}; };
      const float y0 = down(g.y0), y1 = down(g.y1);
      const Vertex a = at(g.x, y0, 0, 0), b = at(g.x + g.width, y0, 1, 0), e = at(g.x, y1, 0, 1), f = at(g.x + g.width, y1, 1, 1);
      d.vertices = {a, b, e, e, b, f};
      out_->push_back(std::move(d));
    }
  }

  const Scene::Pictures& pictures_;
  Library& lib_;
  const std::map<std::string, Part>& parts_;
  DrawList* out_;
  std::map<std::string, Box>* boxes_;
  SceneReport& rep_;
  uint32_t now_;                        // the scene's frame
  Mask mask_ = Mask::none;
  int nesting_ = 0, depth_ = 0;
};

}  // namespace

Played played(const afp::Clip& c, const afp::FrameScripts& scripts, uint32_t age, const std::string& label) {
  using Do = afp::FrameScript::Do;
  const uint32_t n = std::max<uint32_t>(1, uint32_t(c.frames.size()));
  const auto start_of = [&](const std::string& name) {
    for (const auto& l : c.labels) if (l.name == name && l.frame < n) return uint32_t(l.frame);
    return 0u;
  };
  uint32_t f = label.empty() ? 0 : start_of(label), from = f;
  const uint32_t first = f;
  std::map<uint32_t, uint32_t> been;   // frame it was sent to -> frames left then: the way repeats from there
  const auto send = [&](uint32_t to) {
    f = from = to;
    const auto [it, fresh] = been.try_emplace(to, age);
    if (fresh) return true;
    const uint32_t round = it->second - age;
    if (!round) return false;          // sent in circles without a frame between
    age %= round;
    been.clear();
    return true;
  };
  for (;;) {
    const auto next = scripts.lower_bound(f);
    const uint32_t at = next == scripts.end() ? n : std::min(next->first, n);
    if (age < at - f) return {f + age, from, first};
    age -= at - f;
    if (at == n) { if (!send(0)) return {0, from, first}; continue; }
    f = at;
    std::string to = next->second.label;
    switch (next->second.what) {
      case Do::stop: return {f, from, first};
      case Do::other:                  // plays on
        if (!age) return {f, from, first};
        --age;
        if (++f == n && !send(0)) return {0, from, first};
        continue;
      case Do::repeat:
        for (const auto& l : c.labels) if (l.frame <= f) to = l.name;
        break;
      case Do::jump: break;
    }
    if (!send(start_of(to))) return {f, from, first};
  }
}

Scene::Scene(Library& library, std::string movie) : library_(library), movie_(std::move(movie)) {
  if (!library_.layout(movie_)) throw std::runtime_error("no opened package has the layout " + movie_);
}

DrawList Scene::draw(uint32_t frame, SceneReport* report) const {
  DrawList out;
  SceneReport local;
  Player(library_, parts_, &out, nullptr, report ? *report : local, frame, pictures_).movie(*library_.layout(movie_), Mat{}, Tone{}, frame, "");
  return out;
}

std::map<std::string, Box> Scene::boxes(uint32_t frame) const {
  std::map<std::string, Box> out;
  SceneReport local;
  Player(library_, parts_, nullptr, &out, local, frame, pictures_).movie(*library_.layout(movie_), Mat{}, Tone{}, frame, "");
  return out;
}

}  // namespace pes::ui
