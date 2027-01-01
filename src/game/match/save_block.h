// The early block of a goalkeeper: an opponent is about to play the ball near him, and he goes down in front of it before it is struck.
// Source: PES2021.exe 1.01.00, 0x14058F600 (whether he does) and 0x14058CF90 (where and when; the work itself, 0x1409D8000, asks that again in every frame).
// fidelity: exact against the original functions run in the emulation oracle, with made-up situations (save_block_check.py).
#pragma once

#include "match/save_judge.h"

namespace pes::match {

struct SaveBlock {
  bool can = false;
  int32_t frame = 0;                         // match frames until the ball is there
  Vec3 meets;                                // where he puts himself in its way
  bool close = false;                        // as SaveOrder. The original has a second mark for a block, which nothing reads
};
SaveBlock place_block(const SaveSituation& s, const SaveJudgeView& view);

// `beaten`: by his last look, SaveJudgeView::beaten_before unless he has looked in this frame.
bool judge_block(const SaveSituation& s, const SaveJudgeView& view, const Beaten& beaten, bool may_handle);

}  // namespace pes::match
