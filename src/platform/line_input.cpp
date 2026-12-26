#include "line_input.h"

#include <cstdio>
#include <iostream>
#include <utility>

#ifdef PES_LINE_EDITING
#include <editline/readline.h>
#include <unistd.h>

#include <clocale>
#include <cstdlib>
#include <cstring>
#endif

namespace pes::platform {

#ifdef PES_LINE_EDITING
namespace {

// The library calls back through plain functions, so there is one completion per process.
LineInput::Complete g_complete;
std::vector<std::string> g_matches;

char* next_match(const char*, int state) { return size_t(state) < g_matches.size() ? strdup(g_matches[size_t(state)].c_str()) : nullptr; }

char** matches(const char* word, int start, int) {
  rl_attempted_completion_over = 1;  // no file names when nothing fits
  g_matches = g_complete(std::string(rl_line_buffer, size_t(start)), word);
  rl_completion_append_character = g_matches.size() == 1 && g_matches[0].back() == '=' ? '\0' : ' ';  // a value follows at once
  return g_matches.empty() ? nullptr : rl_completion_matches(word, next_match);
}

}  // namespace
#endif

LineInput::LineInput([[maybe_unused]] bool editing, [[maybe_unused]] Complete complete) {
#ifdef PES_LINE_EDITING
  if (!editing || !isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO)) return;
  editing_ = true;
  std::setlocale(LC_CTYPE, "");  // names with accents
  g_complete = std::move(complete);
  static char breaks[] = " \t";
  rl_basic_word_break_characters = breaks;
  rl_attempted_completion_function = matches;
  stifle_history(1000);
#endif
}

std::optional<std::string> LineInput::read(const std::string& prompt) {
#ifdef PES_LINE_EDITING
  if (editing_) {
    std::fflush(stdout);
    char* typed = readline(prompt.c_str());
    if (!typed) return std::nullopt;
    std::string line = typed;
    std::free(typed);
    if (!line.empty()) add_history(line.c_str());
    return line;
  }
#endif
  std::printf("%s", prompt.c_str());
  std::fflush(stdout);
  std::string line;
  if (!std::getline(std::cin, line)) return std::nullopt;
  return line;
}

}  // namespace pes::platform
