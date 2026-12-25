// Reads and writes the original game's structures for the ports. Tools only.
#pragma once
#include <cstdint>
#include <cstring>
#include <span>
#include <stdexcept>
#include <type_traits>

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

// Values packed one after the other by the tool that calls the port.
class Packed {
 public:
  explicit Packed(const PortBlock& block) : memory_(block, false) {}
  template <typename T>
  T next() {
    T value{};
    memory_(at_, value);
    at_ += sizeof(T);
    return value;
  }

 private:
  Memory memory_;
  size_t at_ = 0;
};

// The movement ports (move_port.cpp).
void run_move(std::span<const PortBlock> blocks);
void run_move_frame(std::span<const PortBlock> blocks);
void run_follow(std::span<const PortBlock> blocks);
void run_dribble(std::span<const PortBlock> blocks);
