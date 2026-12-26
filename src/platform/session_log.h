// The log of a typed career session: a script for the same program. Commands stand as they were typed, everything else in comment lines "#{...}" with one
// JSON object each, so the file is read by machines and, typed in again with --script, gives the same session (docs/career-program.md).
#pragma once
#include <cstdint>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

namespace pes::platform {

class SessionLog {
 public:
  // A JSON value: text, a number, or finished JSON by json().
  struct Value {
    Value(const std::string& s);
    Value(const char* s) : Value(std::string(s)) {}
    Value(int64_t n) : json(std::to_string(n)) {}
    Value(int n) : json(std::to_string(n)) {}
    Value(uint32_t n) : json(std::to_string(n)) {}
    Value(bool b) : json(b ? "true" : "false") {}
    std::string json;
  };
  using Fields = std::vector<std::pair<std::string, Value>>;
  static Value object(const Fields& f);

  // A new file log_<date>_<time>.txt in the folder; false when it cannot be written.
  bool open(const std::string& folder);
  const std::string& path() const { return path_; }
  explicit operator bool() const { return out_.is_open(); }
  // Both are on the disk's side before the program goes on, so the last line of a crashed session is what crashed it.
  void command(const std::string& line) { if (out_.is_open()) out_ << line << std::endl; }
  void event(const std::string& name, Fields f = {});

 private:
  std::ofstream out_;
  std::string path_;
};

}  // namespace pes::platform
