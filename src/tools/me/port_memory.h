// Reads and writes the original game's structures for the ports. Tools only.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <stdexcept>
#include <type_traits>

#include "match/ball_path.h"
#include "match/kick_choice.h"
#include "match/kick_command.h"
#include "match/kick_situation.h"
#include "match/kick_solver.h"
#include "match/pitch_measures.h"
#include "match/pitch_view.h"
#include "match/way_plan.h"
#include "match_port.h"

// One description of a structure of the original serves both directions.
class Memory {
 public:
  Memory(const PortBlock& block, bool store, size_t base = 0) : block_(block), store_(store), base_(base) {}
  Memory at(size_t offset) const { return {block_, store_, base_ + offset}; }
  bool stores() const { return store_; }

  template <typename T>
  void operator()(size_t offset, T& value) const {
    static_assert(std::is_trivially_copyable_v<T>);
    if (base_ + offset + sizeof value > block_.size) throw std::runtime_error("block too small");
    if (store_) std::memcpy(block_.data + base_ + offset, &value, sizeof value);
    else std::memcpy(&value, block_.data + base_ + offset, sizeof value);
  }
  // A value that the original keeps in another integer type.
  template <typename Original, typename T>
  void as(size_t offset, T& value) const {
    Original o = static_cast<Original>(value);
    (*this)(offset, o);
    if (!store_) value = static_cast<T>(o);
  }
  void bit(size_t offset, int number, bool& value) const {
    uint32_t all = 0;
    at(0).read(offset, all);
    if (store_) (*this)(offset, all = (all & ~(1u << number)) | static_cast<uint32_t>(value) << number);
    else value = (all >> number & 1) != 0;
  }
  template <typename T>
  void read(size_t offset, T& value) const { Memory(block_, false, base_)(offset, value); }

 private:
  PortBlock block_;
  bool store_;
  size_t base_;
};

void kick_record(const Memory& m, pes::match::KickRecord& r);
void kick_command(const Memory& c, pes::match::KickCommand& command);
void ball(const Memory& m, pes::match::Ball& b);
void ball_path(const Memory& m, pes::match::BallPath& p);
pes::match::PitchMeasures pitch_measures(const PortBlock& b);
pes::match::KickTuning kick_tuning(const PortBlock& block);

// Values packed one after the other by the tool that calls the port.
class Packed {
 public:
  explicit Packed(const PortBlock& block) : memory_(block, false), size_(block.size) {}
  size_t left() const { return size_ - at_; }
  // One of which the last bytes are not given, and stay as they are at first.
  template <typename T>
  T next_without(size_t last) {
    static_assert(std::is_trivially_copyable_v<T>);
    T value{};
    std::array<std::byte, sizeof(T)> all;
    std::memcpy(all.data(), &value, sizeof value);
    for (size_t n = 0; n + last < sizeof value; ++n) all[n] = next<std::byte>();
    std::memcpy(static_cast<void*>(&value), all.data(), sizeof value);
    return value;
  }
  // A way whose end has no direction of its own.
  pes::match::WayPlan way() { return next_without<pes::match::WayPlan>(sizeof(float)); }
  template <typename T>
  T next() {
    T value{};
    memory_(at_, value);
    at_ += sizeof(T);
    return value;
  }

 private:
  Memory memory_;
  size_t size_, at_ = 0;
};

// The movement ports (move_port.cpp).
void run_move(std::span<const PortBlock> blocks);
namespace pes::anim { struct AnimationData; }
const pes::anim::AnimationData& animation();  // of the installed game (PES_DATA)
void run_keeper_move(std::span<const PortBlock> b);
void run_reach_time(std::span<const PortBlock> b);
void run_move_frame(std::span<const PortBlock> blocks);
void run_arm(std::span<const PortBlock> blocks);
void run_planting(std::span<const PortBlock> blocks);
void run_follow(std::span<const PortBlock> blocks);
void run_contact_follow(std::span<const PortBlock> blocks);
void run_look_ahead(std::span<const PortBlock> blocks);
void run_dribble(std::span<const PortBlock> blocks);
void run_table(std::span<const PortBlock> blocks);
void run_kick_situation(std::span<const PortBlock> blocks);
void run_kick_fit(std::span<const PortBlock> blocks);
void run_kick_choice(std::span<const PortBlock> blocks);
void run_kick_action(std::span<const PortBlock> blocks);
void run_trap(std::span<const PortBlock> blocks);
void run_trap_action(std::span<const PortBlock> blocks);
void run_skill_action(std::span<const PortBlock> blocks);
void run_trap_touch(std::span<const PortBlock> blocks);
void run_trap_orders(std::span<const PortBlock> blocks);
void run_shape(std::span<const PortBlock> blocks);   // shape_port.cpp
void run_walk(std::span<const PortBlock> blocks);    // walk_port.cpp
void run_holder(std::span<const PortBlock> blocks);  // holder_port.cpp
void run_marking(std::span<const PortBlock> blocks);     // marking_port.cpp
void run_mark_place(std::span<const PortBlock> blocks);  // marking_port.cpp
void run_first_defender(std::span<const PortBlock> blocks);  // marking_port.cpp
void run_cover(std::span<const PortBlock> blocks);           // marking_port.cpp
void run_delay(std::span<const PortBlock> blocks);           // marking_port.cpp
void run_team_press(std::span<const PortBlock> blocks);      // marking_port.cpp
void run_follow_opponent(std::span<const PortBlock> blocks);  // marking_port.cpp
void run_stand_behind(std::span<const PortBlock> blocks);  // marking_port.cpp
void run_stand_in_lane(std::span<const PortBlock> blocks);  // marking_port.cpp
void run_lanes(std::span<const PortBlock> blocks);  // marking_port.cpp
void run_press_helper(std::span<const PortBlock> blocks);  // marking_port.cpp
void run_get_ball(std::span<const PortBlock> blocks);         // get_ball_port.cpp
void run_bend(std::span<const PortBlock> blocks);             // bend_port.cpp
void run_runs(std::span<const PortBlock> blocks);             // marking_port.cpp
void run_hold_before_line(std::span<const PortBlock> blocks);     // marking_port.cpp
void run_walk_and_hold(std::span<const PortBlock> blocks);        // marking_port.cpp
void run_run_past(std::span<const PortBlock> blocks);             // marking_port.cpp
void run_run_into_box(std::span<const PortBlock> blocks);         // marking_port.cpp
void run_space_rules(std::span<const PortBlock> blocks);          // marking_port.cpp
void run_space_runs(std::span<const PortBlock> blocks);           // marking_port.cpp
void run_space_choice(std::span<const PortBlock> blocks);         // marking_port.cpp
void run_space_worths(std::span<const PortBlock> blocks);         // marking_port.cpp
void run_attack_chance(std::span<const PortBlock> blocks);        // marking_port.cpp
void run_space_places(std::span<const PortBlock> blocks);         // marking_port.cpp
void run_wait_to_react(std::span<const PortBlock> blocks);    // wait_port.cpp
void run_numbers_at_back(std::span<const PortBlock> blocks);
void run_hands(std::span<const PortBlock> blocks);   // hands_port.cpp
namespace pes::match { struct TeamShape; struct ShapeSight; }
void team_shape(const Memory& m, pes::match::TeamShape& shape);
pes::match::ShapeSight shape_sight(Packed& in);      // packed by Situation in shape_live.py
void run_skill(std::span<const PortBlock> blocks);
// The kick a player is in or has behind him, out of the eight blocks of an open kick; with what the spin of the next one takes from outside.
void present_kick(std::span<const PortBlock> blocks, pes::match::KickView& view);
// The other players as port_check.py packs them.
pes::match::PitchView pitch_view(const PortBlock& block);
