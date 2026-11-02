#pragma once
#include <stdexcept>

namespace pes::cpk {

// Every malformed-input failure in this library is thrown as this type.
struct Error : std::runtime_error {
  using std::runtime_error::runtime_error;
};

}  // namespace pes::cpk
