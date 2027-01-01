// When a goalkeeper thinks, and what he then does: what he has decided (keeper_mind.h), what his side's tactics want of him, or still what he has begun.
// Source: PES2021.exe 1.01.00, 0x140928710 (when) and 0x14092A340 (what) with 0x14092C9F0, 0x1409F5260 and 0x140509E50 (which action belongs to which work).
// fidelity: exact against the original functions run in the emulation oracle, with made-up situations (keeper_work_check.py), but for what the comments name as left out.
#pragma once

#include "match/keeper_mind.h"

namespace pes::match {

struct KeeperWorkView {
  const KeeperMindView& mind;
  KeeperTask tactics = KeeperTask::keeps_place;   // what his side's tactics want
  bool thinks_always = false;                // byte 108 of his memory; meaning not established
  bool wakes = false;                        // byte 16 of what his side's tactics keep for him; meaning not established
  bool watchful = false;                     // nobody but him is between an attacker with the ball and the goal: left_alone()
  bool claims = false;                       // KeeperPlay::claims
  bool throw_over = false;                   // the movement of his throw or kick from the hand has got so far that he may leave it
  bool holds_ball = false;                   // in one of his hands (bit 5 of his marks: bits 5 and 6 of the action system's word at +9312)
  bool thought_before = true;                // since the match began
};

// Otherwise he goes on with what he was asked the last time.
// shortcut: for some seconds after a restart some players are slow to notice anything (0x140A54220); add it with the other players' decisions (slice D).
bool keeper_thinks(const KeeperWorkView& v, const KeeperMemory& m);
// `tactics` is what the user tells him if one steers him. shortcut: without the rules for who takes a restart or has the ball; add them with the restarts (slice E).
KeeperTask keeper_work(const KeeperWorkView& v, KeeperTask decided);

}  // namespace pes::match
