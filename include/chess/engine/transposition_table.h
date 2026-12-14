#pragma once
#include <atomic>
#include <chess/core/move.h>
#include <chess/core/position.h>
#include <memory>

enum class TTBound { NONE, EXACT, LOWER, UPPER };

class TTEntry {
  // First 16 bits are a signature from the high bits of the position hash.
  // Second 16 bit is best_move
  // Third 16 bit is score -32768 to 32767
  // Forth 8 bit is depth 0 - 255
  // Fifth 8 bit is the bound
  U64 data;
  static constexpr uint16_t hash_signature(U64 hash) {
    return static_cast<uint16_t>(hash >> 48);
  }

public:
  constexpr TTEntry() = default;
  constexpr TTEntry(
    const U64& hash, Move& best_move, int& score, int& depth, const TTBound& bound) {
    const U64 p_hash  = hash_signature(hash);
    const U64 p_move  = static_cast<U64>(best_move.get_data());
    const U64 p_score = static_cast<U64>(score);
    const U64 p_depth = static_cast<U64>(depth);
    const U64 p_bound = static_cast<U64>(bound);
    data = p_hash | p_move << 16 | p_score << 32 | p_depth << 48 | p_bound << 56;
  }

  constexpr TTEntry(U64 packed) { data = packed; }

  constexpr bool is_valid(Position& position) const {
    return hash_signature(position.hash_key) == hash();
  }

  constexpr uint16_t hash() const { return data & 0xffff; }

  constexpr Move best_move() const {
    Move move{0, 0};
    move.set_data(static_cast<uint16_t>((data >> 16) & 0xffff));
    return move;
  }

  constexpr int score() const { return static_cast<int16_t>((data >> 32) & 0xffff); }

  constexpr int depth() const { return static_cast<int>((data >> 48) & 0xff); }

  constexpr TTBound bound() const { return static_cast<TTBound>((data >> 56) & 0xff); }

  constexpr U64 packed() const { return data; }
};

class SharedTable {
  mutable std::unique_ptr<std::atomic<U64>[]> list;
  size_t size = 0;
  size_t mask = 0;

public:
  void resize_mb(size_t MB) { // Size in megabyte
    size_t bytes = MB * 1024 * 1024;
    size         = bytes / sizeof(std::atomic<U64>);
    mask         = size - 1;
    list         = std::make_unique<std::atomic<U64>[]>(size);
  }

  void store(U64 key, U64 packed_entry) const noexcept {
    list[key & mask].store(packed_entry, std::memory_order_relaxed);
  }

  void clear() {
    for (size_t i = 0; i < size; i++) {
      list[i].store(0ULL, std::memory_order_relaxed);
    }
  }

  U64 load(U64 key) const noexcept {
    return list[key & mask].load(std::memory_order_relaxed);
  }

  std::atomic<U64>* begin() { return list.get(); }
  std::atomic<U64>* end() { return list.get() + size; }

  const std::atomic<U64>* begin() const noexcept { return list.get(); }
  const std::atomic<U64>* end() const noexcept { return list.get() + size; }
};

inline SharedTable TranspositionTable;
