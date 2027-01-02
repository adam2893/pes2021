// A man goes with the opponent whom he looks after: to the place that his team has given him for it, by a way that closes the pass to that one, as fast as that one makes it necessary, and with his eyes
// on both him and the ball.
// Source: PES2021.exe 1.01.00, the behaviour "mark" (work 54, method table 0x142630490): the place 0x14062BF40, the way 0x14096CAB0, the manner 0x14096DFC0, the look 0x14096BD40 with 0x14095CFC0, the
// style 0x14096C750 with 0x1409C7EF0, 0x140956A20 and 0x14095FD90. The names, and with them what the numbers stand for, are probable.
// fidelity: exact against the original functions in a recorded match, also with the situation changed at random (follow_live.py), for everything but the placeholder.
// placeholder (PH-12): where a man looks who goes with the attack meanwhile (0x14069DF70), and the style of one whose team has the ball (0x140960250).
// shortcut: only while the match runs; what the original does here at set pieces belongs to slice E.
#pragma once

#include "match/closer_sight.h"
#include "match/walk_pace.h"

namespace pes::match {

CloserOrder follow_opponent(const CloserSight& sight, int man, RunTimes& times);
// The place where he stands for the opponent whom he looks after, or between him and the one whom he would cover. 0x14062BF40
Vec3 covered_place(const CloserSight& sight, int man);
// The style of a man without a special one. 0x140956A20, for one who is no goalkeeper
int32_t plain_style(const CloserSight& sight, int man, const CloserOrder& order);

}  // namespace pes::match
