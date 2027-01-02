// A man covers the one who goes at the ball: he goes to the place behind him that his team has found for it (cover.h), as fast as the ball and the others make it necessary, and turned to the ball
// for as long as he may.
// Source: PES2021.exe 1.01.00, the behaviour "cover" (work 50, method table 0x1426317F0): the way 0x1409C8390, the manner 0x1409C9700 with the pace 0x1409C8070 and 0x1409C8630 (whether he may watch),
// whether he turns early and may ease off 0x1409C8EF0, the look 0x1409C7DA0, the style 0x1409C7EF0. The names are probable.
// fidelity: exact against the original functions in a recorded match, also with the situation changed at random (behind_live.py).
#pragma once

#include <optional>

#include "match/closer_sight.h"
#include "match/walk_pace.h"

namespace pes::match {

CloserOrder stand_behind(const CloserSight& sight, int man, RunTimes& times);

// The parts that a man needs as well who looks after an opponent and covers at the same time (follow_opponent.h).
int32_t covering_pace(const CloserSight& sight, int man, const Vec3& target, RunTimes& times);   // 0x1409C8070
bool may_watch(const CloserSight& sight, int man, const Vec3& target, int32_t pace);             // 0x1409C8630
int32_t covering_style(const CloserSight& sight, int man, const CloserOrder& order);             // 0x1409C7EF0
// He is before the last line and goes back for a high ball that nobody has yet. 0x142106AB0
bool heads_off(const CloserSight& sight, int man, const Vec3& target);
// Then he looks across the pitch. 0x1409C7E00
std::optional<Vec3> looks_heading_off(const CloserSight& sight, int man, const Vec3& target);

}  // namespace pes::match
