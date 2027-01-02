// A man who runs forward without the ball holds back so that he is not past the offside line before the ball can be played; and he goes as fast as the last man of the others when that one runs back.
// Source: PES2021.exe 1.01.00, 0x140592120 with 0x1405A0080, 0x1405A4140, 0x1405A4490, 0x140594A10, 0x140597E90, 0x1405A5400 and 0x140597BD0; 0x1405922B0. The names are probable.
// fidelity: exact against the original functions in a recorded match, also with the situation changed at random (hold_before_line_live.py).
#pragma once

#include <cstdint>

#include "match/run_rules.h"

namespace pes::match {

// On `way`, with this pace, he would be past the line when a pass can come. `metres`: how far before the line he has to stay, below 0 for the usual. 0x140594A10
bool runs_offside(const RunRules& rules, int man, const Walker& way, int32_t pace, float metres);
// Takes a pace off until he would not be; some moments are worth the risk. 0x140592120
void hold_before_line(const RunRules& rules, int man, const Walker& way, int32_t& pace);
// The fastest pace at which he does not get past a man of the others who runs back in front of him. 0x1405922B0
void run_with_last_man(const RunRules& rules, int man, const Walker& way, int32_t& pace);
// A way that has only been laid: he is at its beginning.
Walker on_new_way(const WayPoints& way);

}  // namespace pes::match
