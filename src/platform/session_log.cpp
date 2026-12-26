#include "session_log.h"

#include <cstdio>
#include <ctime>
#include <filesystem>

namespace pes::platform {

SessionLog::Value::Value(const std::string& s) : json("\"") {
  for (const char c : s) {
    if (c == '"' || c == '\\') (json += '\\') += c;
    else if (static_cast<unsigned char>(c) < 0x20) { char b[8]; std::snprintf(b, sizeof b, "\\u%04x", static_cast<unsigned>(c)); json += b; }
    else json += c;
  }
  json += '"';
}

SessionLog::Value SessionLog::object(const Fields& f) {
  Value v(0);
  v.json = "{";
  for (const auto& [key, value] : f) v.json += (v.json.size() > 1 ? "," : "") + Value(key).json + ":" + value.json;
  v.json += "}";
  return v;
}

bool SessionLog::open(const std::string& folder) {
  std::error_code e;
  char name[40];
  const std::time_t now = std::time(nullptr);
  std::strftime(name, sizeof name, "log_%Y%m%d_%H%M%S", std::localtime(&now));
  path_ = folder + "/" + name + ".txt";
  for (int n = 2; std::filesystem::exists(path_, e); ++n) path_ = folder + "/" + name + "_" + std::to_string(n) + ".txt";
  out_.open(path_);
  return out_.is_open();
}

void SessionLog::event(const std::string& name, Fields f) {
  if (!out_.is_open()) return;
  f.insert(f.begin(), {"event", name});
  out_ << '#' << object(f).json << std::endl;
}

}  // namespace pes::platform
