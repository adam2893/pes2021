// x86 conversion semantics the game's single-precision code relies on (guide v5 18.14). Shared by every port of such code.
#pragma once
#include <cstdint>

namespace pes::ml {

// CVTTSS2SI: truncation toward zero; a NaN or an out-of-range value converts to INT32_MIN.
inline int32_t cvtt(float f) { return f >= -2147483648.0f && f < 2147483648.0f ? int32_t(f) : INT32_MIN; }

}  // namespace pes::ml
