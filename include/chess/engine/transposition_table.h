#pragma once
#include <chess/core/move.h>

enum class TTBound { NONE, EXACT, LOWER, UPPER };

struct TTEntry {
  // First 16 bits are a signature from the high bits of the position hash.
  // Second 16 bit is best_move
  // Third 16 bit is score -32768 to 32767
  // Forth 8 bit is depth 0 - 255
  // Fifth 8 bit is the bound
  U64 data;

  static constexpr uint16_t hash_signature(U64 hash) { return static_cast<uint16_t>(hash >> 48); }

  constexpr TTEntry() = default;
  constexpr TTEntry(const U64 &hash, Move &best_move, int &score, int &depth, const TTBound &bound) {
    const U64 p_hash = hash_signature(hash);
    const U64 p_move = static_cast<U64>(best_move.get_data());
    const U64 p_score = static_cast<U64>(static_cast<uint16_t>(score));
    const U64 p_depth = static_cast<U64>(depth) & 0xffULL;
    const U64 p_bound = static_cast<U64>(static_cast<uint8_t>(bound));
    data = p_hash | p_move << 16 | p_score << 32 | p_depth << 48 | p_bound << 56;
  }

  constexpr TTEntry(U64 packed) { data = packed; }

  constexpr uint16_t hash() const { return data & 0xffff; }

  constexpr Move best_move() const {
    Move move{0, 0};
    move.set_data(static_cast<uint16_t>((data >> 16) & 0xffff));
    return move;
  }

  constexpr int score() const { return static_cast<int16_t>((data >> 32) & 0xffff); }

  constexpr int depth() const { return static_cast<int>((data >> 48) & 0xff); }

  constexpr TTBound bound() const { return static_cast<TTBound>((data >> 56) & 0xff); }

  constexpr U64 get_data() const { return data; }
};