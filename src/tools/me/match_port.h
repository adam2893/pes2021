// The match engine's portable functions, called on the original game's memory layout. Tools and tests only.
#pragma once
#include <cstddef>
#include <cstdint>

struct PortBlock {
  uint8_t* data;
  size_t size;
};

extern "C" {
// Runs the port of the named original function on copies of the memory it reads and changes. The blocks of each function: match_port.cpp.
// Returns nullptr, or why it could not run (a text that stays valid until the next call).
const char* match_port_call(const char* function, const PortBlock* blocks, size_t count);
}
