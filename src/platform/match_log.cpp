#include "match_log.h"

#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <stdexcept>

namespace pes::platform {
namespace {

struct Writer {
  std::string out;
  void word(const std::string& s) { out += (out.empty() ? "" : " ") + s; }
  void operator()(const int& v) { word(std::to_string(v)); }
  void operator()(const uint32_t& v) { word(std::to_string(v)); }
  void operator()(const bool& v) { word(v ? "1" : "0"); }
  void operator()(const float& v) { char b[32]; std::snprintf(b, sizeof b, "%a", double(v)); word(b); }  // every bit of it
  bool present(bool there) { if (!there) word("-"); else word("+"); return there; }
  size_t count(size_t n) { word(std::to_string(n)); return n; }
};

struct Reader {
  std::istringstream in;
  std::string word() {
    std::string s;
    if (!(in >> s)) throw std::invalid_argument("a match report that ends too early");
    return s;
  }
  template <typename T, typename F> T number(F read) {
    const std::string s = word();
    char* end = nullptr;
    const T v = T(read(s.c_str(), &end));
    if (end == s.c_str() || *end) throw std::invalid_argument("a match report with \"" + s + "\" in the place of a number");
    return v;
  }
  void operator()(int& v) { v = number<int>([](const char* s, char** e) { return std::strtol(s, e, 10); }); }
  void operator()(uint32_t& v) { v = number<uint32_t>([](const char* s, char** e) { return std::strtoul(s, e, 10); }); }
  void operator()(bool& v) { int n = 0; (*this)(n); v = n != 0; }
  void operator()(float& v) { v = number<float>([](const char* s, char** e) { return std::strtof(s, e); }); }
  bool present(bool) {
    const std::string s = word();
    if (s != "+" && s != "-") throw std::invalid_argument("a match report with \"" + s + "\" in the place of a sign");
    return s == "+";
  }
  size_t count(size_t) {
    int n = 0;
    (*this)(n);
    if (n < 0 || n > 1000) throw std::invalid_argument("a match report with a list of " + std::to_string(n));
    return size_t(n);
  }
};

// One order for both ways; T is const when written.
template <typename A, typename T> void fields(A& a, T& r);

template <typename A, typename O> void maybe(A& a, O& o) {
  if (!a.present(o.has_value())) return;
  if constexpr (std::is_same_v<A, Reader>) o.emplace();
  if constexpr (std::is_arithmetic_v<typename O::value_type>) a(*o);
  else fields(a, *o);
}

template <typename A, typename L> void list(A& a, L& l) {
  const size_t n = a.count(l.size());
  if constexpr (std::is_same_v<A, Reader>) l.resize(n);
  for (auto& x : l) fields(a, x);
}

template <typename A, typename T> void fields(A& a, T& x) {
  using V = std::remove_const_t<T>;
  using namespace pes::match;
  if constexpr (std::is_same_v<V, Minute>) { a(x.minute); a(x.added); }
  else if constexpr (std::is_same_v<V, Harm>) { a(x.injured); a(x.kind); a(x.left_hurt); a(x.first_mark); a(x.second_mark); a(x.strain); }
  else if constexpr (std::is_same_v<V, ReportPlayer>) {
    a(x.player); a(x.played); a(x.minutes); a(x.goals); a(x.assists); a(x.rating); a(x.role);
    maybe(a, x.energy); maybe(a, x.came_on); maybe(a, x.went_off); maybe(a, x.harm);
  } else if constexpr (std::is_same_v<V, ReportGoal>) {
    fields(a, x.minute); a(x.side); a(x.scorer); maybe(a, x.assistant); a(x.own_goal); maybe(a, x.kind); maybe(a, x.place);
  } else if constexpr (std::is_same_v<V, std::array<float, 2>>) { a(x[0]); a(x[1]); }
  else if constexpr (std::is_same_v<V, std::vector<ReportGoal>>) list(a, x);
  else {
    static_assert(std::is_same_v<V, Report>);
    a(x.match.record); a(x.match.date); a(x.finished);
    a(x.goals.home); a(x.goals.away); a(x.goals.et_home); a(x.goals.et_away); a(x.goals.pen_home); a(x.goals.pen_away);
    for (auto& side : x.players) list(a, side);
    maybe(a, x.goal_list);
  }
}

}  // namespace

std::string report_text(const pes::match::Report& r) {
  Writer w;
  w(r.version);
  fields(w, r);
  return w.out;
}

pes::match::Report report_from(const std::string& text) {
  Reader in{std::istringstream(text)};
  pes::match::Report r;
  in(r.version);
  if (r.version != pes::match::kReportVersion)
    throw std::invalid_argument("a match report of version " + std::to_string(r.version) + "; this program reads version " + std::to_string(pes::match::kReportVersion));
  fields(in, r);
  if (std::string rest; in.in >> rest) throw std::invalid_argument("a match report with \"" + rest + "\" after its end");
  return r;
}

}  // namespace pes::platform
