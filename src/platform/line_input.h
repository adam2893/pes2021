// The next line a person types. In a terminal, and when the build found an editing library: arrow keys, history and Tab completion. Otherwise (a pipe, a
// system without the library, editing switched off) plain lines from the standard input. Scripts never come through here.
#pragma once
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace pes::platform {

class LineInput {
 public:
  // What the word at the cursor can become; `before` is the line up to that word. Every answer replaces the word, so it has to begin like it.
  using Complete = std::function<std::vector<std::string>(const std::string& before, const std::string& word)>;

  LineInput(bool editing, Complete complete);
  bool editing() const { return editing_; }
  std::optional<std::string> read(const std::string& prompt);  // nothing at the end of the input

 private:
  bool editing_ = false;
};

}  // namespace pes::platform
